#include <stdbool.h>
#include <stdint.h>

#include "esp_log.h"
#include "driver/gpio.h"
#include "pn532.h"
#include "nfc.h"

#define PN532_SDA 32
#define PN532_SCL 33

static const char *TAG = "CATAN_NFC";

static pn532_t pn532;
static bool bus_initialized;

bool nfc_init(void)
{
    ESP_LOGI(TAG, "Starting PN532 NFC");

    ESP_LOGI(TAG, "I2C SDA GPIO%d, SCL GPIO%d, address 0x%02X, 100 kHz",
             PN532_SDA, PN532_SCL, PN532_I2C_ADDRESS);
    // Reuse the I2C bus when the reader is powered later than the controller.
    esp_err_t err = bus_initialized ? i2c_master_bus_reset(pn532._i2c_bus)
                                     : pn532_i2c_init(&pn532, PN532_SDA, PN532_SCL);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "PN532 I2C initialization failed: %s", esp_err_to_name(err));
        return false;
    }

    bus_initialized = true;
    pn532_begin(&pn532);

    // Probe separately so wiring/mode/address failures are distinguishable
    // from a reader that ACKs I2C but returns an invalid PN532 frame.
    esp_err_t probe = i2c_master_probe(pn532._i2c_bus, PN532_I2C_ADDRESS, 100);
    if (probe != ESP_OK) {
        ESP_LOGW(TAG, "No I2C ACK at 0x24: %s; SDA=%d SCL=%d",
                 esp_err_to_name(probe), gpio_get_level(PN532_SDA), gpio_get_level(PN532_SCL));
        return false;
    }
    ESP_LOGI(TAG, "PN532 I2C address acknowledged");
    uint32_t version = pn532_getFirmwareVersion(&pn532);

    if (!version) {
        ESP_LOGE(TAG, "PN532 not detected!");
        return false;
    }

    ESP_LOGI(TAG, "PN532 detected!");

    if (!pn532_SAMConfig(&pn532)) {
        ESP_LOGE(TAG, "SAM configuration failed!");
        return false;
    }

    // Return a no-target result instead of leaving an infinite RF scan pending
    // and repeatedly aborting it after a short host timeout.
    if (!pn532_setPassiveActivationRetries(&pn532, 1)) {
        ESP_LOGE(TAG, "Passive activation configuration failed");
        return false;
    }
    ESP_LOGI(TAG, "SAM configured successfully");
    ESP_LOGI(TAG, "NFC ready");

    return true;
}

bool nfc_is_responsive(void)
{
    return bus_initialized && pn532_getFirmwareVersion(&pn532) != 0;
}

const char *nfc_last_scan_error(void)
{
    return pn532._exchange_error ? pn532._exchange_error : "invalid target response";
}

nfc_scan_result_t nfc_scan_uid(
    uint8_t *uid,
    uint8_t *uid_length,
    uint16_t timeout_ms
)
{
    bool card = pn532_readPassiveTargetID(
        &pn532,
        PN532_MIFARE_ISO14443A,
        uid,
        uid_length,
        timeout_ms
    );
    return nfc_scan_classify(card, pn532._i2c_response, pn532._i2c_response_len);
}
