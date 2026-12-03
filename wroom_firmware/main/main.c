#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdatomic.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"

#include "uart_link.h"
#include "audio.h"
#include "driver/gpio.h"
#include "nfc.h"
#include "nfc_card_filter.h"
#include "sd_card.h"

static const char *TAG = "CATAN_WROOM";

/*
 * Embedded sound files.
 * These linker symbols match the existing audio_test implementation.
 */
extern const uint8_t ka_ching_start[]
    asm("_binary_ka_ching_raw_start");

extern const uint8_t ka_ching_end[]
    asm("_binary_ka_ching_raw_end");

extern const uint8_t error_start[]
    asm("_binary_error_raw_start");

extern const uint8_t error_end[]
    asm("_binary_error_raw_end");


#include "freertos/queue.h"
#include "store_link.h"
#include "boards.h"
#include "checkoff_audio.h"
#include "esp_timer.h"
static QueueHandle_t sounds;
// Zero outside TEST. Used only for tagged telemetry and canceling queued demo audio.
static atomic_uint test_session;
typedef struct {int cue;bool checkoff;uint32_t session,event;int64_t requested_us;} audio_request_t;
static bool queue_sound(int cue){audio_request_t r={.cue=cue};return xQueueSend(sounds,&r,0)==pdTRUE;}

#define CLIP(n) extern const uint8_t n##_s[] asm("_binary_" #n "_raw_start"), n##_e[] asm("_binary_" #n "_raw_end")
CLIP(dice_louder);CLIP(build);CLIP(robber);
static const uint8_t *starts[]={dice_louder_s,build_s,robber_s,ka_ching_start,ka_ching_start,error_start};
static const uint8_t *ends[]={dice_louder_e,build_e,robber_e,ka_ching_end,ka_ching_end,error_end};
// Momentary BOOT press after startup auditions the same dice clip without the S3.
static void speaker_button(void *unused){
 gpio_config_t cfg={.pin_bit_mask=1ULL<<GPIO_NUM_0,.mode=GPIO_MODE_INPUT,.pull_up_en=GPIO_PULLUP_ENABLE,.intr_type=GPIO_INTR_DISABLE};
 if(gpio_config(&cfg)!=ESP_OK){vTaskDelete(NULL);return;}
 int armed=0,stable=0,prev=-1;
 for(;;){int level=gpio_get_level(GPIO_NUM_0);
  stable=(level==prev)?(stable<4?stable+1:4):0;prev=level;
  if(stable==3){if(level)armed=1;else if(armed){int cue=0;armed=0;ESP_LOGI(TAG,"Local dice test");queue_sound(cue);}}
  vTaskDelay(pdMS_TO_TICKS(20));}
}
static void audio_worker(void *arg){
 audio_request_t r;
 for(;;)if(xQueueReceive(sounds,&r,portMAX_DELAY)){
  if(r.checkoff && atomic_load(&test_session)!=r.session)continue;
  if(r.checkoff){
   int64_t us=esp_timer_get_time();char msg[128];
   // Dispatch is software evidence, NOT a measurement of acoustic onset.
   snprintf(msg,sizeof msg,"TEST:AUDIO:DISPATCH:%08x:%u:%d:%u:%u\n",(unsigned)r.session,(unsigned)r.event,r.cue,(unsigned)((us-r.requested_us)/1000),(unsigned)(us/1000));
   uart_link_send(msg);ESP_LOGI(TAG,"CHECKOFF event=%u cue=%d dispatch_ms=%u queue_ms=%u",(unsigned)r.event,r.cue,(unsigned)(us/1000),(unsigned)((us-r.requested_us)/1000));
  }
  play_sound(starts[r.cue],ends[r.cue]);
  if(r.checkoff){char msg[96];snprintf(msg,sizeof msg,"TEST:AUDIO:DONE:%08x:%u\n",(unsigned)r.session,(unsigned)r.event);uart_link_send(msg);}
 }
}
// 0 = checking, 1 = mounted and read/write verified, -1 = unavailable.
static atomic_int sd_state;
static atomic_bool reader_offline = true;

// Temporary fault-isolation telemetry. No UIDs are logged and no scan, binding,
// retry or debounce policy is changed. A separate task can report a blocked scan.
enum { NFC_DIAG_START, NFC_DIAG_INIT, NFC_DIAG_SCAN, NFC_DIAG_FILTER,
       NFC_DIAG_FORWARD, NFC_DIAG_HEALTH, NFC_DIAG_IDLE };
