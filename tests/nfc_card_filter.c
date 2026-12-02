#include "../wroom_firmware/main/nfc_card_filter.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 nfc_card_filter_t s={0};uint8_t a[]={1,2,3,4},b[]={5,6,7,8},c[]={1,2,3,4,5,6,7};
 assert(nfc_card_filter_update(&s,a,4,0));
 assert(!nfc_card_filter_update(&s,a,4,100));
 // No empty scan between two different physical cards: the old global latch lost B.
 assert(nfc_card_filter_update(&s,b,4,150));
 assert(!nfc_card_filter_update(&s,b,4,200));
 assert(nfc_card_filter_update(&s,a,4,250));
 assert(!nfc_card_filter_update(&s,NULL,0,300));
 assert(!nfc_card_filter_update(&s,a,4,400)); // transient miss
 assert(!nfc_card_filter_update(&s,NULL,0,500));
 assert(!nfc_card_filter_update(&s,NULL,0,800));
 assert(nfc_card_filter_update(&s,a,4,850)); // removed and retapped
 assert(nfc_card_filter_update(&s,c,7,900));
 assert(!nfc_card_filter_update(&s,c,7,1000));
 assert(!nfc_card_filter_update(&s,NULL,0,UINT32_MAX-100));
 assert(!nfc_card_filter_update(&s,NULL,0,250));
 assert(nfc_card_filter_update(&s,c,7,300)); // timer wrap
 puts("NFC held-card, rapid swap, removal, 7-byte UID and timer-wrap checks passed");
}
