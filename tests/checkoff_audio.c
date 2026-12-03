#include "../wroom_firmware/main/checkoff_audio.h"
#include <assert.h>
int main(void){checkoff_audio_t f={0};uint32_t s,e;int c;
#define CMD(x,t) checkoff_audio_command(&f,x,t,&s,&e,&c)
 assert(CMD("TEST:SOUND:12345678:1:DICE",0)==-1);
 assert(CMD("TEST:OPEN:12345678",0)==0);
 assert(CMD("TEST:SOUND:12345678:1:DICE",1)==1&&c==0);
 assert(CMD("TEST:SOUND:12345678:1:DICE",2)==2);
 assert(CMD("TEST:OPEN:12345678",3)==0);
 assert(CMD("TEST:SOUND:12345678:1:DICE",4)==2);
 assert(CMD("TEST:SOUND:12345678:2:ERROR",5)==1&&c==5);
 assert(CMD("TEST:SOUND:12345678:3:BOGUS",6)==-1);
 assert(CMD("TEST:SOUND:12345678:3:TRADE extra",6)==-1);
 assert(CMD("TEST:SOUND:99999999:3:TRADE",6)==-1);
 assert(CMD("TEST:SOUND:12345678:3:TRADE",40000)==-1);
 assert(CMD("TEST:OPEN:12345678",40001)==0);
 assert(CMD("TEST:CLOSE:12345678",40002)==0);
 assert(CMD("TEST:SOUND:12345678:1:DICE",40003)==-1);
}