static atomic_uint nfc_diag_stage, nfc_diag_since;
static atomic_uint nfc_diag_loops, nfc_diag_reads, nfc_diag_emitted;
static atomic_uint nfc_diag_suppressed, nfc_diag_misses, nfc_diag_health;
static atomic_uint nfc_diag_s3_polls;
static void nfc_diag_at(unsigned stage)
{
    atomic_store(&nfc_diag_since, (unsigned)xTaskGetTickCount());
    atomic_store(&nfc_diag_stage, stage);
}
static void nfc_diag_task(void *arg)
{
    (void)arg;
    static const char *const stages[] = {"start", "init", "scan", "filter", "forward", "health", "idle"};
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(5000));
        unsigned stage = atomic_load(&nfc_diag_stage);
        unsigned age = ((unsigned)xTaskGetTickCount() - atomic_load(&nfc_diag_since)) * portTICK_PERIOD_MS;
        ESP_LOGI(TAG, "NFC_DIAG stage=%s age_ms=%u loops=%u reads=%u sent=%u suppressed=%u misses=%u health=%u s3_polls=%u offline=%d",
                 stage < sizeof(stages)/sizeof(stages[0]) ? stages[stage] : "invalid",
                 age, atomic_load(&nfc_diag_loops), atomic_load(&nfc_diag_reads),
                 atomic_load(&nfc_diag_emitted), atomic_load(&nfc_diag_suppressed),
                 atomic_load(&nfc_diag_misses), atomic_load(&nfc_diag_health),
                 atomic_load(&nfc_diag_s3_polls), atomic_load(&reader_offline));
    }
}

#define SD_READY_POLL_MS 750
#define SD_RETRY_MS 1500
#define SD_REMOVAL_CONFIRMATIONS 2

static const char *sd_status_message(void)
{
    int state = atomic_load(&sd_state);
    return state > 0 ? "SD:READY\n" : state < 0 ? "SD:ERROR\n" : "SD:CHECKING\n";
}

static void sd_publish_state(int state)
{
    if (atomic_exchange(&sd_state, state) != state) {
        uart_link_send(sd_status_message());
    }
}

static void sd_monitor_task(void *arg)
{
    (void)arg;
    int missing_checks = 0;
    for (;;) {
        if (!sd_is_ready()) {
            // Failed mounts stay at ERROR; do not flicker to CHECKING on every retry.
            esp_err_t err = sd_init();
            if (err == ESP_OK) {
                sd_publish_state(0);
                // Give the S3 one display refresh before the read/write check.
                vTaskDelay(pdMS_TO_TICKS(300));
                err = sd_self_test();
                if (err == ESP_OK) {
                    missing_checks = 0;
                    sd_publish_state(1);
                    vTaskDelay(pdMS_TO_TICKS(SD_READY_POLL_MS));
                    continue;
                }
                esp_err_t cleanup = sd_unmount();
                if (cleanup != ESP_OK) {
                    ESP_LOGW(TAG, "SD cleanup failed: %s", esp_err_to_name(cleanup));
                }
            }
            sd_publish_state(-1);
            ESP_LOGW(TAG, "SD unavailable: %s", esp_err_to_name(err));
            vTaskDelay(pdMS_TO_TICKS(SD_RETRY_MS));
            continue;
        }

        esp_err_t err = sd_check_media();
        if (err == ESP_OK) {
            missing_checks = 0;
        } else if (++missing_checks >= SD_REMOVAL_CONFIRMATIONS) {
            ESP_LOGW(TAG, "SD media lost: %s", esp_err_to_name(err));
            sd_publish_state(-1);
            esp_err_t cleanup = sd_unmount();
            if (cleanup != ESP_OK) {
                ESP_LOGW(TAG, "SD cleanup failed: %s", esp_err_to_name(cleanup));
            }
            missing_checks = 0;
            vTaskDelay(pdMS_TO_TICKS(SD_RETRY_MS));
            continue;
        }
        vTaskDelay(pdMS_TO_TICKS(SD_READY_POLL_MS));
    }
}

