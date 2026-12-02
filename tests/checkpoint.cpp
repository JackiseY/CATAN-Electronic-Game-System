#include "../main/checkpoint.hpp"
#include <cassert>
#include <iostream>
using namespace checkpoint;
int main(){
 Game good(123);Keys keys={"01020304","10203040506070","ABCDEFFF",""};
 for(int i=0;i<3;i++)good.p[i].enabled=true;
 assert(good.start());good.orderRoll={{12,4,5,0}};assert(good.finishOrder());
 auto data=encode(good,keys);assert(data.size()<4096);
 Game restored(99);Keys ids;assert(decode(data,restored,ids));assert(ids==keys&&encode(restored,ids)==data);
 auto rejects=[&](const std::string& payload){auto before=encode(restored,ids);assert(!decode(payload,restored,ids));assert(encode(restored,ids)==before);};
 rejects(data.substr(0,data.size()/2));rejects(data+"junk");rejects(data.substr(7));rejects("CATAN99 "+data.substr(7));rejects(std::string(4097,'0'));
 for(int test=0;test<18;test++){
  auto bad=good;auto k=keys;
  switch(test){
   case 0:bad.order.clear();break;case 1:bad.vertices[0].owner=99;break;
   case 2:bad.p[0].hand[0]=-1;break;case 3:bad.bank[0]++;break;
   case 4:bad.order={0,0,2};break;case 5:bad.order={0,1,9};break;
   case 6:bad.deck[0]=99;break;case 7:bad.hexes[0].res=6;break;
   case 8:bad.hexes[0].number=7;break;case 9:bad.army=3;break;
   case 10:bad.phase=static_cast<Phase>(99);break;case 11:bad.resume=Phase::Registration;break;
   case 12:bad.setupVertex=99;break;case 13:bad.freeRoads=9;break;
   case 14:k[1]=k[0];break;case 15:bad.harbors[0]=99;break;
   case 16:bad.winner=0;break;case 17:bad.p[0].cards[4]=6;break;
  }rejects(encode(bad,k));
 }
 std::cout<<"Checkpoint: bounded/versioned/transactional parsing and 23 invalid input cases passed\n";
}
