#pragma once
#include "catan_game.hpp"

namespace catan_game {
// Validate all externally restored indices and bounded inventories before UI
// rendering or rule methods can use them. No hardware state is touched here.
inline bool validState(const Game& g) {
 if(g.vertices.size()!=54||g.edges.size()!=72||g.hexes.size()!=19)return false;
 if(int(g.phase)<0||int(g.phase)>int(Phase::Finished))return false;
 if(g.resume!=Phase::Roll&&g.resume!=Phase::Actions)return false;
 if(g.active<0||g.active>=4||g.robber<0||g.robber>=19||g.turn<1||g.turn>1000000)return false;
 if(g.setupVertex< -1||g.setupVertex>=54||g.freeRoads<0||g.freeRoads>2)return false;
 if(g.d1<0||g.d1>6||g.d2<0||g.d2>6)return false;
 auto ownerValid=[&](int who){return who==-1||(who>=0&&who<4&&g.p[who].enabled);};
 if(!ownerValid(g.longest)||!ownerValid(g.army)||!ownerValid(g.winner))return false;
 const int stock[5]={14,2,2,2,5};int cards[5]={};
 for(int i=0;i<4;i++){
  const auto& p=g.p[i];if(p.knights<0||p.knights>14)return false;cards[0]+=p.knights;
  for(int r=0;r<5;r++){
   if(p.hand[r]<0||p.hand[r]>19||p.pending[r]<-19||p.pending[r]>19)return false;
   if(p.cards[r]<0||p.cards[r]>stock[r]||p.fresh[r]<0||p.fresh[r]>stock[r])return false;
   if(!p.enabled&&(p.hand[r]||p.pending[r]||p.cards[r]||p.fresh[r]||p.knights))return false;
   cards[r]+=p.cards[r]+p.fresh[r];
  }
  if(g.owed[i]<0||g.owed[i]>47||g.orderRoll[i]<0||g.orderRoll[i]>12||g.orderRoll[i]==1)return false;
  if(g.owed[i]&&(!p.enabled||Game::total(p.hand)<=7||g.owed[i]!=Game::total(p.hand)/2))return false;
 }
 if(g.deck.size()>25)return false;
 for(int k:g.deck){if(k<0||k>=5)return false;cards[k]++;}
 for(int k=0;k<5;k++)if(cards[k]>stock[k])return false;
 if(cards[0]!=14||cards[4]!=5||!g.conserved())return false;
 int terrains[6]={},tokens[13]={};
 for(auto h:g.hexes){
  if(h.res< -1||h.res>4||h.number<0||h.number>12||h.number==1||h.number==7)return false;
  if((h.res==-1)!=(h.number==0))return false;
  terrains[h.res+1]++;tokens[h.number]++;
 }
 const int terrainStock[6]={1,3,4,4,4,3};
 const int tokenStock[13]={1,0,1,2,2,2,2,0,2,2,2,2,1};
 for(int i=0;i<6;i++)if(terrains[i]!=terrainStock[i])return false;
 for(int i=0;i<13;i++)if(tokens[i]!=tokenStock[i])return false;
 int settlements=0,roads=0;
 for(auto v:g.vertices){
  if(!ownerValid(v.owner)||v.level<0||v.level>2||(v.owner==-1)!=(v.level==0))return false;
  if(v.port< -2||v.port>4)return false;
  if(v.owner>=0)settlements++;
 }
 for(auto e:g.edges){
  if(!ownerValid(e.owner))return false;
  if(e.owner>=0)roads++;
  if(g.vertices[e.a].owner>=0&&g.vertices[e.b].owner>=0)return false;
 }
 for(int i=0;i<4;i++)if(g.pieces(i,1)>5||g.pieces(i,2)>4||g.roads(i)>15)return false;
 if(!g.harborLayoutValid())return false;
 std::array<int,54> ports;ports.fill(-2);
 for(int e=0;e<72;e++)if(g.harbors[e]!=-2)ports[g.edges[e].a]=ports[g.edges[e].b]=g.harbors[e];
 for(int v=0;v<54;v++)if(ports[v]!=g.vertices[v].port)return false;
 auto playerListValid=[&](const std::vector<int>& list){
  std::array<bool,4> seen{};for(int i:list){if(i<0||i>=4||!g.p[i].enabled||seen[i])return false;seen[i]=true;}return true;
 };
 if(!playerListValid(g.order)||!playerListValid(g.contenders))return false;
 bool pregame=g.phase==Phase::Registration||g.phase==Phase::Order;
 if(pregame){
  if(!g.order.empty()||g.setupStep!=0||settlements||roads||g.longest!=-1||g.army!=-1||g.winner!=-1)return false;
  for(auto& p:g.p)if(Game::total(p.hand)||p.knights)return false;
  if(g.deck.size()!=25)return false;
  if(g.phase==Phase::Registration&&!g.contenders.empty())return false;
  if(g.phase==Phase::Order&&(g.count()<3||g.contenders.empty()))return false;
 }else{
  int n=g.count();if(n<3||g.order.size()!=(size_t)n||!g.p[g.active].enabled)return false;
  if(g.harborCount()!=0&&g.harborCount()!=9)return false;
  bool setup=g.phase==Phase::Settlement||g.phase==Phase::SetupRoad;
  if(setup){
   int step=g.setupStep;if(step<0||step>=2*n)return false;
   if(g.active!=g.order[step<n?step:2*n-1-step])return false;
   if(roads!=step||settlements!=step+(g.phase==Phase::SetupRoad?1:0))return false;
   for(int i=0;i<4;i++)if(g.pieces(i,2))return false;
   if(g.phase==Phase::SetupRoad&&(g.setupVertex<0||g.vertices[g.setupVertex].owner!=g.active))return false;
  }else if(g.setupStep!=2*n)return false;
 }
 bool owes=std::any_of(g.owed.begin(),g.owed.end(),[](int n){return n>0;});
 if((g.phase==Phase::Discard)!=owes)return false;
 if(g.phase==Phase::FreeRoad&&(g.freeRoads==0||!g.anyRoad()))return false;
 if(g.phase==Phase::Victim&&g.victims().empty())return false;
 std::array<int,4> lengths{},knights{};
 for(int i=0;i<4;i++)if(g.p[i].enabled){lengths[i]=g.longestRoad(i);knights[i]=g.p[i].knights;}
 if(Game::awardHolder(lengths,g.longest,5)!=g.longest||Game::awardHolder(knights,g.army,3)!=g.army)return false;
 if(g.phase==Phase::Finished){if(g.winner!=g.active||g.points(g.winner)<10)return false;}
 else if(g.winner!=-1)return false;
 return true;
}
}
