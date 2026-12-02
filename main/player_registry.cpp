#include "player_registry.hpp"
#include "esp_log.h"
#include "esp_memory_utils.h"
#include "nvs.h"
#include "nvs_flash.h"

namespace player_registry {
static const char *TAG = "CARD_REGISTRY";

static bool fail(std::string& error, const char *operation, esp_err_t code) {
    error = std::string("Card storage ") + operation + ": " + esp_err_to_name(code);
    ESP_LOGE(TAG, "%s", error.c_str());
    return false;
}

static bool ready(std::string& error) {
    // Refuse unsafe callers before NVS can disable cache and crash a task
    // whose stack is in PSRAM. The LVGL task is configured for internal RAM.
    if (!esp_task_stack_is_sane_cache_disabled()) {
        error = "Card storage requires an internal-RAM task. Bindings were not saved.";
        ESP_LOGE(TAG, "%s", error.c_str());
        return false;
    }
    const esp_err_t result = nvs_flash_init();
    // Never erase NVS automatically: a recoverable fault must not lose identities.
    return result == ESP_OK || fail(error, "initialization failed", result);
}

bool load(Keys& out, std::string& error) {
    error.clear();
    if (!ready(error)) return false;
    nvs_handle_t handle;
    esp_err_t result = nvs_open("catan_cards", NVS_READONLY, &handle);
    if (result == ESP_ERR_NVS_NOT_FOUND) {
        error = "No saved card bindings. Open NFC CARD SETUP.";
        ESP_LOGW(TAG, "%s", error.c_str());
        return false;
    }
    if (result != ESP_OK) return fail(error, "open failed", result);
    Record record{};
    size_t size = sizeof record;
    result = nvs_get_blob(handle, "players_v1", &record, &size);
    nvs_close(handle);
    if (result != ESP_OK) return fail(error, "read failed", result);
    if (size != sizeof record || !decode(record, out)) {
        error = "Saved card bindings are invalid. Open NFC CARD SETUP.";
        ESP_LOGE(TAG, "%s", error.c_str());
        return false;
    }
    ESP_LOGI(TAG, "Loaded four fixed card bindings");
    return true;
}

bool save(const Keys& keys, std::string& error) {
    error.clear();
    Record record{};
    if (!encode(keys, record)) {
        error = "Bind four different cards before saving.";
        return false;
    }
    if (!ready(error)) return false;
    ESP_LOGI(TAG, "Saving four fixed card bindings from a cache-safe task");
    nvs_handle_t handle;
    esp_err_t result = nvs_open("catan_cards", NVS_READWRITE, &handle);
    if (result != ESP_OK) return fail(error, "open for writing failed", result);
    result = nvs_set_blob(handle, "players_v1", &record, sizeof record);
    if (result != ESP_OK) {
        nvs_close(handle);
        return fail(error, "write failed", result);
    }
    result = nvs_commit(handle);
    nvs_close(handle);
    if (result != ESP_OK) return fail(error, "commit failed", result);
    // Do not report success or replace the UI identities until read-back agrees.
    Keys readback;
    if (!load(readback, error)) return false;
    if (readback != keys) {
        error = "Card binding read-back mismatch. Please retry saving.";
        ESP_LOGE(TAG, "%s", error.c_str());
        return false;
    }
    ESP_LOGI(TAG, "Fixed card bindings committed and verified");
    return true;
}
} // namespace player_registry
