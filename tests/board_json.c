#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "board_storage.h"
#include "sd_card.h"
#include "cJSON.h"
static struct {char name[16];unsigned char data[8200];size_t size;} files[12];
static int count,fail_write;static bool ready=true;
bool sd_is_ready(void){return ready;}
esp_err_t sd_read_file(const char*n,void*p,size_t cap,size_t*length){
 if(!ready)return ESP_FAIL;
 for(int i=0;i<count;++i)if(!strcmp(n,files[i].name)){
  if(cap<files[i].size)return ESP_FAIL;memcpy(p,files[i].data,files[i].size);*length=files[i].size;return ESP_OK;}
 return ESP_ERR_NOT_FOUND;
}
esp_err_t sd_write_file(const char*n,const void*p,size_t size){
 if(!ready)return ESP_FAIL;int i=0;while(i<count&&strcmp(n,files[i].name))++i;
 if(i==count){assert(count<12);++count;snprintf(files[i].name,16,"%s",n);}
 bool fail=fail_write>0 && --fail_write==0;
 files[i].size=fail?size/2:size;memcpy(files[i].data,p,files[i].size);return fail?ESP_FAIL:ESP_OK;
}
static char* fixture(int robber){
 const int terrain[]={1,2,3,0,4,1,2,3,0,5,4,1,2,3,0,4,1,2,3};
 const int number[]={5,2,6,3,8,10,9,12,11,0,4,8,10,9,4,5,6,3,11};
 const char*names[]={"hills","forest","pasture","fields","mountains","desert"};
 const int rows[]={3,4,5,4,3};cJSON*root=cJSON_CreateObject();
 cJSON_AddStringToObject(root,"schema","board_config_v1");cJSON_AddStringToObject(root,"board_id","00000000-0000-0000-0000-000000000001");
 cJSON_AddNumberToObject(root,"revision",1);cJSON_AddStringToObject(root,"layout","standard19");cJSON_AddStringToObject(root,"orientation","user_anchor_v1");
 cJSON*tiles=cJSON_AddArrayToObject(root,"tiles");
 for(int r=0,i=0;r<5;++r)for(int c=0;c<rows[r];++c,++i){char id[8];snprintf(id,8,"r%dc%d",r,c);
  cJSON*t=cJSON_CreateObject();cJSON_AddStringToObject(t,"id",id);cJSON_AddStringToObject(t,"terrain",names[terrain[i]]);
  if(number[i])cJSON_AddNumberToObject(t,"number",number[i]);else cJSON_AddNullToObject(t,"number");cJSON_AddItemToArray(tiles,t);
  if(i==robber)cJSON_AddStringToObject(root,"robber_tile_id",id);
 }
 char*s=cJSON_PrintUnformatted(root);cJSON_Delete(root);return s;
}
int main(int argc,char**argv){
 char*a=fixture(0),*b=fixture(18);board_config_t config;
 assert(board_config_parse(a,strlen(a),&config));assert(config.robber==0&&config.cells[0]==0x15);
 if(argc>1){FILE*f=fopen(argv[1],"wb");assert(f);assert(fwrite(a,1,strlen(a),f)==strlen(a));assert(!fclose(f));}
 assert(!board_config_parse(a,strlen(a)-1,&config));
 assert(!board_config_parse(a,8193,&config));
 cJSON*obj=cJSON_Parse(a);cJSON*tiles=cJSON_GetObjectItem(obj,"tiles");
 cJSON*tile=cJSON_GetArrayItem(tiles,0);cJSON_ReplaceItemInObject(tile,"terrain",cJSON_CreateString("hills"));char*bad=cJSON_PrintUnformatted(obj);
 assert(!board_config_parse(bad,strlen(bad),&config));cJSON_free(bad);cJSON_Delete(obj);
 obj=cJSON_Parse(a);cJSON_AddStringToObject(obj,"schema","board_config_v1");bad=cJSON_PrintUnformatted(obj);
 assert(!board_config_parse(bad,strlen(bad),&config));cJSON_free(bad);cJSON_Delete(obj);
 obj=cJSON_Parse(a);tiles=cJSON_GetObjectItem(obj,"tiles");tile=cJSON_GetArrayItem(tiles,9);cJSON_ReplaceItemInObject(tile,"number",cJSON_CreateNumber(0));bad=cJSON_PrintUnformatted(obj);
 assert(!board_config_parse(bad,strlen(bad),&config));cJSON_free(bad);cJSON_Delete(obj);
 assert(board_storage_get(0,&config)==ESP_ERR_NOT_FOUND);
 assert(board_storage_save(0,a,strlen(a),&config)==ESP_OK&&config.generation==1);
 assert(board_storage_save(0,b,strlen(b),&config)==ESP_OK&&config.generation==2&&config.robber==18);
 fail_write=1;assert(board_storage_save(0,a,strlen(a),&config)!=ESP_OK);
 assert(board_storage_get(0,&config)==ESP_OK&&config.generation==2&&config.robber==18);
 fail_write=2;assert(board_storage_save(0,a,strlen(a),&config)!=ESP_OK);
 assert(board_storage_get(0,&config)==ESP_OK&&config.generation==2);
 ready=false;assert(board_storage_save(0,a,strlen(a),&config)!=ESP_OK);ready=true;
 assert(board_storage_save(0,a,strlen(a),&config)==ESP_OK&&config.generation==3);
 // Corrupt the newest JSON; loading must recover the previous validated bank.
 for(int i=0;i<count;++i)if(!strcmp(files[i].name,"B1A.JSON"))files[i].data[10]^=1;
 assert(board_storage_get(0,&config)==ESP_OK&&config.generation==2&&config.robber==18);
 assert(board_storage_save(3,a,strlen(a),&config)==ESP_ERR_INVALID_ARG);
 assert(board_hash("hello",5)==0x4f9f2cabu);
 cJSON_free(a);cJSON_free(b);puts("JSON validation and SD recovery checks passed");
}
