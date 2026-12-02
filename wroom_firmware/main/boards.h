#pragma once
#include "board_config.h"
#include "esp_err.h"
esp_err_t board_fetch(int slot, board_config_t *out);
void board_ble_start(void);
// Versioned, checksummed UART board request. Returns true if handled.
bool board_uart_request(const char *line);
