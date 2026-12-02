// Exercises the actual storage adapter with injected NVS failures. This does
// not emulate ESP32 cache behavior or replace a physical power-cycle test.
#include "../main/player_registry.hpp"
#include "nvs.h"
#include <cassert>
#include <iostream>
#include <vector>
static bool safe=true, corrupt=false, fail_init=false, fail_write=false, fail_commit=false;
static unsigned init_calls=0, writes=0, commits=0;
static std::vector<unsigned char> stored;
bool esp_task_stack_is_sane_cache_disabled(){return safe;}
const char *esp_err_to_name(esp_err_t e){return e==ESP_OK?"ESP_OK":"INJECTED_NVS_ERROR";}
esp_err_t nvs_flash_init(){++init_calls;return fail_init?ESP_FAIL:ESP_OK;}
esp_err_t nvs_open(const char *name,int mode,nvs_handle_t *h){
 assert(std::strcmp(name,"catan_cards")==0);*h=1;
 return mode==NVS_READONLY&&stored.empty()?ESP_ERR_NVS_NOT_FOUND:ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t,const char *key,const void *data,size_t size){
 assert(std::strcmp(key,"players_v1")==0);++writes;if(fail_write)return ESP_FAIL;
 const auto *p=static_cast<const unsigned char *>(data);stored.assign(p,p+size);return ESP_OK;
}
esp_err_t nvs_get_blob(nvs_handle_t,const char *key,void *out,size_t *size){
 assert(std::strcmp(key,"players_v1")==0);if(stored.empty())return ESP_ERR_NVS_NOT_FOUND;
 if(*size<stored.size())return ESP_FAIL;
 std::memcpy(out,stored.data(),stored.size());*size=stored.size();
 if(corrupt)static_cast<player_registry::Record *>(out)->uid[0][0]='A';
 return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t){++commits;return fail_commit?ESP_FAIL:ESP_OK;}
void nvs_close(nvs_handle_t){}
int main(){
 using namespace player_registry;
 const Keys fixed={"01020304","11121314","21222324","31323334"};
 Keys loaded;std::string error;
 assert(!load(loaded,error)&&!error.empty());
 safe=false;const auto before=init_calls;
 assert(!save(fixed,error)&&init_calls==before&&writes==0);
 assert(error.find("internal-RAM")!=std::string::npos);
 assert(!load(loaded,error)&&init_calls==before);
 safe=true;fail_init=true;
 assert(!save(fixed,error)&&writes==0);fail_init=false;
 auto invalid=fixed;invalid[1]=invalid[0];
 assert(!save(invalid,error)&&writes==0);
 fail_write=true;assert(!save(fixed,error)&&commits==0);fail_write=false;
 fail_commit=true;assert(!save(fixed,error)&&error.find("commit")!=std::string::npos);fail_commit=false;
 corrupt=true;assert(!save(fixed,error)&&error.find("mismatch")!=std::string::npos);corrupt=false;
 assert(save(fixed,error)&&error.empty());
 // Fresh application state must load the exact identities from the backend.
 loaded={};assert(load(loaded,error)&&loaded==fixed);
 stored[0]=99;const auto previous=loaded;
 assert(!load(loaded,error)&&loaded==previous);
 std::cout<<"Card storage: unsafe-stack rejection, NVS errors, read-back and reload passed\n";
}
