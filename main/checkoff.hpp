#pragma once
// RAM-only probes of the unchanged production rules. No UART, NVS or SD writes.
#include "checkpoint.hpp"
#include "player_registry.hpp"
#include "../wroom_firmware/main/nfc_card_filter.h"
#include <memory>
#include <chrono>
#include <sstream>
namespace checkoff {
using namespace catan_game;
enum class Status { NotRun, Pass, Fail, NeedsHardware };
inline const char* label(Status s){switch(s){case Status::Pass:return "PASS";case Status::Fail:return "FAIL";case Status::NeedsHardware:return "NEEDS HARDWARE";default:return "NOT RUN";}}
struct Check {std::string name,observed;Status status;};
struct Result {
 std::vector<Check> checks;uint32_t elapsedMs=0;bool ran=false;
 void add(Check c){
  // Physical retries must not exhaust the embedded heap or hide failures.
  if(checks.size()<128)checks.push_back(std::move(c));
  else checks.back()={"Observation limit reached","Repeat this scenario to collect a fresh bounded report.",Status::Fail};
 }
 void expect(bool ok,const std::string& n,const std::string& detail=""){add({n,detail,ok?Status::Pass:Status::Fail});}
 void needs(const std::string& n,const std::string& detail){add({n,detail,Status::NeedsHardware});}
 Status status()const {if(!ran)return Status::NotRun;bool pending=false;for(auto& c:checks){if(c.status==Status::Fail)return Status::Fail;pending|=c.status==Status::NeedsHardware;}return pending?Status::NeedsHardware:Status::Pass;}
};
struct Scenario {const char *title,*ids,*start,*actions,*expected,*mode;int minutes;};
inline constexpr Scenario scenarios[]={
 {"Conservation / trades","1.1 1.2 1.5","3 enabled players; 19 of each resource total.","Produce, buy, trade, discard, steal; reject invalid offers.","Exact deltas; all balances >=0; each total stays 19.","SOFTWARE",3},
 {"Bank / harbor rates","1.3","Isolated bank and an owned coast vertex.","Exchange at 4:1, 3:1, 2:1; try wrong-resource and shortage cases.","Only owned eligible rates; rejected exchanges change nothing.","SOFTWARE",2},
 {"Purchase costs","1.4 1.5","Funded fixture, legal road/settlement/city sites.","Buy all four types; attempt unaffordable purchases.","Exact costs leave player and enter bank; failures atomic.","SOFTWARE",2},
 {"Exactly-once audit","1.6","Read-only audit; no real checkpoint is changed.","Review repeated confirmation/scans and acknowledgment replay after restart.","One commit despite repeated input; fresh actions still work. Restart evidence required.","CAPABILITY AUDIT",2},
 {"Development cards","1.7","Older cards removed from fixture deck; separate fresh-card case.","Play Knight, Road Building, Plenty, Monopoly; try a second card.","Correct effects; no fresh/second action card; conservation.","SOFTWARE",3},
 {"Production RNG","2.1","Separate Game seeded from the same seed source as normal play.","Accept 6000 rolls with Game::roll; reject a second roll in each turn.","Faces 1-6; both histograms and 36 pair counts. Sanity check, not proof.","PRODUCTION RNG SAMPLE",2},
 {"Production / shortages","2.2 2.3","Explicit numbered hexes, settlements and cities.","Roll; block hex; desert, mismatch, seven; one/many claimant shortage.","1/2 resources, exclusions and independent resource supply; <=2s.","SOFTWARE",3},
 {"Seven / robber","2.4 2.5","Hands of 7, 8 and 9; adjacent opponent and empty opponent.","Discard, move, reject invalid victims; 3000 seeded theft trials.","Discards 0,4,4; mandatory blocking; eligible unit-weighted theft.","SOFTWARE / SEEDED",3},
 {"Road placement","3.1 3.7","One connected network and known empty/occupied edges.","Build connected; reject occupied, disconnected and blocked edges.","Rejected board/piece ownership unchanged.","SOFTWARE",2},
 {"Settlement / city","3.2 3.3 3.7","Empty board; funded player and owned settlement.","Test setup exception, distance, road connection and city upgrades.","Own settlement only; returned settlement supply; failures atomic.","SOFTWARE",2},
 {"Piece limits","3.4 3.7","Boundary fixtures: 15 roads, 5 settlements, 4 cities.","Attempt one additional piece of each type.","All rejected with board and balances unchanged.","SOFTWARE",2},
 {"Snake setup","3.5 3.6","Fresh 3-player and 4-player games, deterministic order.","Execute every free settlement-road pair and resource grant.","Forward/reverse order; 2 pairs each; second-settlement resources only.","SOFTWARE",3},
 {"NFC software contracts","4.1 4.2","RAM registry and real debounce helper; synthetic 4/7-byte IDs.","Assign 3 then 4, reject duplicates, hold and remove at 299/300ms.","Correct helper decisions; this does NOT verify the physical reader.","SIMULATED NFC",2},
 {"NFC real-card registration","4.1","Four labeled physical cards; temporary empty RAM registry.","Scan cards 1-4 in order, then duplicate #1 and a fifth unregistered card.","3/4 distinct full IDs accepted; duplicate/unregistered rejected; no save.","PHYSICAL NFC",3},
 {"NFC real presentation","4.2","One card, reader READY, all other cards removed.","Scan and hold >=5s; remove and re-present; inspect accepted-event count.","One event while held; new presentation accepted. Exact 300ms needs timed fixture.","PHYSICAL NFC",3},
 {"Approval / cancellation audit","1.5 5.1 5.2","Review existing production confirmation and NFC access paths.","Walk through both-player trade approval, cancel, offline and 60s expiry.","No commit before approvals; edits invalidate prior approval. Manual transfer unsupported.","CAPABILITY AUDIT",3},
 {"Distinct audio assets","6.1","Existing production cue-to-asset mapping, unchanged.","Compare DICE, BUILD, ROBBER, SCAN, TRADE, ERROR mappings.","Required event categories have distinct audio assets.","CAPABILITY AUDIT",1},
 {"Physical audio cues","6.2","WROOM connected, amplifier/speaker powered; optional timing instrument.","Choose each cue, play, repeat the SAME event ID, observe sound/count/timing.","Correct audible cue once; onset <=1s requires physical measurement.","PHYSICAL AUDIO",4}
};
inline constexpr int count=sizeof(scenarios)/sizeof(scenarios[0]);
inline uint64_t micros(){return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();}
inline std::unique_ptr<Game> fixture(uint32_t seed=123){auto p=std::make_unique<Game>(seed);for(int i=0;i<3;i++)p->p[i].enabled=true;p->clearHarbors();p->phase=Phase::Actions;p->order={0,1,2};return p;}
inline void give(Game& g,int who,int r,int n){g.bank[r]-=n;g.p[who].hand[r]+=n;}
inline void card(Game& g,int k){auto i=std::find(g.deck.begin(),g.deck.end(),k);if(i!=g.deck.end()){g.deck.erase(i);g.p[0].cards[k]++;}}
inline std::string state(Game& g){checkpoint::Keys keys{};return checkpoint::encode(g,keys);}
inline std::string histogram(const std::array<int,6>& a){std::string s;for(int i=0;i<6;i++)s+=std::to_string(i+1)+":"+std::to_string(a[i])+" ";return s;}
inline std::string balances(const Hand& h){std::string s;for(int r=0;r<5;r++)s+=std::string(resource[r])+"="+std::to_string(h[r])+(r<4?", ":"");return s;}
inline int legalRoad(const Game& g,bool setup=false){for(int e=0;e<(int)g.edges.size();e++)if(g.roadLegal(e,setup))return e;return -1;}
inline int legalSettlement(const Game& g,bool setup=false){for(int v=0;v<(int)g.vertices.size();v++)if(g.settlementLegal(v,setup))return v;return -1;}
inline void funded(Game& g){for(int r=0;r<5;r++)give(g,0,r,8);}
inline void conserved(Result& out,const Game& g,const char* step){out.expect(g.conserved(),std::string(step)+": nonnegative / totals=19");}
inline void tradeTests(Result& out){
 auto f=fixture();auto& g=*f;g.hexes[0].res=0;g.hexes[0].number=5;g.vertices[g.hexes[0].v[0]].owner=0;g.vertices[g.hexes[0].v[0]].level=1;
 g.phase=Phase::Roll;out.expect(g.resolveRoll(5),"Production accepted");conserved(out,g,"Production");
 give(g,0,0,3);give(g,0,1,2);give(g,1,2,3);
 auto a=g.p[0].hand,b=g.p[1].hand;auto bank=g.bank;
 Hand offer{{2,0,0,0,0}},take{{0,0,1,0,0}};
 out.expect(g.trade(1,offer,take),"Affordable trade accepted");a[0]-=2;a[2]++;b[0]+=2;b[2]--;
 out.expect(g.p[0].hand==a&&g.p[1].hand==b&&g.bank==bank,"Both exact trade deltas atomic","Offer 2 Brick for 1 Wool. After: P1 "+balances(g.p[0].hand)+"; P2 "+balances(g.p[1].hand));conserved(out,g,"Trade");
 auto before=state(g);out.expect(!g.trade(1,Hand{{19,0,0,0,0}},take)&&state(g)==before,"Unaffordable trade rejected unchanged");
 out.expect(!g.trade(3,offer,take)&&state(g)==before,"Disabled partner rejected unchanged");
 out.expect(!g.trade(0,offer,take)&&state(g)==before,"Self trade rejected unchanged");out.expect(!g.trade(1,Hand{},take)&&!g.trade(1,offer,Hand{})&&state(g)==before,"Empty offers rejected unchanged");
 out.expect(g.build(0,legalRoad(g)),"Road purchase accepted");conserved(out,g,"Purchase");
 g.phase=Phase::Discard;g.owed[0]=1;out.expect(g.discard(0,Hand{{1,0,0,0,0}}),"Discard accepted");conserved(out,g,"Discard");
 g.robber=0;g.vertices[g.hexes[0].v[2]].owner=1;g.vertices[g.hexes[0].v[2]].level=1;g.phase=Phase::Victim;
 out.expect(g.steal(1),"Robber steal accepted");conserved(out,g,"Steal");
}
inline void bankTests(Result& out){
 for(int rate:{4,3,2}){auto f=fixture();auto& g=*f;int e=g.coastEdges()[0];g.phase=Phase::Registration;
  if(rate!=4)out.expect(g.setHarbor(e,rate==3?-1:0),"Configure fixture harbor");
  g.phase=Phase::Actions;g.vertices[g.edges[e].a].owner=0;g.vertices[g.edges[e].a].level=1;give(g,0,0,rate);
  auto bank=g.bank;out.expect(g.rate(0)==rate&&g.bankTrade(0,1,1),"Owned "+std::to_string(rate)+":1 exchange");
  out.expect(g.p[0].hand[0]==0&&g.p[0].hand[1]==1&&g.bank[0]==bank[0]+rate&&g.bank[1]==bank[1]-1,"Exact bank/player deltas");conserved(out,g,"Bank trade");
 }
 auto f=fixture();auto& g=*f;give(g,0,0,2);auto before=state(g);
 out.expect(!g.bankTrade(0,1,1)&&state(g)==before,"No harbor cannot buy for 2");
 g.vertices[0].owner=0;g.vertices[0].port=1;out.expect(g.rate(0)==4,"Specialized harbor only for matching offered resource");
 g.vertices[0].owner=1;out.expect(g.rate(1)==4,"Opponent harbor not usable");
 give(g,0,0,2);give(g,1,1,19);before=state(g);out.expect(!g.bankTrade(0,1,1)&&state(g)==before,"Empty bank rejected unchanged");
}
inline void purchaseTests(Result& out){
 const Hand costs[4]={Hand{{1,1,0,0,0}},Hand{{1,1,1,1,0}},Hand{{0,0,0,2,3}},Hand{{0,0,1,1,1}}};
 const char* names[]={"Road","Settlement","City","Development card"};
 for(int kind=0;kind<4;kind++){auto f=fixture();auto& g=*f;for(int r=0;r<5;r++)give(g,0,r,costs[kind][r]);int site=0;
  if(kind==0||kind==2){g.vertices[0].owner=0;g.vertices[0].level=1;if(kind==0)site=legalRoad(g);}
  if(kind==1){g.edges[0].owner=0;site=g.edges[0].a;}
  auto a=g.p[0].hand,b=g.bank;auto cost=costs[kind];
  out.expect(kind==3?g.buyCard():g.build(kind,site),std::string(names[kind])+" accepted with exact funds", "Cost: "+balances(cost));
  for(int r=0;r<5;r++){a[r]-=cost[r];b[r]+=cost[r];}
  out.expect(g.p[0].hand==a&&g.bank==b,"Exact cost returned to bank","After purchase: player "+balances(g.p[0].hand)+"; bank "+balances(g.bank));conserved(out,g,"Purchase");
  for(int missing=0;missing<5;missing++)if(costs[kind][missing]){
   auto shortFunds=fixture();auto& q=*shortFunds;
   if(kind==0||kind==2){q.vertices[0].owner=0;q.vertices[0].level=1;}
   if(kind==1)q.edges[0].owner=0;
   for(int r=0;r<5;r++)give(q,0,r,costs[kind][r]-(r==missing?1:0));
   auto before=state(q);
   out.expect(!(kind==3?q.buyCard():q.build(kind,site))&&state(q)==before,
              "One "+std::string(resource[missing])+" short: purchase unchanged");
  }
 }
}
inline void developmentTests(Result& out){
 for(int k=0;k<4;k++){auto f=fixture();auto& g=*f;card(g,k);card(g,2);g.vertices[0].owner=0;g.vertices[0].level=1;
  give(g,1,4,2);give(g,2,4,3);auto old=g.p[0].hand;
  out.expect(g.playCard(k,4,3),std::string(cardName[k])+" accepted");
  if(k==0)out.expect(g.phase==Phase::Robber&&g.p[0].knights==1,"Knight moves robber without seven-discard");
  if(k==1){out.expect(g.phase==Phase::FreeRoad,"Road Building phase");for(int n=0;n<2;n++)out.expect(g.build(0,legalRoad(g)),"Free road accepted");out.expect(g.p[0].hand==old&&g.roads(0)==2,"Two roads at zero resource cost");}
  if(k==2)out.expect(g.p[0].hand[4]==old[4]+1&&g.p[0].hand[3]==old[3]+1,"Plenty selected resources");
  if(k==3)out.expect(g.p[0].hand[4]==5&&g.p[1].hand[4]==0&&g.p[2].hand[4]==0,"Monopoly collects all opponent ore");
  auto before=state(g);out.expect(!g.playCard(2)&&state(g)==before,"Second action card rejected unchanged");conserved(out,g,"Development card");
 }
 auto f=fixture();auto unowned=state(*f);out.expect(!f->playCard(0)&&state(*f)==unowned,"Unowned Knight rejected unchanged");f->p[0].fresh[0]=1;auto before=state(*f);out.expect(!f->playCard(0)&&state(*f)==before,"Fresh Knight cannot be played");
}
inline void rngTests(Result& out,uint32_t seed){
 auto f=fixture(seed);std::array<int,6>a{},b{};std::array<int,36>pairs{};int invalid=0;bool onePair=true;
 // Start each synthetic turn at Roll without touching the user's game or RNG.
 for(int n=0;n<6000;n++){
  f->phase=Phase::Roll;f->turn=n;
  bool accepted=f->roll();int x=f->d1,y=f->d2;
  auto rng=f->rng;auto bank=f->bank;auto phase=f->phase;
  onePair&=accepted&&!f->roll()&&f->d1==x&&f->d2==y&&f->rng==rng&&f->bank==bank&&f->phase==phase;
  if(x<1||x>6||y<1||y>6){invalid++;continue;}
  a[x-1]++;b[y-1]++;pairs[(x-1)*6+y-1]++;
 }
 out.expect(invalid==0,"6000 production roll pairs in range", "seed="+std::to_string(seed)+"; die A "+histogram(a)+"; die B "+histogram(b));
 out.expect(onePair,"One pair per synthetic turn; repeated roll rejected without RNG/state change");
 bool sane=true;for(int n:a)sane&=n>=800&&n<=1200;for(int n:b)sane&=n>=800&&n<=1200;
 std::string matrix="Rows=die A 1..6; columns=die B 1..6.\n";
 for(int i=0;i<36;i++){sane&=pairs[i]>=100&&pairs[i]<=240;matrix+=std::to_string(pairs[i])+(i%6==5?"\n":" ");}
 out.expect(sane,"Face bounds 800..1200; 36 pair bounds 100..240",matrix+"uniform_int_distribution(1,6) over mt19937. Statistical sanity only; not mathematical proof.");
}
inline std::unique_ptr<Game> production(){auto f=fixture();for(auto& h:f->hexes){h.number=12;}f->hexes[0].number=5;f->hexes[0].res=0;f->vertices[f->hexes[0].v[0]].owner=0;f->vertices[f->hexes[0].v[0]].level=1;f->vertices[f->hexes[0].v[3]].owner=1;f->vertices[f->hexes[0].v[3]].level=2;f->phase=Phase::Roll;return f;}
inline void productionTests(Result& out){
 auto f=production();uint64_t t=micros();bool ok=f->resolveRoll(5);uint64_t us=micros()-t;
 out.expect(ok&&f->p[0].hand[0]==1&&f->p[1].hand[0]==2,"Settlement=1 / city=2");out.expect(us<=2000000,"Roll-to-distribution <=2 seconds",std::to_string(us)+" us, rules engine only (not animation)");conserved(out,*f,"Production");
 for(int mode=0;mode<4;mode++){f=production();if(mode==0)f->robber=0;if(mode==1)f->hexes[0].res=-1;auto before=f->bank;out.expect(f->resolveRoll(mode==2?4:mode==3?7:5)&&f->bank==before,"No production: "+std::string(mode==0?"robber":mode==1?"desert":mode==2?"mismatch":"seven"));}
 f=production();give(*f,2,0,18);f->vertices[f->hexes[0].v[0]].owner=-1;f->vertices[f->hexes[0].v[0]].level=0;
 out.expect(f->resolveRoll(5)&&f->p[1].hand[0]==1&&f->bank[0]==0,"Single claimant receives available stock");conserved(out,*f,"Shortage");
 f=production();give(*f,2,0,18);f->hexes[18].number=5;f->hexes[18].res=1;f->vertices[f->hexes[18].v[0]].owner=2;f->vertices[f->hexes[18].v[0]].level=1;
 out.expect(f->resolveRoll(5)&&f->p[0].hand[0]==0&&f->p[1].hand[0]==0&&f->bank[0]==1,"Multiple claimants receive none of short resource");out.expect(f->p[2].hand[1]==1,"Other sufficiently stocked resource still distributed");conserved(out,*f,"Mixed shortage");
}
inline void robberTests(Result& out){
 auto f=fixture();auto& g=*f;give(g,0,0,7);give(g,1,1,9);give(g,2,2,8);g.phase=Phase::Roll;out.expect(g.resolveRoll(7)&&g.owed[0]==0&&g.owed[1]==4&&g.owed[2]==4,"7 / 8 / 9 holdings require 0 / 4 / 4 discards");
 auto before=state(g);out.expect(!g.endTurn()&&!g.build(0,0)&&state(g)==before,"Ordinary play blocked before discard");out.expect(g.discard(1,Hand{{0,4,0,0,0}})&&g.phase==Phase::Discard,"First discard cannot release remaining obligation");out.expect(g.discard(2,Hand{{0,0,4,0,0}})&&g.phase==Phase::Robber,"All exact discards complete");
 before=state(g);out.expect(!g.moveRobber(g.robber)&&state(g)==before,"Same robber hex rejected");
 g.vertices[g.hexes[0].v[0]].owner=1;g.vertices[g.hexes[0].v[0]].level=1;out.expect(g.moveRobber(0)&&g.phase==Phase::Victim,"Adjacent funded opponent eligible");
 before=state(g);out.expect(!g.steal(2)&&!g.steal(0)&&state(g)==before,"Nonadjacent/empty/self victim rejected");out.expect(g.steal(1),"Eligible steal accepted");conserved(out,g,"Robber");
 f=fixture(2026);auto& trials=*f;trials.robber=0;trials.vertices[trials.hexes[0].v[0]].owner=1;trials.vertices[trials.hexes[0].v[0]].level=1;std::array<int,5> bins{};bool all=true;
 for(int n=0;n<3000;n++){for(auto& p:trials.p){p.hand.fill(0);p.pending.fill(0);p.history.clear();}trials.bank.fill(19);give(trials,1,0,1);give(trials,1,1,2);give(trials,1,2,3);trials.phase=Phase::Victim;all&=trials.steal(1)&&trials.conserved();for(int r=0;r<5;r++)bins[r]+=trials.p[0].hand[r];}
 out.expect(all,"3000 seeded thefts conserve resources");out.expect(bins[0]>=350&&bins[0]<=650&&bins[1]>=800&&bins[1]<=1200&&bins[2]>=1250&&bins[2]<=1750&&bins[3]==0&&bins[4]==0,"Unit-weighted theft sanity (1:2:3)","counts="+std::to_string(bins[0])+","+std::to_string(bins[1])+","+std::to_string(bins[2])+"; seeded sanity, not proof");
 auto empty=fixture();empty->phase=Phase::Robber;empty->vertices[empty->hexes[0].v[0]].owner=1;out.expect(empty->moveRobber(0)&&empty->phase==Phase::Actions,"Empty adjacent opponent yields no theft");
}
inline void roadTests(Result& out){auto f=fixture();auto& g=*f;funded(g);g.vertices[0].owner=0;g.vertices[0].level=1;int e=legalRoad(g);out.expect(g.build(0,e),"Connected empty road accepted");auto before=state(g);out.expect(!g.build(0,e)&&state(g)==before,"Occupied road rejected unchanged");
 int disconnected=-1;for(int n=0;n<72;n++)if(g.edges[n].owner<0&&!g.roadLegal(n)){disconnected=n;break;}before=state(g);out.expect(disconnected>=0&&!g.build(0,disconnected)&&state(g)==before,"Disconnected road rejected unchanged");
 f=fixture();funded(*f);int v=0;while(f->vertices[v].edges.size()<3)v++;int first=f->vertices[v].edges[0],second=f->vertices[v].edges[1];f->edges[first].owner=0;f->vertices[v].owner=1;f->vertices[v].level=1;before=state(*f);out.expect(!f->build(0,second)&&state(*f)==before,"Opponent building blocks extension");}
inline void settlementTests(Result& out){auto f=fixture();auto& g=*f;funded(g);auto before=state(g);out.expect(!g.build(1,0)&&state(g)==before,"Ordinary settlement needs own road");out.expect(g.settlementLegal(0,true),"Setup exception permits unconnected empty site");g.edges[g.vertices[0].edges[0]].owner=0;out.expect(g.build(1,0),"Connected settlement accepted");before=state(g);out.expect(!g.build(1,0)&&state(g)==before,"Occupied intersection rejected");int e=g.vertices[0].edges[0],v=g.edges[e].a==0?g.edges[e].b:g.edges[e].a;out.expect(!g.build(1,v)&&state(g)==before,"Adjacent settlement rejected unchanged");
 out.expect(g.build(2,0)&&g.pieces(0,1)==0&&g.pieces(0,2)==1,"City replaces own settlement / supply returned");before=state(g);out.expect(!g.build(2,0)&&!g.build(2,53)&&state(g)==before,"Existing city and empty city site rejected");g.vertices[53].owner=1;g.vertices[53].level=1;before=state(g);out.expect(!g.build(2,53)&&state(g)==before,"Opponent settlement upgrade rejected");}
inline void limitTests(Result& out){
 for(int k=0;k<3;k++){
  auto f=fixture();auto& g=*f;funded(g);int id=-1;
  if(k==0){
   for(int e=0;e<14;e++)g.edges[e].owner=0;
   id=legalRoad(g);if(id<0){out.expect(false,"No legal boundary road fixture");continue;}
  }else if(k==1){
   for(int n=0;n<4;n++){int v=legalSettlement(g,true);g.vertices[v].owner=0;g.vertices[v].level=1;}
   id=legalSettlement(g,true);g.edges[g.vertices[id].edges[0]].owner=0;
  }else{
   for(int v=0;v<3;v++){g.vertices[v].owner=0;g.vertices[v].level=2;}
   id=52;g.vertices[id].owner=0;g.vertices[id].level=1;
   g.vertices[53].owner=0;g.vertices[53].level=1;
  }
  out.expect(g.build(k,id),"Last allowed "+std::string(k==0?"road #15":k==1?"settlement #5":"city #4")+" accepted");
  if(k==0){id=-1;for(int e=0;e<(int)g.edges.size();e++)if(g.edges[e].owner<0){id=e;g.vertices[g.edges[e].a].owner=0;g.vertices[g.edges[e].a].level=1;break;}}
  if(k==1){
   // Find an empty, distant site independently of the engine's piece-limit gate.
   id=-1;for(int v=0;v<(int)g.vertices.size();v++){
    bool empty=g.vertices[v].owner<0;
    for(int e:g.vertices[v].edges){int other=g.edges[e].a==v?g.edges[e].b:g.edges[e].a;empty&=g.vertices[other].owner<0;}
    if(empty){id=v;g.edges[g.vertices[v].edges[0]].owner=0;break;}
   }
  }
  if(k==2)id=53;
  auto before=state(g);
  out.expect(id>=0&&!g.build(k,id)&&state(g)==before,"One beyond piece limit rejected with funded eligible site unchanged");
 }
}
inline void setupTests(Result& out){for(int n:{3,4}){auto f=std::make_unique<Game>(123);auto& g=*f;for(int i=0;i<n;i++)g.p[i].enabled=true;out.expect(g.start(),std::to_string(n)+" players start");g.orderRoll={{12,5,6,7}};out.expect(g.finishOrder(),"Deterministic order selected");bool sequence=true,grants=true,free=true;
 for(int step=0;step<2*n;step++){int who=step<n?step:2*n-1-step;sequence&=g.active==who;int v=legalSettlement(g,true);if(v<0){sequence=false;break;}auto hand=g.p[who].hand,bank=g.bank;Hand grant{};
  if(step>=n)for(int h:g.vertices[v].hexes){int r=g.hexes[h].res;if(r>=0&&bank[r]>grant[r])grant[r]++;}
  bool ok=g.build(1,v);for(int r=0;r<5;r++){hand[r]+=grant[r];bank[r]-=grant[r];}grants&=ok&&g.p[who].hand==hand&&g.bank==bank;
  int e=legalRoad(g,true);auto before=g.p[who].hand;free&=e>=0&&g.build(0,e)&&g.p[who].hand==before&&g.bank==bank&&g.conserved();
 }
 out.expect(sequence,"Forward then reverse snake order");out.expect(grants,"Only second-settlement adjacent non-desert grants");out.expect(free,"Free placements conserve resources");bool pieces=true;for(int i=0;i<n;i++)pieces&=g.roads(i)==2&&g.pieces(i,1)==2;out.expect(pieces&&g.phase==Phase::Handoff,"Exactly two settlement/road pairs each");}
 auto f=fixture();f->phase=Phase::Settlement;f->order={0,1,2};f->setupStep=3;give(*f,1,0,19);int v=0;for(int h:f->vertices[v].hexes)f->hexes[h].res=0;auto hand=f->p[0].hand;out.expect(f->build(1,v)&&f->p[0].hand==hand&&f->conserved(),"Unavailable starting stock is never created");
}
inline void nfcSoftware(Result& out){player_registry::Keys k{};bool ok=true;const char* ids[]={"01020304","11121314","21222324252627","31323334"};for(int i=0;i<3;i++)ok&=player_registry::assign(k,i,ids[i]);out.expect(ok&&!k[0].empty()&&!k[1].empty()&&!k[2].empty()&&k[3].empty(),"SIMULATED: three complete unique IDs");out.expect(player_registry::assign(k,3,ids[3])&&player_registry::valid(k),"SIMULATED: four unique IDs");auto old=k;out.expect(!player_registry::assign(k,3,ids[0])&&k==old&&player_registry::owner(k,"99999999")==-1,"Duplicate / unknown ID rejected");out.expect(player_registry::owner(k,"01020304050607")==-1&&player_registry::owner(k,"21222324")==-1,"SIMULATED: matching prefixes never identify a registered card");
 nfc_card_filter_t filter{};uint8_t uid[]={1,2,3,4};out.expect(nfc_card_filter_update(&filter,uid,4,0)&&!nfc_card_filter_update(&filter,uid,4,1000),"SIMULATED: held card emits once");nfc_card_filter_update(&filter,nullptr,0,1100);out.expect(!nfc_card_filter_update(&filter,uid,4,1399),"SIMULATED: 299ms removal suppressed");nfc_card_filter_update(&filter,nullptr,0,1500);out.expect(nfc_card_filter_update(&filter,uid,4,1800)&&!nfc_card_filter_update(&filter,uid,4,1801),"SIMULATED: 300ms removal emits once");
}
inline Result run(int index,uint32_t productionSeed){Result out;out.ran=true;auto t=micros();switch(index){
 case 0:tradeTests(out);break;case 1:bankTests(out);break;case 2:purchaseTests(out);break;
 case 3:out.needs("Exactly-once behavior including restart","Final PDP 1.6 specifies behavior, not action IDs. Host UI checks cover duplicate taps/scans/acks and restored checkpoints; physical restart/replay still needs verification. No normal-game state is committed here.");break;
 case 4:developmentTests(out);break;case 5:rngTests(out,productionSeed);break;case 6:productionTests(out);break;case 7:robberTests(out);break;case 8:roadTests(out);break;case 9:settlementTests(out);break;case 10:limitTests(out);break;case 11:setupTests(out);break;case 12:nfcSoftware(out);break;
 case 13:case 14:out.needs("Physical reader evidence","Use the live NFC controls below. Simulator IDs do not certify hardware.");break;
 case 15:out.needs("Production approval flow (5.2)","Use the documented actual-game procedure; host checks cover unchanged/edit/cancel/offline/60s cases. This read-only audit cannot certify physical approvals.");out.expect(false,"Manual transfer support (5.1)","No manual-transfer UI exists. Existing trading and purchase behavior is preserved; no action-ID implementation is mandated by the final PDP.");break;
 case 16:out.expect(false,"Distinct event assets (6.1)","Production SCAN and TRADE both use ka_ching.raw; BUILD is shared by road/settlement/city. Existing mapping intentionally preserved.");break;
 case 17:out.needs("Audible cue and <=1s onset","Live dispatch telemetry is not acoustic evidence. Measure speaker onset externally and record the result below.");break;
 default:out.expect(false,"Unknown scenario");break;
 }out.elapsedMs=(micros()-t)/1000;return out;}
}
