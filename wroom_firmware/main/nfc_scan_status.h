#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef enum { NFC_SCAN_CARD, NFC_SCAN_EMPTY, NFC_SCAN_FAULT } nfc_scan_result_t;
// Transport has already checked checksum/header. A missing response is not an
// empty RF field: only D5 4B 00 (a complete zero-target response) means no card.
static inline nfc_scan_result_t nfc_scan_classify(bool card, const uint8_t *frame, size_t length) {
    if (card) return NFC_SCAN_CARD;
    if (frame && length == 10 && frame[3] == 3 && frame[5] == 0xD5 &&
        frame[6] == 0x4B && frame[7] == 0) return NFC_SCAN_EMPTY;
    return NFC_SCAN_FAULT;
}
// A firmware-version probe must not clear failures of the actual scan command.
static inline bool nfc_scan_needs_recovery(unsigned *failures, nfc_scan_result_t result) {
    if (result != NFC_SCAN_FAULT) { *failures = 0; return false; }
    if (*failures < 3) ++*failures;
    return *failures >= 3;
}
