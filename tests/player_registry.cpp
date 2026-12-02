#include "../main/player_registry.hpp"
#include <cassert>
#include <iostream>
int main(){
 using namespace player_registry;using namespace catan_game;
 Keys fixed={"01020304","11121314","21222324","31323334353637"};
 assert(valid(fixed));Keys draft=fixed;
 assert(!assign(draft,0,fixed[2]));assert(draft==fixed);
 assert(!assign(draft,4,"41424344"));assert(!assign(draft,0,"lowercase"));
 Record record;assert(encode(fixed,record));Keys rebooted;assert(decode(record,rebooted)&&rebooted==fixed);
 auto broken=record;broken.version=99;assert(!decode(broken,rebooted));
 broken=record;std::memset(broken.uid[0],'A',15);assert(!decode(broken,rebooted));
 broken=record;std::memcpy(broken.uid[1],broken.uid[0],15);assert(!decode(broken,rebooted));
 assert(owner(fixed,"FFFFFFFF")==-1);for(int i=0;i<4;++i)assert(owner(fixed,fixed[i])==i);
 // Joining out of order never reassigns a physical card to another seat.
 Game game(5);Keys active{};
 for(int i:{2,0,1}){game.p[i].enabled=true;active[i]=fixed[i];}
 assert(gameMatches(fixed,game,active));auto swapped=active;std::swap(swapped[0],swapped[2]);
 assert(!gameMatches(fixed,game,swapped));
 assert(game.start());game.orderRoll={{4,5,12,0}};assert(game.finishOrder());
 assert(game.active==2);
 // Full snake setup, then Player 3's card owns the first handoff.
 for(int who:{2,0,1,1,0,2}){
  assert(game.phase==Phase::Settlement&&game.active==who);
  assert(owner(fixed,active[who])==who);
  int v=0;while(!game.settlementLegal(v,true)){++v;assert(v<(int)game.vertices.size());}
  assert(game.build(1,v));int edge=0;while(!game.roadLegal(edge,true)){++edge;assert(edge<(int)game.edges.size());}
  assert(game.build(0,edge));assert(game.conserved());
 }
 assert(game.phase==Phase::Handoff&&game.active==2);
 assert(owner(fixed,fixed[0])!=game.active&&owner(fixed,fixed[2])==game.active);
 assert(game.acknowledge());assert(game.resolveRoll(6));assert(game.endTurn());
 assert(game.phase==Phase::Handoff&&game.active==0);
 auto checkpoint=checkpoint::encode(game,active);Game restored(9);Keys restoredKeys;
 assert(checkpoint::decode(checkpoint,restored,restoredKeys));assert(gameMatches(rebooted,restored,restoredKeys));
 assert(restored.phase==Phase::Handoff&&restored.active==0);
 // Rebinding is explicit; old checkpoints cannot silently grant another identity.
 assert(assign(draft,0,"41424344"));assert(!gameMatches(draft,restored,restoredKeys));
 std::cout<<"Fixed identities, duplicate rejection, snake setup, handoff and resume checks passed\n";
}
