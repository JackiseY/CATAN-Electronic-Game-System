#include "board_storage.h"
#include "sd_card.h"
#include <stdio.h>
#include <string.h>
// Two generations per logical slot keep the previous JSON available after a
// torn write. Metadata is committed only after JSON fsync and read-back.
typedef struct { uint32_t magic,generation,length,hash,check; } record_t;
static char scratch[BOARD_JSON_MAX+1];
static void filename(char out[16], int slot, int bank, const char *extension) {
    snprintf(out,16,"B%d%c.%s",slot+1,'A'+bank,extension);
}
static bool read_bank(int slot,int bank,record_t *r,board_config_t *out) {
    char path[16]; size_t size=0; filename(path,slot,bank,"MET");
    if(sd_read_file(path,r,sizeof(*r),&size)!=ESP_OK || size!=sizeof(*r) ||
       r->magic!=0x424A5331u || !r->generation || !r->length || r->length>BOARD_JSON_MAX ||
       r->check!=board_hash(r,offsetof(record_t,check))) return false;
    filename(path,slot,bank,"JSON");
    if(sd_read_file(path,scratch,BOARD_JSON_MAX,&size)!=ESP_OK || size!=r->length ||
       board_hash(scratch,size)!=r->hash || !board_config_parse(scratch,size,out)) return false;
    out->generation=r->generation; return true;
}
static int latest(int slot,record_t *record,board_config_t *out) {
    record_t r; board_config_t candidate; int best=-1;
    for(int bank=0;bank<2;++bank) if(read_bank(slot,bank,&r,&candidate) && (best<0 || r.generation>record->generation)) {
        best=bank; *record=r; *out=candidate;
    }
    return best;
}
esp_err_t board_storage_get(int slot,board_config_t *out) {
    if(slot<0 || slot>=BOARD_SLOT_COUNT || !out) return ESP_ERR_INVALID_ARG;
    if(!sd_is_ready()) return ESP_ERR_INVALID_STATE;
    record_t r={0}; return latest(slot,&r,out)>=0 ? ESP_OK : ESP_ERR_NOT_FOUND;
}
esp_err_t board_storage_save(int slot,const char *json,size_t length,board_config_t *out) {
    board_config_t parsed;
    if(slot<0 || slot>=BOARD_SLOT_COUNT || !out || !board_config_parse(json,length,&parsed)) return ESP_ERR_INVALID_ARG;
    if(!sd_is_ready()) return ESP_ERR_INVALID_STATE;
    record_t old={0}; board_config_t previous;
    int bank=latest(slot,&old,&previous)==0 ? 1 : 0;
    if(old.generation==UINT32_MAX) return ESP_ERR_INVALID_STATE;
    record_t r={.magic=0x424A5331u,.generation=old.generation+1,.length=length,.hash=board_hash(json,length)};
    r.check=board_hash(&r,offsetof(record_t,check));
    char path[16]; filename(path,slot,bank,"JSON");
    esp_err_t err=sd_write_file(path,json,length); size_t size=0;
    if(err!=ESP_OK) return err;
    if(sd_read_file(path,scratch,BOARD_JSON_MAX,&size)!=ESP_OK || size!=length || memcmp(scratch,json,length)) return ESP_FAIL;
    filename(path,slot,bank,"MET");
    err=sd_write_file(path,&r,sizeof(r)); if(err!=ESP_OK) return err;
    record_t checked;
    if(!read_bank(slot,bank,&checked,out) || checked.generation!=r.generation || checked.hash!=r.hash) return ESP_FAIL;
    return ESP_OK;
}
