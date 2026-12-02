#include "boards.h"
#include "board_storage.h"
#include "sd_card.h"
#include "uart_link.h"
#include <stdio.h>
#include <string.h>
#include "esp_log.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

// Keep the teammate's service UUID; v1 JSON uses new characteristics so an
// old 20-byte uploader cannot silently lose the Robber or overwrite JSON slots.
static ble_uuid128_t service=BLE_UUID128_INIT(1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0xca);
static ble_uuid128_t upload=BLE_UUID128_INIT(3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0xca);
static ble_uuid128_t status_uuid=BLE_UUID128_INIT(4,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0xca);
enum {IDLE, RECEIVING, SAVING, SAVED, FAILED};
enum {OK, PROTOCOL, SIZE, HASH, JSON, SD, BUSY};
static const char *TAG="CATAN_BOARD";
static SemaphoreHandle_t storage_lock,transfer_lock;
static TaskHandle_t worker;
static uint16_t status_handle;
static uint8_t state,slot,failure,addr;
static uint16_t received,expected;
static uint32_t expected_hash,generation;
static TickType_t touched;
static char payload[BOARD_JSON_MAX+1];
static uint16_t get16(const uint8_t*p){return p[0]|((uint16_t)p[1]<<8);}
static uint32_t get32(const uint8_t*p){return get16(p)|((uint32_t)get16(p+2)<<16);}
static void put16(uint8_t*p,uint16_t n){p[0]=n;p[1]=n>>8;}
static void put32(uint8_t*p,uint32_t n){put16(p,n);put16(p+2,n>>16);}
static void fail(unsigned code){state=FAILED;failure=code;}

esp_err_t board_fetch(int index,board_config_t*out) {
    if(!storage_lock) return ESP_ERR_INVALID_STATE;
    xSemaphoreTake(storage_lock,portMAX_DELAY);
    esp_err_t err=board_storage_get(index,out);
    xSemaphoreGive(storage_lock);return err;
}
// UART carries the validated game data; the full JSON remains on SD. Request
// IDs reject delayed replies; the checksum covers all text before the final ':' .
bool board_uart_request(const char *line) {
    if(strncmp(line,"BOARDV1:",8)) return false;
    unsigned index,request; int used=0;
    if(sscanf(line,"BOARDV1:%u:%8x%n",&index,&request,&used)!=2 || line[used] || index>=3) return true;
    board_config_t board; char message[120];
    if(board_fetch(index,&board)!=ESP_OK) {
        snprintf(message,sizeof(message),"BOARDV1:ERR:%u:%08x\n",index,request);
    } else {
        int n=snprintf(message,sizeof(message),"BOARDV1:%u:%08x:%08x:%u:",index,request,(unsigned)board.generation,board.robber);
        for(int i=0;i<19;++i) {snprintf(message+n,3,"%02X",board.cells[i]);n+=2;}
        uint32_t hash=board_hash(message,n);
        snprintf(message+n,sizeof(message)-n,":%08x\n",(unsigned)hash);
    }
    uart_link_send(message);return true;
}
static void save_task(void *unused) {
    (void)unused;
    for(;;) {
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        // SAVING makes the payload immutable until this worker completes.
        board_config_t board; esp_err_t err;
        if(!board_config_parse(payload,expected,&board)) err=ESP_ERR_INVALID_ARG;
        else {
            xSemaphoreTake(storage_lock,portMAX_DELAY);
            err=board_storage_save(slot,payload,expected,&board);
            xSemaphoreGive(storage_lock);
        }
        xSemaphoreTake(transfer_lock,portMAX_DELAY);
        if(err==ESP_OK){state=SAVED;failure=OK;generation=board.generation;}
        else fail(err==ESP_ERR_INVALID_ARG?JSON:SD);
        ESP_LOGI(TAG,"JSON slot %u: %s, %u bytes, hash %08lx",slot+1,state==SAVED?"saved and verified":"rejected",expected,(unsigned long)expected_hash);
        xSemaphoreGive(transfer_lock);
        ble_gatts_chr_updated(status_handle);
    }
}
static int access(uint16_t conn,uint16_t attr,struct ble_gatt_access_ctxt *c,void *arg) {
    (void)conn;(void)attr;
    if(xSemaphoreTake(transfer_lock,pdMS_TO_TICKS(100))!=pdTRUE) return BLE_ATT_ERR_INSUFFICIENT_RES;
    int result=0;
    if(arg) {
        uint8_t response[16]={1,state,slot,failure};
        put16(response+4,received);put16(response+6,expected);put32(response+8,expected_hash);put32(response+12,generation);
        if(os_mbuf_append(c->om,response,sizeof(response))) result=BLE_ATT_ERR_INSUFFICIENT_RES;
    } else {
        uint8_t packet[244];int n=OS_MBUF_PKTLEN(c->om);
        if(n<1 || n>(int)sizeof(packet) || os_mbuf_copydata(c->om,0,n,packet)) result=BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        else if(state==SAVING) result=BLE_ATT_ERR_UNLIKELY;
        else if(packet[0]==1 && n==8) {
            slot=packet[1];expected=get16(packet+2);expected_hash=get32(packet+4);received=0;generation=0;failure=OK;
            if(slot>=BOARD_SLOT_COUNT || !expected || expected>BOARD_JSON_MAX) fail(SIZE);
            else if(!sd_is_ready()) fail(SD);
            else state=RECEIVING;
            touched=xTaskGetTickCount();
        } else if(packet[0]==4 && n==1) {state=IDLE;received=expected=0;failure=OK;}
        else if(state!=RECEIVING || xTaskGetTickCount()-touched>pdMS_TO_TICKS(30000)) fail(PROTOCOL);
        else if(packet[0]==2 && n>3) {
            unsigned offset=get16(packet+1);
            if(offset!=received || received+(unsigned)n-3>expected) fail(SIZE);
            else {memcpy(payload+received,packet+3,n-3);received+=n-3;touched=xTaskGetTickCount();}
        } else if(packet[0]==3 && n==1) {
            if(received!=expected) fail(SIZE);
            else if(board_hash(payload,received)!=expected_hash) fail(HASH);
            else {payload[received]=0;state=SAVING;xTaskNotifyGive(worker);}
        } else fail(PROTOCOL);
    }
    xSemaphoreGive(transfer_lock);
    return result;
}
static const struct ble_gatt_chr_def chars[]={
 {.uuid=&upload.u,.access_cb=access,.flags=BLE_GATT_CHR_F_WRITE},
 {.uuid=&status_uuid.u,.access_cb=access,.arg=(void*)1,.val_handle=&status_handle,.flags=BLE_GATT_CHR_F_READ|BLE_GATT_CHR_F_NOTIFY}, {0}};
