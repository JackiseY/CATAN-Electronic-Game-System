#ifndef CATAN_NFC_H
#define CATAN_NFC_H

#include <stdbool.h>
#include <stdint.h>
#include "nfc_scan_status.h"

bool nfc_init(void);
// Checks transport independently of whether a card is present.
bool nfc_is_responsive(void);

const char *nfc_last_scan_error(void);
nfc_scan_result_t nfc_scan_uid(
    uint8_t *uid,
    uint8_t *uid_length,
    uint16_t timeout_ms
);

#endif
