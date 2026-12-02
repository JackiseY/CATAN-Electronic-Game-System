#include "../wroom_firmware/main/nfc_scan_status.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    uint8_t empty[] = {0,0,255,3,253,213,75,0,224,0};
    assert(nfc_scan_classify(false, empty, sizeof empty) == NFC_SCAN_EMPTY);
    assert(nfc_scan_classify(false, empty, 0) == NFC_SCAN_FAULT); // stale response after timeout
    assert(nfc_scan_classify(false, empty, 9) == NFC_SCAN_FAULT);
    empty[6] = 3; assert(nfc_scan_classify(false, empty, sizeof empty) == NFC_SCAN_FAULT);
    empty[6] = 75; empty[7] = 1;
    assert(nfc_scan_classify(false, empty, sizeof empty) == NFC_SCAN_FAULT); // malformed UID
    assert(nfc_scan_classify(true, empty, sizeof empty) == NFC_SCAN_CARD);
    unsigned failures = 0;
    for (unsigned i=0;i<1000;++i) assert(!nfc_scan_needs_recovery(&failures,NFC_SCAN_EMPTY));
    assert(!nfc_scan_needs_recovery(&failures,NFC_SCAN_FAULT));
    assert(!nfc_scan_needs_recovery(&failures,NFC_SCAN_FAULT));
    assert(nfc_scan_needs_recovery(&failures,NFC_SCAN_FAULT));
    assert(nfc_scan_needs_recovery(&failures,NFC_SCAN_FAULT) && failures==3);
    assert(!nfc_scan_needs_recovery(&failures,NFC_SCAN_CARD) && failures==0);
    assert(!nfc_scan_needs_recovery(&failures,NFC_SCAN_FAULT));
    assert(!nfc_scan_needs_recovery(&failures,NFC_SCAN_EMPTY) && failures==0);
    puts("NFC empty-field / failed-command distinction and bounded recovery checks passed");
}