static const struct ble_gatt_svc_def services[]={
 {.type=BLE_GATT_SVC_TYPE_PRIMARY,.uuid=&service.u,.characteristics=chars},{0}};
static void advertise(void);
static int event(struct ble_gap_event*e,void*a) {
    (void)a;
    if(e->type==BLE_GAP_EVENT_DISCONNECT) {
        xSemaphoreTake(transfer_lock,portMAX_DELAY);
        if(state==RECEIVING) {state=IDLE;received=expected=0;}
        xSemaphoreGive(transfer_lock);advertise();
    } else if(e->type==BLE_GAP_EVENT_CONNECT && e->connect.status) advertise();
    else if(e->type==BLE_GAP_EVENT_ADV_COMPLETE) advertise();
    return 0;
}
static void advertise(void) {
    struct ble_hs_adv_fields f={0};f.flags=BLE_HS_ADV_F_DISC_GEN|BLE_HS_ADV_F_BREDR_UNSUP;
    f.uuids128=&service;f.num_uuids128=1;f.uuids128_is_complete=1;
    if(ble_gap_adv_set_fields(&f)) return;
    struct ble_hs_adv_fields scan={0};const char*name="CATAN Board";
    scan.name=(const uint8_t*)name;scan.name_len=strlen(name);scan.name_is_complete=1;
    ble_gap_adv_rsp_set_fields(&scan);
    struct ble_gap_adv_params p={0};p.conn_mode=BLE_GAP_CONN_MODE_UND;p.disc_mode=BLE_GAP_DISC_MODE_GEN;
    int rc=ble_gap_adv_start(addr,NULL,BLE_HS_FOREVER,&p,event,NULL);
    if(rc) ESP_LOGW(TAG,"Advertising failed: %d",rc);
}
static void sync_host(void){if(!ble_hs_id_infer_auto(0,&addr))advertise();}
static void host(void*a){(void)a;nimble_port_run();nimble_port_freertos_deinit();}
void board_ble_start(void) {
    storage_lock=xSemaphoreCreateMutex();transfer_lock=xSemaphoreCreateMutex();
    if(!storage_lock||!transfer_lock) {ESP_LOGE(TAG,"Board locks unavailable");return;}
    if(xTaskCreate(save_task,"board_save",8192,NULL,4,&worker)!=pdPASS) {ESP_LOGE(TAG,"Board worker unavailable");return;}
    esp_err_t err=nvs_flash_init();
    if(err!=ESP_OK || (err=nimble_port_init())!=ESP_OK) {ESP_LOGE(TAG,"BLE init failed: %s",esp_err_to_name(err));return;}
    ble_svc_gap_init();ble_svc_gatt_init();ble_svc_gap_device_name_set("CATAN Board");ble_hs_cfg.sync_cb=sync_host;
    if(ble_gatts_count_cfg(services)||ble_gatts_add_svcs(services)) {ESP_LOGE(TAG,"GATT registration failed");return;}
    nimble_port_freertos_init(host);
}
