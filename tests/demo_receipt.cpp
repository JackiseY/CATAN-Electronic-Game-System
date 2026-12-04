#include "../main/demo_receipt.hpp"
#include "../main/demo_scenarios.hpp"
#include <cassert>
#include <iostream>
using namespace catan_game;
int main(){
 // A net-zero Grain balance must not hide a discard followed by a grant.
 auto f=playable_demo::prepare(playable_demo::Kind::Plenty,27);auto& g=*f.game;
 playable_demo::fund(g,0,Hand{{0,0,0,2,6}});g.phase=Phase::Discard;g.owed[0]=4;
 Game before=g;demo_receipt::Recorder receipt(g);
 g.observeResource=[&](int p,int r,int n,const char* why){receipt.resource(p,r,n,why);};
 assert(g.discard(0,Hand{{0,0,0,2,2}}));receipt.observe(g);
 assert(g.moveRobber(1));if(g.phase==Phase::Victim)assert(g.steal(g.victims()[0]));
 assert(g.phase==Phase::Actions);assert(g.playCard(2,3,3));receipt.observe(g);
 assert(g.p[0].hand[3]==before.p[0].hand[3]);
 assert(receipt.transfers[0].from==0&&receipt.transfers[0].to==-1&&receipt.transfers[0].resource==3&&receipt.transfers[0].amount==2);
 int returned=0;for(auto& t:receipt.transfers)if(t.from==-1&&t.to==0&&t.resource==3)returned+=t.amount;
 assert(returned==2&&receipt.reconciles(before,g));
 // The optional observer must not alter rules, balances, RNG or legality.
 for(auto kind:{playable_demo::Kind::City,playable_demo::Kind::Trade,playable_demo::Kind::Monopoly,playable_demo::Kind::ShortMany}){
  auto plain=playable_demo::prepare(kind,31);Game traced=*plain.game;demo_receipt::Recorder log(traced);
  traced.observeResource=[&](int p,int r,int n,const char* why){log.resource(p,r,n,why);};
  auto action=[&](Game& a){switch(kind){
   case playable_demo::Kind::City:{int v=0;while(a.vertices[v].owner!=0)v++;return a.build(2,v);}
   case playable_demo::Kind::Trade:return a.trade(1,Hand{{2,0,0,0,0}},Hand{{0,0,0,0,1}});
   case playable_demo::Kind::Monopoly:return a.playCard(3,4,4);
   default:a.d1=2;a.d2=3;return a.resolveRoll(5);
  }};
  Game start=traced;assert(action(*plain.game)==action(traced));log.observe(traced);
  assert(log.reconciles(start,traced)&&plain.game->rng==traced.rng&&plain.game->bank==traced.bank);
  for(int p=0;p<4;p++)assert(plain.game->p[p].hand==traced.p[p].hand);
  if(kind==playable_demo::Kind::Monopoly){assert(log.transfers.size()==2);assert(log.transfers[0].from==1&&log.transfers[0].amount==3);assert(log.transfers[1].from==2&&log.transfers[1].amount==2);}
 }
 std::cout<<"Receipt ledger: intermediate transfers, net-zero balances, ordering and observer/rules equivalence passed\n";
}
