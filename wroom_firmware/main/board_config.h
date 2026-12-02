#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define BOARD_JSON_MAX 8192
#define BOARD_SLOT_COUNT 3
// Canonical r0c0..r4c2 row order; terrain nibble matches the S3 resource enum.
typedef struct { uint8_t cells[19]; uint8_t robber; uint32_t generation; } board_config_t;
uint32_t board_hash(const void *data, size_t length);
bool board_cells_valid(const uint8_t cells[19], unsigned robber);
bool board_config_parse(const char *json, size_t length, board_config_t *out);
