#include "../main/checkpoint.hpp"
#include <cassert>
#include <iostream>
#include <initializer_list>
using namespace catan_game;

checkpoint::Keys ids={"01020304","11121314","21222324",""};
void roundtrip(Game& g){
 assert(validState(g));auto data=checkpoint::encode(g,ids);assert(data.size()<4096);
 Game restored(42);checkpoint::Keys keys;assert(checkpoint::decode(data,restored,keys));
 assert(keys==ids&&checkpoint::encode(restored,keys)==data);
}
Game setup(){
 Game g(123);for(int i=0;i<3;i++)g.p[i].enabled=true;
 g.robber=0;assert(g.start());assert(g.hexes[g.robber].res==-1);g.orderRoll={{12,5,6,0}};assert(g.finishOrder());roundtrip(g);
 for(int who:{0,1,2,2,1,0}){
  assert(g.active==who);int v=0;while(!g.settlementLegal(v,true))++v;
  assert(g.build(1,v));roundtrip(g);int e=0;while(!g.roadLegal(e,true))++e;
  assert(g.build(0,e));roundtrip(g);
 }
 assert(g.phase==Phase::Handoff);assert(g.acknowledge());roundtrip(g);return g;
}
void give(Game& g,int who,int r,int n){assert(g.bank[r]>=n);g.bank[r]-=n;g.p[who].hand[r]+=n;}
void card(Game& g,int who,int k){auto i=std::find(g.deck.begin(),g.deck.end(),k);assert(i!=g.deck.end());g.deck.erase(i);g.p[who].cards[k]++;}
// Small, explicit graph fixtures give independently known longest-trail lengths.
Game graph(int vertices,std::initializer_list<std::pair<int,int>> links){
 Game g;for(int i=0;i<3;i++)g.p[i].enabled=true;
 g.vertices.clear();g.edges.clear();for(int i=0;i<vertices;i++)g.vertices.push_back(Vertex{i,0,-1,0,-2,{},{}});
 for(auto [a,b]:links){int e=g.edges.size();g.edges.push_back({a,b,0});g.vertices[a].edges.push_back(e);g.vertices[b].edges.push_back(e);}return g;
}
int main(){
 {auto g=graph(7,{{0,1},{1,2},{0,3},{3,4},{0,5},{5,6}});assert(g.longestRoad(0)==4);g.updateAwards();assert(g.longest==-1);}
 {auto g=graph(8,{{0,1},{1,2},{2,3},{3,4},{4,5},{5,0},{0,6},{6,7}});assert(g.longestRoad(0)==8);
  g.vertices[0].owner=1;assert(g.longestRoad(0)==6);g.vertices[3].owner=2;assert(g.longestRoad(0)==3);
  g.vertices[0].owner=0;g.vertices[3].owner=-1;assert(g.longestRoad(0)==8);}
 {auto g=graph(12,{{0,1},{1,2},{2,3},{3,4},{4,5},{6,7},{7,8},{8,9},{9,10},{10,11}});
  g.updateAwards();assert(g.longest==0);for(int i=5;i<10;i++)g.edges[i].owner=1;
  g.updateAwards();assert(g.longest==0);g.vertices[2].owner=2;g.updateAwards();assert(g.longest==1);}
 {assert(Game::awardHolder({{5,5,4,0}},-1,5)==-1);assert(Game::awardHolder({{6,5,6,0}},1,5)==-1);
  assert(Game::awardHolder({{6,6,3,0}},0,5)==0);assert(Game::awardHolder({{6,7,0,0}},0,5)==1);}
 {Game g;g.clearHarbors();auto coast=g.coastEdges();assert(coast.size()==30);
  assert(g.setHarbor(coast[0],0));auto old=g.harbors;assert(!g.setHarbor(coast[0],9));assert(g.harbors==old);
  assert(!g.setHarbor(coast[1],-1));assert(!g.setHarbor(coast[3],0));
  int inner=0;while(std::find(coast.begin(),coast.end(),inner)!=coast.end())inner++;
  assert(!g.setHarbor(inner,1));assert(g.setHarbor(coast[0],-2));assert(g.harborCount()==0);
  for(int i=0;i<3;i++)g.p[i].enabled=true;
  assert(g.setHarbor(coast[0],-1));assert(!g.start());g.clearHarbors();assert(g.start());assert(!g.setHarbor(coast[0],0));}
 {auto g=setup();assert(g.conserved());assert(g.resolveRoll(6));roundtrip(g);assert(g.endTurn());roundtrip(g);
  assert(g.active==1);assert(g.acknowledge());roundtrip(g);assert(!g.endTurn());}
 {auto g=setup();for(auto& p:g.p){for(int r=0;r<5;r++){g.bank[r]+=p.hand[r];p.hand[r]=0;}p.pending.fill(0);}
  give(g,0,0,9);give(g,1,1,7);give(g,2,2,8);assert(g.resolveRoll(7));roundtrip(g);
  assert(g.owed[0]==4&&g.owed[1]==0&&g.owed[2]==4);assert(!g.discard(0,Hand{{5,0,0,0,0}}));
  assert(g.discard(0,Hand{{4,0,0,0,0}}));roundtrip(g);assert(g.discard(2,Hand{{0,0,4,0,0}}));roundtrip(g);
  assert(g.phase==Phase::Robber);assert(!g.moveRobber(g.robber));
  int target=-1;for(int h=0;h<19;h++)if(h!=g.robber)for(int v:g.hexes[h].v)if(g.vertices[v].owner==2)target=h;
  assert(target>=0&&g.moveRobber(target));roundtrip(g);assert(g.phase==Phase::Victim);
  assert(!g.steal(0));int before=g.total(g.p[0].hand);assert(g.steal(2));assert(g.total(g.p[0].hand)==before+1);roundtrip(g);}
 {auto g=setup();card(g,0,0);int count=g.total(g.p[1].hand);assert(g.playCard(0));assert(g.phase==Phase::Robber&&g.discardPlayer()==-1&&g.total(g.p[1].hand)==count);roundtrip(g);}
 {auto g=setup();g.phase=Phase::Actions;card(g,0,1);assert(g.playCard(1));roundtrip(g);
  for(int n=0;n<2;n++){int e=0;while(!g.roadLegal(e))++e;assert(g.build(0,e));roundtrip(g);}assert(g.phase==Phase::Actions);}
 {auto g=setup();g.phase=Phase::Actions;card(g,0,2);assert(g.playCard(2,3,4));assert(!g.playCard(2));roundtrip(g);}
 {auto g=setup();g.phase=Phase::Actions;card(g,0,3);give(g,1,4,2);give(g,2,4,3);assert(g.playCard(3,4));assert(g.p[1].hand[4]==0&&g.p[2].hand[4]==0);roundtrip(g);}
 // A newly drawn VP card wins now, not next turn. Terminal actions are rejected.
 {auto g=setup();g.phase=Phase::Actions;for(auto& v:g.vertices)if(v.owner==0)v.level=2;
  for(int i=0;i<5;i++)card(g,0,4);assert(g.points(0)==9&&g.publicPoints(0)==4);
  int v=0;while(v<(int)g.vertices.size()&&!g.settlementLegal(v,true))v++;
  g.vertices[v].owner=0;g.vertices[v].level=1; // Test score event independent of placement setup.
  g.p[0].cards[4]--;g.deck.push_back(4);give(g,0,2,1);give(g,0,3,1);give(g,0,4,1);
  assert(g.buyCard());assert(g.phase==Phase::Finished&&g.winner==0&&g.points(0)==10);roundtrip(g);
  assert(!g.roll()&&!g.endTurn()&&!g.buyCard()&&!g.playCard(0)&&!g.build(0,0)&&!g.bankTrade(0,1,1));}
 // Ten points outside one's turn must wait; acknowledge evaluates before rolling.
 {auto g=setup();for(auto& v:g.vertices)if(v.owner==1)v.level=2;for(int i=0;i<5;i++)card(g,1,4);
  int v=0;while(!g.settlementLegal(v,true))v++;g.vertices[v].owner=1;g.vertices[v].level=1;
  g.phase=Phase::Actions;assert(!g.checkVictory());assert(g.endTurn());assert(g.winner==-1);
  assert(g.acknowledge());assert(g.phase==Phase::Finished&&g.winner==1);roundtrip(g);}
 // Knight / Largest Army can win before the dice or robber action completes.
 {auto g=setup();for(auto& v:g.vertices)if(v.owner==0)v.level=2;for(int i=0;i<4;i++)card(g,0,4);
  for(int i=0;i<3;i++)card(g,0,0);g.p[0].cards[0]-=2;g.p[0].knights=2;
  assert(g.playCard(0));assert(g.army==0&&g.winner==0&&g.phase==Phase::Finished);roundtrip(g);}
 // Deterministic long games exercise real transitions and validate every save,
 // rather than inventing hand/resource state for checkpoint-only tests.
 int transitions=0;
 for(unsigned seed:{7u,41u,1234u}){
  auto game=setup();game.rng.seed(seed);
  for(int step=0;step<1800&&game.phase!=Phase::Finished;step++){
   switch(game.phase){
    case Phase::Handoff:assert(game.acknowledge());break;
    case Phase::Roll:assert(game.roll());break;
    case Phase::Discard:{int who=game.discardPlayer();Hand amount{};int n=game.owed[who];
     for(int r=0;r<5;r++){amount[r]=std::min(n,game.p[who].hand[r]);n-=amount[r];}assert(game.discard(who,amount));break;}
    case Phase::Robber:assert(game.moveRobber((game.robber+1)%19));break;
    case Phase::Victim:assert(game.steal(game.victims().front()));break;
    case Phase::FreeRoad:{int e=0;while(!game.roadLegal(e))e++;assert(game.build(0,e));break;}
    case Phase::Actions:{bool done=false;
     for(int k=0;k<4&&!done;k++)if(game.p[game.active].cards[k])done=game.playCard(k,0,1);
     for(int v=0;v<54&&!done;v++)done=game.build(2,v);
     for(int v=0;v<54&&!done;v++)done=game.build(1,v);
     if(!done)done=game.buyCard();
     for(int e=0;e<72&&!done;e++)done=game.build(0,e);
     if(!done)assert(game.endTurn());break;}
    default:assert(false);
   }
   roundtrip(game);transitions++;
  }
 }
 std::cout<<transitions<<" simulated game transitions conserved resources and round-tripped validated checkpoints\n";
 std::cout<<"Game rules: trails/branches/loops/blocking/ties, harbors, snake setup, robber, development timing, scoring and terminal victory passed\n";
}