static void uart_receive_task(void *arg)
{
    (void)arg;
    char line[UART_LINK_LINE_SIZE];
    checkoff_audio_t checkoff={0};
    for (;;) {
        atomic_store(&test_session,checkoff_live(&checkoff,(uint32_t)(esp_timer_get_time()/1000))?checkoff.session:0);
        if (uart_link_read_line(line, sizeof(line), 100) <= 0) {
            continue;
        }
        if (strcmp(line, "S3:READY") == 0) {
            atomic_fetch_add(&nfc_diag_s3_polls, 1);
            uart_link_send("WROOM:READY\n");
            uart_link_send(atomic_load(&reader_offline)?"NFC:OFFLINE\n":"NFC:READY\n");
            uart_link_send(sd_status_message());
        } else if(!strncmp(line,"TEST:",5)){
            uint32_t session=0,event=0;int cue=0;char reply[96];
            unsigned requested=0;int used=0;
            if(sscanf(line,"TEST:STATS:%8x%n",&requested,&used)==1&&line[used]==0&&requested==atomic_load(&test_session)&&requested){
                snprintf(reply,sizeof reply,"TEST:NFC:%08x:%u:%u:%u:%u\n",requested,
                         atomic_load(&nfc_diag_reads),atomic_load(&nfc_diag_emitted),
                         atomic_load(&nfc_diag_suppressed),atomic_load(&nfc_diag_misses));
                uart_link_send(reply);continue;
            }
            int result=checkoff_audio_command(&checkoff,line,(uint32_t)(esp_timer_get_time()/1000),&session,&event,&cue);
            atomic_store(&test_session,checkoff.active?checkoff.session:0);
            if(!strncmp(line,"TEST:OPEN:",10)&&result==0&&checkoff.active){
                snprintf(reply,sizeof reply,"TEST:READY:%08x\n",(unsigned)checkoff.session);uart_link_send(reply);
            }
            if(result==1){
                audio_request_t r={.cue=cue,.checkoff=true,.session=session,.event=event,.requested_us=esp_timer_get_time()};
                if(xQueueSend(sounds,&r,0)!=pdTRUE){snprintf(reply,sizeof reply,"TEST:AUDIO:QUEUE_FULL:%08x:%u\n",(unsigned)session,(unsigned)event);uart_link_send(reply);}
            }else if(result==2){snprintf(reply,sizeof reply,"TEST:AUDIO:DUP:%08x:%u\n",(unsigned)session,(unsigned)event);uart_link_send(reply);ESP_LOGI(TAG,"CHECKOFF duplicate suppressed event=%u",(unsigned)event);}
        } else if(!strncmp(line,"SOUND:",6)){
            static unsigned session,seq;unsigned a,b;char cue[16];
            if(sscanf(line+6,"%x:%u:%15s",&a,&b,cue)!=3)continue;
            const unsigned test=atomic_load(&test_session);
            if(a==session&&b<=seq){
                if(test){char reply[96];snprintf(reply,sizeof reply,"TEST:AUDIO:DUP:%08x:%u\n",test,b);uart_link_send(reply);}
                continue;
            }
            session=a;seq=b;const char* names[]={"DICE","BUILD","ROBBER","SCAN","TRADE","ERROR"};
            for(int i=0;i<6;i++)if(!strcmp(cue,names[i])){
                ESP_LOGI(TAG,"Cue %s (seq %u)",cue,b);
                if(test){
                    audio_request_t r={.cue=i,.checkoff=true,.session=test,.event=b,.requested_us=esp_timer_get_time()};
                    if(xQueueSend(sounds,&r,0)!=pdTRUE){char reply[96];snprintf(reply,sizeof reply,"TEST:AUDIO:QUEUE_FULL:%08x:%u\n",test,b);uart_link_send(reply);}
                }else if(!queue_sound(i))ESP_LOGW(TAG,"Audio queue full");
                break;
            }
        } else if(!board_uart_request(line)) store_line(line);
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "Starting CATAN WROOM controller");

    audio_init();

    sounds=xQueueCreate(16,sizeof(audio_request_t));
    assert(sounds);xTaskCreate(audio_worker,"sound",3072,NULL,4,NULL);
    uart_link_init();
    if (xTaskCreate(uart_receive_task, "uart_receive", 4096, NULL, 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Unable to create UART receive task");
        ESP_ERROR_CHECK(ESP_ERR_NO_MEM);
    }
    uart_link_send("WROOM:READY\n");

    // The SD monitor owns mount/retry work; NFC and audio continue independently.
    esp_err_t sd_err = sd_prepare();
    if (sd_err == ESP_OK) {
        if (xTaskCreate(sd_monitor_task, "sd_monitor", 8192, NULL, 4, NULL) != pdPASS) {
            sd_err = ESP_ERR_NO_MEM;
        }
    }
    if (sd_err != ESP_OK) {
        sd_publish_state(-1);
        ESP_LOGE(TAG, "SD monitor unavailable: %s", esp_err_to_name(sd_err));
    }

    board_ble_start();
    ESP_LOGI(TAG,"Audio v3 ready: tap BOOT for local dice test");
    xTaskCreate(speaker_button,"speaker_btn",3072,NULL,3,NULL);
    ESP_LOGI(TAG, "Waiting for NFC fob");

    if (xTaskCreate(nfc_diag_task, "nfc_diag", 3072, NULL, 2, NULL) != pdPASS) {
        ESP_ERROR_CHECK(ESP_ERR_NO_MEM);
    }

    // Reader recovery runs independently of SD/BLE/audio. A missing card is
    // normal; a failed firmware-version query means transport needs recovery.
    uint8_t uid[7], n;
    bool reader_ready = false;
    nfc_card_filter_t card_filter = {0};
    TickType_t health_at = 0;
    unsigned scan_failures = 0;
    for (;;) {
        atomic_fetch_add(&nfc_diag_loops, 1);
        if (!reader_ready) {
            nfc_diag_at(NFC_DIAG_INIT);
            atomic_store(&reader_offline, true);
            uart_link_send("NFC:OFFLINE\n");
            if (!nfc_init()) {
                vTaskDelay(pdMS_TO_TICKS(3000));
                continue;
            }
            reader_ready = true;
            memset(&card_filter, 0, sizeof card_filter);
            health_at = xTaskGetTickCount();
            scan_failures = 0;
            // Initialization alone is insufficient. Publish READY only after
            // the scan command returns a valid card or zero-target response.
        }
        nfc_diag_at(NFC_DIAG_SCAN);
        const unsigned scan_session=atomic_load(&test_session);
        const int64_t scan_started=scan_session?esp_timer_get_time():0;
        nfc_scan_result_t scan = nfc_scan_uid(uid, &n, 500);
        const unsigned scan_us=scan_session?(unsigned)(esp_timer_get_time()-scan_started):0;
        bool recover = nfc_scan_needs_recovery(&scan_failures, scan);
        if (scan != NFC_SCAN_FAULT && atomic_exchange(&reader_offline, false)) {
            uart_link_send("NFC:READY\n");
        }
        if (scan == NFC_SCAN_CARD) {
            atomic_fetch_add(&nfc_diag_reads, 1);
            nfc_diag_at(NFC_DIAG_FILTER);
            // A scan spanning TEST OPEN/CLOSE belongs to neither presentation.
            // Leave the unchanged debounce state untouched and let the next
            // ordinary poll see the card; never consume an untaggable new UID.
            if (scan_session == atomic_load(&test_session) &&
                nfc_card_filter_update(&card_filter, uid, n,
                    (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS))) {
                char line[32] = "UID:";
                for (int i = 0; i < n; ++i) snprintf(line + 4 + 2 * i, 3, "%02X", uid[i]);
                strcat(line, "\n");
                ESP_LOGI(TAG, "NFC card detected (%u-byte UID); forwarding to S3", n);
                nfc_diag_at(NFC_DIAG_FORWARD);
                uart_link_send(line);
                if(scan_session&&scan_session==atomic_load(&test_session)){
                    char tagged[96];line[4+2*n]=0;
                    snprintf(tagged,sizeof tagged,"TEST:UID:%08x:%u:%s\n",scan_session,scan_us,line+4);
                    uart_link_send(tagged);
                }
                atomic_fetch_add(&nfc_diag_emitted, 1);
            } else {
                atomic_fetch_add(&nfc_diag_suppressed, 1);
            }
        } else if (scan == NFC_SCAN_EMPTY) {
            atomic_fetch_add(&nfc_diag_misses, 1);
            nfc_card_filter_update(&card_filter, NULL, 0,
                (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS));
        } else {
            ESP_LOGW(TAG, "NFC scan fault %u/3: %s", scan_failures, nfc_last_scan_error());
            // A failed exchange says nothing about whether a held card moved.
            // Do not feed it into the card-removal debounce filter.
            if (recover) {
                atomic_store(&reader_offline, true);
                uart_link_send("NFC:OFFLINE\n");
                reader_ready = false;
                nfc_diag_at(NFC_DIAG_IDLE);
                vTaskDelay(pdMS_TO_TICKS(1500));
                continue;
            }
        }
        if (xTaskGetTickCount() - health_at >= pdMS_TO_TICKS(5000)) {
            health_at = xTaskGetTickCount();
            nfc_diag_at(NFC_DIAG_HEALTH);
            bool healthy = nfc_is_responsive();
            atomic_fetch_add(&nfc_diag_health, 1);
            if (!healthy) {
                ESP_LOGW(TAG, "NFC transport lost; reinitializing reader");
                reader_ready = false;
                atomic_store(&reader_offline, true);
                uart_link_send("NFC:OFFLINE\n");
            }
        }
        nfc_diag_at(NFC_DIAG_IDLE);
        vTaskDelay(pdMS_TO_TICKS(30));
    }
}
