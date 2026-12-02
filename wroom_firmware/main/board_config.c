#include "board_config.h"
#include "cJSON.h"
#include <math.h>
#include <string.h>

uint32_t board_hash(const void *data, size_t length) {
    const uint8_t *p = data; uint32_t h = 2166136261u;
    while (length--) h = (h ^ *p++) * 16777619u;
    return h;
}
bool board_cells_valid(const uint8_t cells[19], unsigned robber) {
    if (robber >= 19) return false;
    int terrain[6] = {0}, numbers[13] = {0};
    const int expected[6] = {3,4,4,4,3,1};
    for (int i = 0; i < 19; ++i) {
        unsigned t = cells[i] >> 4, n = cells[i] & 15;
        if (t > 5 || (t == 5 ? n != 0 : (n < 2 || n > 12 || n == 7))) return false;
        ++terrain[t]; ++numbers[n];
    }
    for (int i = 0; i < 6; ++i) if (terrain[i] != expected[i]) return false;
    for (int i = 2; i <= 12; ++i) if (i != 7 && numbers[i] != ((i == 2 || i == 12) ? 1 : 2)) return false;
    return true;
}
static bool text_is(const cJSON *o, const char *key, const char *value) {
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(o, key);
    return cJSON_IsString(v) && strcmp(v->valuestring, value) == 0;
}
static int tile_index(const char *id) {
    static const int rows[] = {3,4,5,4,3}, offsets[] = {0,3,7,12,16};
    if (!id || strlen(id) != 4 || id[0] != 'r' || id[2] != 'c') return -1;
    int r = id[1]-'0', c = id[3]-'0';
    return r >= 0 && r < 5 && c >= 0 && c < rows[r] ? offsets[r]+c : -1;
}
static bool unique_keys(const cJSON *o) {
    for (const cJSON *a = o->child; a; a = a->next)
        for (const cJSON *b = a->next; b; b = b->next)
            if (!a->string || !b->string || !strcmp(a->string, b->string)) return false;
    return true;
}
// Limit parser recursion before cJSON, and reject embedded NUL / escaped NUL.
static bool bounded_json(const char *s, size_t n) {
    int depth = 0; bool quoted = false, escape = false;
    for (size_t i = 0; i < n; ++i) {
        unsigned char c = s[i]; if (!c) return false;
        if (quoted) {
            if (escape) { if(c=='u' && i+4<n && !memcmp(s+i+1,"0000",4)) return false; escape=false; }
            else if (c == '\\') escape = true; else if (c == '"') quoted = false;
        } else if (c == '"') quoted = true;
        else if (c == '{' || c == '[') { if (++depth > 8) return false; }
        else if (c == '}' || c == ']') { if (--depth < 0) return false; }
    }
    return depth == 0 && !quoted;
}
bool board_config_parse(const char *json, size_t length, board_config_t *out) {
    if (!json || !out || !length || length > BOARD_JSON_MAX || !bounded_json(json,length)) return false;
    const char *end = NULL;
    cJSON *root = cJSON_ParseWithLengthOpts(json,length,&end,false);
    bool ok = false; board_config_t result = {0};
    if (!root || !cJSON_IsObject(root) || !unique_keys(root)) goto done;
    while (end < json+length && (*end==' ' || *end=='\n' || *end=='\r' || *end=='\t')) ++end;
    if (end != json+length || !text_is(root,"schema","board_config_v1") ||
        !text_is(root,"layout","standard19") || !text_is(root,"orientation","user_anchor_v1")) goto done;
    const cJSON *id = cJSON_GetObjectItemCaseSensitive(root,"board_id");
    const cJSON *rev = cJSON_GetObjectItemCaseSensitive(root,"revision");
    if (!cJSON_IsString(id) || strlen(id->valuestring)!=36 || !cJSON_IsNumber(rev) ||
        !isfinite(rev->valuedouble) || rev->valuedouble<1 || rev->valuedouble>2147483647 || floor(rev->valuedouble)!=rev->valuedouble) goto done;
    for (int i=0;i<36;++i) {
        char c=id->valuestring[i];
        if(i==8||i==13||i==18||i==23) {if(c!='-') goto done;}
        else if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F'))) goto done;
    }
    const cJSON *robber = cJSON_GetObjectItemCaseSensitive(root,"robber_tile_id");
    int position = cJSON_IsString(robber) ? tile_index(robber->valuestring) : -1;
    if (position < 0) goto done;
    result.robber = (uint8_t)position;
    const cJSON *tiles = cJSON_GetObjectItemCaseSensitive(root,"tiles");
    if (!cJSON_IsArray(tiles) || cJSON_GetArraySize(tiles)!=19) goto done;
    uint32_t seen = 0;
    const char *names[] = {"hills","forest","pasture","fields","mountains","desert"};
    const cJSON *tile;
    cJSON_ArrayForEach(tile,tiles) {
        if (!cJSON_IsObject(tile) || !unique_keys(tile)) goto done;
        const cJSON *name = cJSON_GetObjectItemCaseSensitive(tile,"id");
        int index = cJSON_IsString(name) ? tile_index(name->valuestring) : -1;
        if (index < 0 || (seen & (1u << index))) goto done;
        seen |= 1u << index;
        int t = 0; while(t<6 && !text_is(tile,"terrain",names[t])) ++t;
        if(t==6) goto done;
        const cJSON *number = cJSON_GetObjectItemCaseSensitive(tile,"number");
        int n=0;
        if(t==5) { if(!cJSON_IsNull(number)) goto done; }
        else {
            if(!cJSON_IsNumber(number) || !isfinite(number->valuedouble) || number->valuedouble<2 || number->valuedouble>12 || floor(number->valuedouble)!=number->valuedouble) goto done;
            n=number->valueint;
        }
        result.cells[index]=(uint8_t)((t<<4)|n);
    }
    ok=board_cells_valid(result.cells,result.robber);
    if(ok) *out=result;
done:
    cJSON_Delete(root); return ok;
}
