#pragma once
// Diagnostic-only replay gate. Production SOUND sessions are independent.
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
typedef struct {uint32_t session,last,seen_at;bool active;} checkoff_audio_t;
static inline bool checkoff_live(checkoff_audio_t *s,uint32_t now){if(s->active&&(uint32_t)(now-s->seen_at)>30000)s->active=false;return s->active;}
static inline int checkoff_cue(const char *name){const char *names[]={"DICE","BUILD","ROBBER","SCAN","TRADE","ERROR"};for(int i=0;i<6;i++)if(!strcmp(name,names[i]))return i;return -1;}
// Return 1 for a new cue, 2 for a duplicate, 0 for session controls, -1 invalid.
static inline int checkoff_audio_command(checkoff_audio_t *s,const char *line,uint32_t now,uint32_t *session,uint32_t *event,int *cue){
 unsigned a=0,b=0;int n=0;char name[16];
 if(sscanf(line,"TEST:OPEN:%8x%n",&a,&n)==1&&line[n]==0&&a){
  if(!checkoff_live(s,now)||s->session!=a){s->session=a;s->last=0;}s->active=true;s->seen_at=now;return 0;
 }
 n=0;if(sscanf(line,"TEST:CLOSE:%8x%n",&a,&n)==1&&line[n]==0){if(s->session==a)s->active=false;return 0;}
 n=0;if(sscanf(line,"TEST:PING:%8x%n",&a,&n)==1&&line[n]==0){if(checkoff_live(s,now)&&s->session==a)s->seen_at=now;return 0;}
 n=0;if(sscanf(line,"TEST:SOUND:%8x:%u:%15s%n",&a,&b,name,&n)!=3||line[n]!=0||!b||!checkoff_live(s,now)||a!=s->session)return -1;
 *cue=checkoff_cue(name);if(*cue<0)return -1;*session=a;*event=b;s->seen_at=now;
 if(b<=s->last)return 2;
 s->last=b;return 1;
}
