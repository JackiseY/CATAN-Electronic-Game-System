#pragma once
// TEST-only presentation data. No I/O and no alternate game rules.
#include "catan_game.hpp"
#include <memory>

namespace demo_receipt {
using namespace catan_game;
inline std::string who(int p){return p<0?"Bank":"Player "+std::to_string(p+1);}
inline std::string amounts(const Hand& h){
 std::string s;for(int r=0;r<5;r++)if(h[r]){if(!s.empty())s+=", ";s+=std::to_string(h[r])+" "+catan_game::resource[r];}return s.empty()?"nothing":s;
}
inline std::string shortage(const Hand& held,const Hand& needed,const std::string& owner){
 std::string s;for(int r=0;r<5;r++)if(needed[r]>held[r])s+=owner+" needs "+std::to_string(needed[r])+" "+catan_game::resource[r]+", holds "+std::to_string(held[r])+", short "+std::to_string(needed[r]-held[r])+".\n";return s;
}
struct Mutation {int player,resource,delta;std::string reason;};
struct Transfer {int from,to,resource,amount;std::string reason;};
struct Recorder {
 std::vector<Transfer> transfers;
 std::vector<std::string> steps;
 std::unique_ptr<Game> previous;
 Mutation pending{};bool hasPending=false,overflow=false;
 int commits=0;
 explicit Recorder(const Game& g):previous(new Game(g)){previous->observeResource=nullptr;}
 void step(const std::string& s){if(steps.size()<256)steps.push_back(s);else overflow=true;}
 void add(int from,int to,int r,int n,const std::string& why){if(transfers.size()<512)transfers.push_back({from,to,r,n,why});else overflow=true;}
 void resource(int p,int r,int delta,const char* reason){
  std::string why=reason;
  bool paired=why=="Player trade"||why=="Robbed"||why=="Robber steal"||why=="Monopoly";
  if(!paired){add(delta<0?p:-1,delta<0?-1:p,r,std::abs(delta),why);return;}
  if(!hasPending){pending={p,r,delta,why};hasPending=true;return;}
  bool sameReason=pending.reason==why||(pending.reason=="Robbed"&&why=="Robber steal");
  if(pending.resource!=r||pending.delta!=-delta||pending.player==p||!sameReason){overflow=true;return;}
  add(delta<0?p:pending.player,delta<0?pending.player:p,r,std::abs(delta),why=="Robber steal"?"Robber theft":why);hasPending=false;
 }
 void observe(const Game& g){
  const auto& b=*previous;bool changed=false;
  if(b.phase==Phase::Roll&&g.phase!=Phase::Roll){
   step("Dice: "+std::to_string(g.d1)+" + "+std::to_string(g.d2)+" = "+std::to_string(g.d1+g.d2));changed=true;
   if(g.d1+g.d2==7){for(int p=0;p<4;p++)if(g.p[p].enabled)step(who(p)+": started with "+std::to_string(Game::total(b.p[p].hand))+" cards; required discard "+std::to_string(g.owed[p])+".");}
   else production(b,g);
  }
  for(int p=0;p<4;p++){
   if(b.owed[p]&&!g.owed[p]){step(who(p)+" completed discard of "+std::to_string(b.owed[p])+" cards to Bank.");changed=true;}
   for(int c=0;c<5;c++){
    if(g.p[p].fresh[c]>b.p[p].fresh[c]){step(who(p)+" bought "+cardName[c]+"; new cards "+std::to_string(b.p[p].fresh[c])+" -> "+std::to_string(g.p[p].fresh[c])+". Deck "+std::to_string(b.deck.size())+" -> "+std::to_string(g.deck.size())+".");changed=true;}
    if(g.p[p].cards[c]<b.p[p].cards[c]){step(who(p)+" played "+cardName[c]+"; ready cards "+std::to_string(b.p[p].cards[c])+" -> "+std::to_string(g.p[p].cards[c])+".");changed=true;}
   }
   if(g.p[p].hand!=b.p[p].hand)changed=true;
  }
  if(b.robber!=g.robber){
   step("Robber moved: H"+std::to_string(b.robber+1)+" -> H"+std::to_string(g.robber+1)+".");
   if(g.victims().empty()){step("No theft: no adjacent opponent with resources at the destination.");}
   changed=true;
  }
  for(size_t v=0;v<g.vertices.size();v++)if(g.vertices[v].owner!=b.vertices[v].owner||g.vertices[v].level!=b.vertices[v].level){
   const auto& a=g.vertices[v];step(who(a.owner)+(a.level==2?" upgraded settlement -> city":" placed settlement")+" at intersection V"+std::to_string(v+1)+".");changed=true;
  }
  for(size_t e=0;e<g.edges.size();e++)if(g.edges[e].owner!=b.edges[e].owner){step(who(g.edges[e].owner)+" placed road E"+std::to_string(e+1)+".");changed=true;}
  if(changed)++commits;
  *previous=g;previous->observeResource=nullptr;
 }
 void production(const Game& b,const Game& g){
  std::array<Hand,4> claims{};bool matched=false;
  for(int h=0;h<(int)b.hexes.size();h++){
   const auto& hex=b.hexes[h];if(hex.res<0){step("H"+std::to_string(h+1)+" Desert: no production.");continue;}
   if(hex.number!=g.d1+g.d2)continue;
   matched=true;
   for(int v:hex.v){const auto& site=b.vertices[v];if(site.owner<0)continue;
    std::string s="H"+std::to_string(h+1)+" / V"+std::to_string(v+1)+" "+who(site.owner)+(site.level==2?" city":" settlement");
    if(h==b.robber){step(s+": blocked by robber; 0 "+catan_game::resource[hex.res]+".");continue;}
    claims[site.owner][hex.res]+=site.level;
    step(s+": entitlement "+std::to_string(site.level)+" "+catan_game::resource[hex.res]+".");
   }
  }
  if(!matched)step("No resource hex matched the dice total.");
  for(int r=0;r<5;r++){
   int total=0,players=0;for(int p=0;p<4;p++){total+=claims[p][r];players+=claims[p][r]>0;}
   if(!total)continue;
   for(int p=0;p<4;p++)if(claims[p][r]){
    int actual=g.p[p].hand[r]-b.p[p].hand[r];
    step(who(p)+" production total: claimed "+std::to_string(claims[p][r])+", received "+std::to_string(actual)+" "+catan_game::resource[r]+"."+(total>b.bank[r]?(players>1?" Bank shortage: multiple claimants, no payout of this resource.":" Bank shortage: sole claimant receives available stock."):" All listed building entitlements paid."));
   }
  }
 }
 std::string exchanges()const{
  if(transfers.empty())return "No resources exchanged.\n";
  std::string s;int i=0;for(const auto& t:transfers)s+=std::to_string(++i)+". "+who(t.from)+" -> "+who(t.to)+": "+std::to_string(t.amount)+" "+catan_game::resource[t.resource]+" ("+t.reason+")\n";return s;
 }
 bool reconciles(const Game& start,const Game& end)const{
  if(overflow||hasPending)return false;
  std::array<Hand,5> h{};for(int p=0;p<4;p++)h[p]=start.p[p].hand;h[4]=start.bank;
  for(auto& t:transfers){h[t.from<0?4:t.from][t.resource]-=t.amount;h[t.to<0?4:t.to][t.resource]+=t.amount;}
  for(int p=0;p<4;p++)if(h[p]!=end.p[p].hand)return false;
  return h[4]==end.bank;
 }
};
inline std::string balances(const Game& b,const Game& g,bool bank){
 std::string s="START -> END BALANCES (* changed)\n";
 for(int p=0;p<(bank?5:4);p++){
  if(p<4&&!b.p[p].enabled&&!g.p[p].enabled)continue;
  s+="\n"+who(p==4?-1:p)+"\n";
  const auto& from=p==4?b.bank:b.p[p].hand;const auto& to=p==4?g.bank:g.p[p].hand;
  for(int r=0;r<5;r++)s+=std::string(from[r]==to[r]?"  ":"* ")+catan_game::resource[r]+": "+std::to_string(from[r])+" -> "+std::to_string(to[r])+"\n";
 }
 return s;
}
}
