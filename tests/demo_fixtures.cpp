// Prepared states must make the advertised rule observable, not mask it with
// an unrelated shortage or invalid checkpoint. No UI/serial hardware involved.
#include "../main/demo_scenarios.hpp"
#include "../main/checkpoint.hpp"
#include <cassert>
#include <iostream>
using namespace playable_demo;
using namespace catan_game;
int main(){
 checkpoint::Keys keys{};
 for(auto& s:scenarios){auto f=prepare(s.kind,27);assert(validState(*f.game));}
 for(auto k:{Kind::Road,Kind::Settlement,Kind::City,Kind::LastRoad,Kind::LastSettlement,Kind::LastCity}){
  auto f=prepare(k,27);auto& g=*f.game;int target=f.target;
  if(target<0){if(f.kind==0)target=freeRoad(g);else for(int v=0;v<54;v++)if(g.vertices[v].owner==0&&g.vertices[v].level==1){target=v;break;}}
  assert(target>=0);assert(g.build(f.kind,target));assert(validState(g));
  assert(g.p[0].hand==Hand{});
 }
 for(auto& s:scenarios)if(placementDiagnostic(s.kind)){
  auto f=prepare(s.kind,27);auto& g=*f.game;auto before=checkpoint::encode(g,keys);
  assert(!g.build(f.kind,f.target));assert(checkpoint::encode(g,keys)==before);assert(validState(g));
  // For piece limits, removing ONE existing piece makes the SAME target legal.
  if(s.kind==Kind::ExtraRoad){bool legal=false;for(int e=0;e<72;e++)if(g.edges[e].owner==0){Game oneLess=g;oneLess.edges[e].owner=-1;legal|=oneLess.roadLegal(f.target);}assert(legal);}
  if(s.kind==Kind::ExtraSettlement){Game oneLess=g;for(auto& v:oneLess.vertices)if(v.owner==0&&v.level==1){v.owner=-1;v.level=0;break;}assert(oneLess.settlementLegal(f.target,false));}
  if(s.kind==Kind::ExtraCity){Game oneLess=g;for(auto& v:oneLess.vertices)if(v.owner==0&&v.level==2){v.owner=-1;v.level=0;break;}assert(oneLess.build(2,f.target));}
 }
 for(auto k:{Kind::Bank4,Kind::Bank3,Kind::Bank2,Kind::BankPoor,Kind::BankEmpty,Kind::BankWrong,Kind::BankUnowned}){
  auto f=prepare(k,27);auto& g=*f.game;auto before=checkpoint::encode(g,keys);bool expected=k==Kind::Bank4||k==Kind::Bank3||k==Kind::Bank2;
  assert(g.rate(0)==(k==Kind::Bank3?3:k==Kind::Bank2?2:4));assert(g.bankTrade(0,1,1)==expected);
  if(!expected)assert(checkpoint::encode(g,keys)==before);assert(validState(g));
 }
 for(auto k:{Kind::Produce,Kind::ShortOne,Kind::ShortMany}){
  auto f=prepare(k,27);auto& g=*f.game;auto before=g;g.d1=f.forcedA;g.d2=f.forcedB;assert(g.resolveRoll(g.d1+g.d2));
  if(k==Kind::Produce){assert(g.p[0].hand[1]==1&&g.p[1].hand[1]==2);assert(g.p[2].hand==before.p[2].hand);}
  if(k==Kind::ShortOne)assert(g.p[0].hand[1]==1&&g.bank[1]==0);
  if(k==Kind::ShortMany){assert(g.p[0].hand[1]==0&&g.p[1].hand[1]==0&&g.bank[1]==1);assert(g.p[2].hand[4]>before.p[2].hand[4]);}
  assert(validState(g));
 }
 for(auto k:{Kind::SetupFirst,Kind::SetupSecond}){
  auto f=prepare(k,27);auto& g=*f.game;auto before=g;int who=g.active,v=emptySite(g,k==Kind::SetupSecond?9:-1);assert(v>=0);assert(g.build(1,v));
  if(k==Kind::SetupFirst)assert(g.p[who].hand==Hand{});
  else {Hand granted{};for(int h:g.vertices[v].hexes)if(g.hexes[h].res>=0)granted[g.hexes[h].res]++;for(int r=0;r<5;r++)assert(g.p[who].hand[r]-before.p[who].hand[r]==granted[r]);}
  assert(validState(g));
 }
 for(auto k:{Kind::Knight,Kind::Monopoly,Kind::Plenty,Kind::FreeRoads,Kind::SecondCard}){
  auto f=prepare(k,27);auto& g=*f.game;auto before=checkpoint::encode(g,keys);
  assert(g.playCard(f.card,4,3)==(k!=Kind::SecondCard));if(k==Kind::SecondCard)assert(before==checkpoint::encode(g,keys));
  if(k==Kind::Knight){assert(g.moveRobber(0));assert(g.steal(1));}
  if(k==Kind::Monopoly)assert(g.p[0].hand[4]==5);
  if(k==Kind::Plenty)assert(g.p[0].hand[4]==1&&g.p[0].hand[3]==1);
  if(k==Kind::FreeRoads){assert(g.build(0,freeRoad(g)));assert(g.phase==Phase::FreeRoad);assert(g.build(0,freeRoad(g)));assert(g.phase==Phase::Actions&&g.p[0].hand==Hand{});}
  assert(validState(g));
 }
 std::cout<<count<<" playable menu entries validated; production fixture outcomes, limits and rejection atomicity passed\n";
}
