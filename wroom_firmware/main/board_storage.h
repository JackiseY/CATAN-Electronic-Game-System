#pragma once
#include "board_config.h"
#include "esp_err.h"
// Caller serializes board operations. SD driver independently guards mount and I/O.
esp_err_t board_storage_get(int slot, board_config_t *out);
esp_err_t board_storage_save(int slot, const char *json, size_t length, board_config_t *out);
