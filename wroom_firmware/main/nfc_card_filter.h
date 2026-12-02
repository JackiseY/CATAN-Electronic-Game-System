#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
// Suppress a held card, but accept a different UID immediately. A brief missed
// read must not duplicate an action. Unsigned elapsed time handles clock wrap.
typedef struct { uint8_t uid[7],length; bool missing; uint32_t missing_at; } nfc_card_filter_t;
static inline bool nfc_card_filter_update(nfc_card_filter_t *s,const uint8_t *uid,uint8_t length,uint32_t now) {
 if(uid && (length==4||length==7)) {
  bool changed=s->length!=length || memcmp(s->uid,uid,length)!=0;
  bool removed=s->missing && (uint32_t)(now-s->missing_at)>=300;
  s->missing=false;
  if(changed||removed){memcpy(s->uid,uid,length);s->length=length;return true;}
 } else {
  if(!s->missing){s->missing=true;s->missing_at=now;}
  if((uint32_t)(now-s->missing_at)>=300)s->length=0;
 }
 return false;
}
