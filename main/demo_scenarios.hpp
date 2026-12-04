#pragma once
// Scenario preparation only. Every demonstrated action still calls Game methods
// from the existing UI; no second game engine or precomputed result lives here.
#include "game_validation.hpp"
#include <memory>
#include <stdexcept>
namespace playable_demo {
using namespace catan_game;
enum class Kind {
 Trade, TradePoor, TradeEmpty, TradeOverlap, TradeInactive,
 Bank4, Bank3, Bank2, BankUnowned, BankWrong, BankPoor, BankEmpty,
 Road, Settlement, City, BuyCard, CancelPurchase, RejectPurchase, Once, Recovery,
 Knight, Monopoly, Plenty, FreeRoads, SecondCard,
 Roll, RollAgain, Produce, ShortOne, ShortMany, Seven, FullSeven, WrongDiscard,
 Robber, RobberSame, RobberEmpty, RobberIneligible, RobberNone,
 RoadOccupied, RoadDisconnected, RoadBlocked, SettlementOccupied, SettlementAdjacent,
 SettlementDisconnected, CityEmpty, CityOpponent, CityExisting,
 LastRoad, ExtraRoad, LastSettlement, ExtraSettlement, LastCity, ExtraCity,
 Setup3, SetupReverse, SetupSecond, SetupFirst,
 Register3, Register4, RegisterDuplicate, UnknownCard, Hold, RePresent, Below300, At300, Latency,
 TradeApproval, MissingApproval, BankApproval, PurchaseApproval, ManualTransfer,
 EditApproval, CancelApproval, ReaderFailure, InjectFailure, ApprovalTimeout,
 HearDice, HearRobber, HearError, HearBuild, HearTrade, HearScan, SoundReplay
};
struct Scenario {Kind kind;int category;const char *title,*ids,*instruction;};
inline constexpr const char* categories[]={"Trading & Purchases","Dice & Robber","Building & Setup","NFC & Approvals","Sound Effects"};
inline constexpr Scenario scenarios[]={
 {Kind::Trade,0,"Player trade: 2 brick for 1 ore","1.1 1.2 5.1","Scan P1; propose 2 Brick for P2's 1 Ore, then both players approve."},
 {Kind::TradePoor,0,"Trade: insufficient holdings","1.2 1.5","Request 2 Ore from P2 (who has 1), then complete both approvals."},
 {Kind::TradeEmpty,0,"Trade: empty offer","1.2 1.5","Open Player Trade and press Review with an empty offer."},
 {Kind::TradeOverlap,0,"Trade: same resource both sides","1.2 1.5","Offer 1 Brick for 1 Brick, then complete both approvals."},
 {Kind::TradeInactive,0,"Inactive players: API boundary diagnostic","1.2","Inspect why this UI/API cannot request a trade excluding the active player."},
 {Kind::Bank4,0,"Bank exchange 4:1","1.1 1.3 5.1","Scan P1; open Bank & Harbors and confirm 4 Brick for 1 Lumber."},
 {Kind::Bank3,0,"Owned generic harbor 3:1","1.3","Scan P1; confirm 3 Brick for 1 Lumber at the owned generic harbor."},
 {Kind::Bank2,0,"Owned brick harbor 2:1","1.3","Scan P1; confirm 2 Brick for 1 Lumber at the owned brick harbor."},
 {Kind::BankUnowned,0,"Opponent's harbor: no discount","1.3 1.5","Inspect the real 4:1 rate, then try exchanging with only 2 Brick."},
 {Kind::BankWrong,0,"Wrong resource at specialized harbor","1.3 1.5","The harbor is for Ore; inspect 4:1 and try paying only 2 Brick."},
 {Kind::BankPoor,0,"Bank trade: player shortage","1.3 1.5","Confirm a 4:1 exchange while P1 holds only 3 Brick."},
 {Kind::BankEmpty,0,"Bank trade: bank shortage","1.3 1.5","Confirm Brick for Lumber when all 19 Lumber are held by P2."},
 {Kind::Road,0,"Buy Road","1.1 1.4 3.1 6.1","Scan P1; Build & Expand > Road; choose a legal edge and confirm."},
 {Kind::Settlement,0,"Buy Settlement","1.1 1.4 3.2 6.1","Scan P1; Build & Expand > Settlement; select a legal vertex and confirm."},
 {Kind::City,0,"Upgrade to City","1.1 1.4 3.3 6.1","Scan P1; Build & Expand > City; select your settlement and confirm."},
 {Kind::BuyCard,0,"Buy Development Card","1.1 1.4 6.1","Scan P1; Build & Expand > Development; confirm and see your actual new card."},
 {Kind::CancelPurchase,0,"Cancel an affordable purchase","1.5 5.2","Open the development-card purchase confirmation, then press Cancel."},
 {Kind::RejectPurchase,0,"Reject an unaffordable purchase","1.4 1.5","Try buying a development card while one Ore short; press Confirm."},
 {Kind::Once,0,"Double-tap one card purchase","1.6","Buy one development card; double-tap Confirm and observe inputs versus charges."},
 {Kind::Recovery,0,"Recovery replay: protocol boundary","1.6","Inspect the real save-ack identity and the limits of a RAM-only demonstration."},
 {Kind::Knight,0,"Play Knight + robber + theft","1.7 2.5","Play the owned Knight, move to H1, then steal from P2."},
 {Kind::Monopoly,0,"Play Monopoly","1.1 1.7","Open Your Cards, choose Monopoly and a resource, then confirm."},
 {Kind::Plenty,0,"Play Year of Plenty","1.1 1.7","Open Your Cards, select two resources for Year of Plenty, then confirm."},
 {Kind::FreeRoads,0,"Play Road Building","1.7 3.1","Play Road Building, then personally place and confirm both free roads."},
 {Kind::SecondCard,0,"Try a second action card","1.7","One card was already played this turn; try playing the owned Knight."},
 {Kind::Roll,1,"Normal random dice roll","2.1 6.1","Scan P1 and press the normal Roll Dice button; watch both dice settle."},
 {Kind::RollAgain,1,"Second roll: UI + validator diagnostic","2.1","Inspect disabled Roll Dice, then use Try second roll to reach the real validator."},
 {Kind::Produce,1,"Settlement + city production (forced 2+3)","2.2","Press Roll Dice: H1 pays 1/2; matching H16 is robber-blocked; Desert pays none."},
 {Kind::ShortOne,1,"Sole claimant shortage (forced 2+3)","2.3","Press Roll Dice; a city claims 2 Lumber but the bank has only 1."},
 {Kind::ShortMany,1,"Multiple claimant shortage (forced 2+3)","2.3","Press Roll Dice; scarce Lumber pays nobody, while Ore pays independently."},
 {Kind::Seven,1,"Seven: discards, move and steal (forced 3+4)","2.4","Roll; P2/P3 each discard 4, then move the robber and complete any theft."},
 {Kind::FullSeven,1,"Full Robber Sequence (forced 3+4)","2.4 2.5 6.1","Roll; complete both discards, move the robber to H1, then steal from P2."},
 {Kind::WrongDiscard,1,"Incorrect discard amount","2.4 1.5","At P2's discard page select fewer than 4, then confirm the rejection."},
 {Kind::Robber,1,"Move robber and steal","2.5","Scan P1; move the robber to H1 and select P2 for the theft."},
 {Kind::RobberSame,1,"Current robber hex: validator diagnostic","2.5","Inspect excluded current H10, then explicitly submit it to the real validator."},
 {Kind::RobberEmpty,1,"Robber beside empty hand","2.5","Move the robber to H1; P2 is adjacent but has no resources to steal."},
 {Kind::RobberIneligible,1,"Ineligible victim: validator diagnostic","2.5","Inspect eligible P2, then explicitly submit nonadjacent P3 to the validator."},
 {Kind::RobberNone,1,"Robber with no eligible victim","2.5","Choose a different hex and confirm; no opponents own buildings on this board."},
 {Kind::Road,2,"Connected road","3.1 1.4","Build a road using the normal legal-edge selector and Confirm."},
 {Kind::RoadOccupied,2,"Occupied edge: validator diagnostic","3.1 3.7","Inspect legal choices, then submit the highlighted occupied edge via the diagnostic."},
 {Kind::RoadDisconnected,2,"Disconnected road: validator diagnostic","3.1 3.7","Inspect legal choices, then submit the disconnected edge via the diagnostic."},
 {Kind::RoadBlocked,2,"Opponent blocks road: validator diagnostic","3.1 3.7","Submit an extension through P2's settlement to the real road validator."},
 {Kind::Settlement,2,"Legal connected settlement","3.2 1.4","Build a settlement on an empty, distant vertex linked to your road."},
 {Kind::SettlementOccupied,2,"Occupied vertex: validator diagnostic","3.2 3.7","Submit the occupied vertex to the real settlement validator."},
 {Kind::SettlementAdjacent,2,"Adjacent building: validator diagnostic","3.2 3.7","Submit the vertex next to an existing building to the real validator."},
 {Kind::SettlementDisconnected,2,"No own road: validator diagnostic","3.2 3.7","Submit an empty distant vertex without your own road outside setup."},
 {Kind::City,2,"Upgrade to City / return settlement","3.3 1.4","Build a City on your settlement; observe the board and returned settlement piece."},
 {Kind::CityEmpty,2,"City on empty site: diagnostic","3.3 3.7","Submit an empty vertex to the production city-upgrade validator."},
 {Kind::CityOpponent,2,"City on opponent site: diagnostic","3.3 3.7","Submit P2's settlement to the production city-upgrade validator."},
 {Kind::CityExisting,2,"City on existing city: diagnostic","3.3 3.7","Submit an existing city to the production upgrade validator."},
 {Kind::LastRoad,2,"Place road number 15","3.4","Choose and confirm the last allowed road using the real placement page."},
 {Kind::ExtraRoad,2,"Attempt road number 16: diagnostic","3.4 3.7","Inspect the empty legal-site list; submit one extra connected road via the diagnostic."},
 {Kind::LastSettlement,2,"Place settlement number 5","3.4","Select and confirm the fifth settlement at an eligible connected location."},
 {Kind::ExtraSettlement,2,"Attempt settlement number 6: diagnostic","3.4 3.7","Submit an empty distant connected site with all five settlements in use."},
 {Kind::LastCity,2,"Place city number 4","3.4","Select an owned settlement and confirm the fourth city upgrade."},
 {Kind::ExtraCity,2,"Attempt city number 5: diagnostic","3.4 3.7","Submit an owned settlement when all four city pieces are already in use."},
 {Kind::Setup3,2,"Full 3-player snake setup","3.2 3.5 3.6","Choose each settlement and its adjacent road: P1, P2, P3, P3, P2, P1."},
 {Kind::SetupReverse,2,"Short setup: P3 then P3 reversal","3.5","P1/P2 first pairs are prepared; place P3's first and second pairs yourself."},
 {Kind::SetupSecond,2,"Second settlement resources / Desert","3.6","Place P3's second settlement; choose a legal site beside H10 Desert for comparison."},
 {Kind::SetupFirst,2,"First settlement: no resource grant","3.2 3.6","Choose a first settlement without a road; observe zero resource grant."},
 {Kind::Register3,3,"Register 3 cards temporarily","4.1","Tap each player slot and scan three distinct physical cards; nothing is saved."},
 {Kind::Register4,3,"Register 4 cards temporarily","4.1","Tap each player slot and scan four distinct physical cards; nothing is saved."},
 {Kind::RegisterDuplicate,3,"Reject duplicate registration","4.1","P1's real card is prepared in RAM; tap Player 2 and scan P1's card."},
 {Kind::UnknownCard,3,"Reject unregistered card","4.1","At Player 1's access page, present a fifth unregistered physical card."},
 {Kind::Hold,3,"Hold card for 5 seconds","4.2","Place one card and hold it still for 5 seconds; watch raw reads versus accepted IDs."},
 {Kind::RePresent,3,"Remove and present the same card","4.2","Scan once, remove for at least 300 ms, then present the same card again."},
 {Kind::Below300,3,"299 ms removal: simulated diagnostic","4.2","Press Inject 299 ms to exercise the real filter with synthetic timestamps."},
 {Kind::At300,3,"300 ms removal: simulated diagnostic","4.2","Press Inject 300 ms to exercise the real filter with synthetic timestamps."},
 {Kind::Latency,3,"Recognition timing observation","4.3","Present P1's real card; compare measured firmware stages with external timing."},
 {Kind::TradeApproval,3,"Both-player approval / wrong-card retry","5.1 1.2","Propose the trade, try a wrong card at a gate, then complete both approvals."},
 {Kind::MissingApproval,3,"Withhold partner approval","5.1","Approve as P1; withhold P2's card/approval for 10 seconds and observe no charge."},
 {Kind::BankApproval,3,"Initiator approval: bank trade","5.1","Identify P1 and explicitly confirm a 4:1 bank exchange."},
 {Kind::PurchaseApproval,3,"Initiator approval: purchase","5.1","Identify P1 and explicitly confirm a development-card purchase."},
 {Kind::ManualTransfer,3,"Manual transfer: unavailable","5.1","Inspect the limitation: the normal product has no manual-transfer action."},
 {Kind::EditApproval,3,"Cancel, edit, inspect old approval","5.2","Open a trade confirmation, Cancel, change quantities, then inspect the cleared approval."},
 {Kind::CancelApproval,3,"Cancel pending approval","5.2 1.5","Open an affordable purchase confirmation and Cancel without paying."},
 {Kind::ReaderFailure,3,"Actual reader failure during approval","5.2","Open purchase confirmation; induce a real reader outage using the lab procedure."},
 {Kind::InjectFailure,3,"Injected reader-OFFLINE diagnostic","5.2","Open purchase confirmation, then press Inject OFFLINE (does not power-cycle hardware)."},
 {Kind::ApprovalTimeout,3,"Real 60-second approval expiry","5.2","Open purchase confirmation and leave it unconfirmed for 60 seconds."},
 {Kind::HearDice,4,"Hear a Sound: Dice Roll","6.1","Press Play Dice Roll to hear the existing production clip."},
 {Kind::HearRobber,4,"Hear a Sound: Robber","6.1","Press Play Robber to hear the existing production clip."},
 {Kind::HearError,4,"Hear a Sound: Error","6.1","Press Play Error to hear the existing production clip."},
 {Kind::HearBuild,4,"Hear a Sound: Build","6.1","Press Play Build to hear the existing shared building clip."},
 {Kind::HearTrade,4,"Hear a Sound: Successful Transaction","6.1","Press Play Transaction to hear the existing production clip."},
 {Kind::HearScan,4,"Hear a Sound: NFC Scan","6.1","Press Play NFC Scan; this uses the same asset as Transaction in the current product."},
 {Kind::SoundReplay,4,"Real sound event + same-notification replay","6.2","Play Dice once, then resend the identical SOUND notification and observe dispatch count."},
};
inline constexpr int count=sizeof scenarios/sizeof *scenarios;
inline int index(Kind k){for(int i=0;i<count;i++)if(scenarios[i].kind==k)return i;return -1;}
inline bool diagnostic(Kind k){switch(k){
 case Kind::TradeInactive:case Kind::Recovery:case Kind::ManualTransfer:case Kind::Below300:case Kind::At300:return true;
 default:return false;}}
inline bool placementDiagnostic(Kind k){switch(k){
 case Kind::RoadOccupied:case Kind::RoadDisconnected:case Kind::RoadBlocked:
 case Kind::SettlementOccupied:case Kind::SettlementAdjacent:case Kind::SettlementDisconnected:
 case Kind::CityEmpty:case Kind::CityOpponent:case Kind::CityExisting:
 case Kind::ExtraRoad:case Kind::ExtraSettlement:case Kind::ExtraCity:return true;
 default:return false;}}
struct Fixture {std::unique_ptr<Game> game;int kind=0,target=-1,card=0,forcedA=0,forcedB=0;};
inline void fund(Game& g,int who,Hand h){for(int r=0;r<5;r++){g.bank[r]-=h[r];g.p[who].hand[r]+=h[r];}}
inline void ownCard(Game& g,int k){auto it=std::find(g.deck.begin(),g.deck.end(),k);if(it!=g.deck.end()){g.deck.erase(it);g.p[0].cards[k]++;}}
inline int emptySite(Game& g,int hex=-1){for(int v=0;v<(int)g.vertices.size();v++)if(g.settlementLegal(v,true)&&(hex<0||std::find(g.vertices[v].hexes.begin(),g.vertices[v].hexes.end(),hex)!=g.vertices[v].hexes.end()))return v;return -1;}
inline int building(Game& g,int who,int level=1,int hex=-1){int v=emptySite(g,hex);if(v<0)return -1;g.vertices[v].owner=who;g.vertices[v].level=level;return v;}
inline int freeRoad(Game& g){for(int e=0;e<72;e++)if(g.roadLegal(e))return e;return -1;}
inline void prepareSetup(Game& g,int steps){g=Game(27);for(int i=0;i<3;i++)g.p[i].enabled=true;g.clearHarbors();g.start();g.orderRoll={{12,5,6,0}};g.finishOrder();for(int n=0;n<steps;n++){int v=emptySite(g);g.build(1,v);int e=0;while(e<72&&!g.roadLegal(e,true))e++;g.build(0,e);}}
inline Fixture prepare(Kind k,uint32_t randomSeed){
 Fixture f;f.game=std::make_unique<Game>(randomSeed);auto& g=*f.game;
 for(int i=0;i<3;i++)g.p[i].enabled=true;
 g.clearHarbors();g.order={0,1,2};g.setupStep=6;g.phase=Phase::Actions;g.d1=2;g.d2=3;
 const Hand road{{1,1,0,0,0}},settlement{{1,1,1,1,0}},city{{0,0,0,2,3}},card{{0,0,1,1,1}};
 switch(k){
 case Kind::Trade:case Kind::TradePoor:case Kind::TradeEmpty:case Kind::TradeApproval:case Kind::MissingApproval:case Kind::EditApproval:
  fund(g,0,Hand{{2,0,0,0,0}});fund(g,1,Hand{{0,0,0,0,1}});break;
 case Kind::TradeOverlap:fund(g,0,Hand{{2,0,0,0,0}});fund(g,1,Hand{{1,0,0,0,0}});break;
 case Kind::Bank4:case Kind::Bank3:case Kind::Bank2:case Kind::BankUnowned:case Kind::BankWrong:case Kind::BankPoor:case Kind::BankEmpty:case Kind::BankApproval:{
  int amount=k==Kind::Bank3?3:k==Kind::Bank2||k==Kind::BankWrong||k==Kind::BankUnowned?2:k==Kind::BankPoor?3:4;
  fund(g,0,Hand{{amount,0,0,0,0}});
  if(k==Kind::BankEmpty)fund(g,1,Hand{{0,19,0,0,0}});
  if(k==Kind::Bank3||k==Kind::Bank2||k==Kind::BankWrong||k==Kind::BankUnowned){Game layout;g.harbors=layout.harbors;g.syncHarbors();int port=k==Kind::Bank3?-1:k==Kind::BankWrong?4:0;for(auto& v:g.vertices)if(v.port==port){v.owner=k==Kind::BankUnowned?1:0;v.level=1;break;}}
  break;}
 case Kind::Road:building(g,0);fund(g,0,road);break;
 case Kind::Settlement:f.kind=1;f.target=emptySite(g);g.edges[g.vertices[f.target].edges[0]].owner=0;fund(g,0,settlement);break;
 case Kind::City:f.kind=2;building(g,0);fund(g,0,city);break;
 case Kind::BuyCard:case Kind::CancelPurchase:case Kind::Once:case Kind::PurchaseApproval:case Kind::CancelApproval:case Kind::ReaderFailure:case Kind::InjectFailure:case Kind::ApprovalTimeout:
  fund(g,0,card);break;
 case Kind::RejectPurchase:fund(g,0,Hand{{0,0,1,1,0}});break;
 case Kind::Knight:case Kind::Monopoly:case Kind::Plenty:case Kind::FreeRoads:case Kind::SecondCard:{
  f.card=k==Kind::Knight||k==Kind::SecondCard?0:k==Kind::FreeRoads?1:k==Kind::Plenty?2:3;ownCard(g,f.card);
  if(k==Kind::SecondCard){ownCard(g,2);g.p[0].cards[2]--;g.devPlayed=true;}
  building(g,0);building(g,1,1,0);fund(g,1,Hand{{0,0,0,0,3}});fund(g,2,Hand{{0,0,0,0,2}});break;}
 case Kind::Roll:g.phase=Phase::Roll;break;
 case Kind::RollAgain:break;
 case Kind::Produce:case Kind::ShortOne:case Kind::ShortMany:{
  g.phase=Phase::Roll;f.forcedA=2;f.forcedB=3;
  if(k==Kind::ShortOne)building(g,0,2,0);
  else{building(g,0,1,0);building(g,1,2,0);}
  building(g,2,1,15);building(g,2,1,9);
  g.robber=k==Kind::Produce?15:9;
  if(k!=Kind::Produce)fund(g,2,Hand{{0,18,0,0,0}});
  break;}
 case Kind::Seven:case Kind::FullSeven:case Kind::WrongDiscard:
  fund(g,0,Hand{{7,0,0,0,0}});fund(g,1,Hand{{0,8,0,0,0}});fund(g,2,Hand{{0,0,9,0,0}});building(g,1,1,0);
  g.phase=Phase::Roll;f.forcedA=3;f.forcedB=4;
  if(k==Kind::WrongDiscard){g.d1=3;g.d2=4;g.resolveRoll(7);f.forcedA=f.forcedB=0;}break;
 case Kind::Robber:case Kind::RobberSame:case Kind::RobberEmpty:case Kind::RobberIneligible:case Kind::RobberNone:
  g.phase=Phase::Robber;
  if(k!=Kind::RobberNone){building(g,1,1,0);if(k!=Kind::RobberEmpty)fund(g,1,Hand{{1,2,0,0,3}});}
  if(k==Kind::RobberIneligible){g.moveRobber(0);}break;
 case Kind::RoadOccupied:case Kind::RoadDisconnected:case Kind::RoadBlocked:{
  fund(g,0,road);
  if(k==Kind::RoadBlocked){int v=0;while(g.vertices[v].edges.size()<3)v++;g.vertices[v].owner=1;g.vertices[v].level=1;g.edges[g.vertices[v].edges[0]].owner=0;f.target=g.vertices[v].edges[1];}
  else{building(g,0);f.target=freeRoad(g);if(k==Kind::RoadOccupied)g.edges[f.target].owner=0;else for(int e=0;e<72;e++)if(!g.roadLegal(e)){f.target=e;break;}}
  break;}
 case Kind::SettlementOccupied:case Kind::SettlementAdjacent:case Kind::SettlementDisconnected:
  f.kind=1;fund(g,0,settlement);f.target=building(g,0);
  if(k==Kind::SettlementAdjacent){auto e=g.edges[g.vertices[f.target].edges[0]];f.target=e.a==f.target?e.b:e.a;g.edges[g.vertices[f.target].edges[0]].owner=0;}
  if(k==Kind::SettlementDisconnected){f.target=emptySite(g);}break;
 case Kind::CityEmpty:case Kind::CityOpponent:case Kind::CityExisting:
  f.kind=2;fund(g,0,city);f.target=k==Kind::CityEmpty?emptySite(g):building(g,k==Kind::CityOpponent?1:0,k==Kind::CityExisting?2:1);break;
 case Kind::LastRoad:case Kind::ExtraRoad:{
  building(g,0);int count=k==Kind::LastRoad?14:15;
  // Expand a connected network in fixture preparation, not in the user's action.
  for(int i=0;i<count;i++){int e=freeRoad(g);if(e<0)break;g.edges[e].owner=0;}
  for(int e=0;e<72;e++)if(g.edges[e].owner<0){auto edge=g.edges[e];bool linked=false;for(int v:{edge.a,edge.b})for(int q:g.vertices[v].edges)linked|=g.edges[q].owner==0;if(linked){f.target=e;break;}}
  fund(g,0,road);break;}
 case Kind::LastSettlement:case Kind::ExtraSettlement:{
  f.kind=1;int count=k==Kind::LastSettlement?4:5;for(int i=0;i<count;i++)building(g,0);
  // The piece-limit check is intentionally bypassed only while finding a fixture site.
  for(int v=0;v<54;v++){bool empty=g.vertices[v].owner<0;for(int e:g.vertices[v].edges){auto x=g.edges[e];empty&=g.vertices[x.a==v?x.b:x.a].owner<0;}if(empty){f.target=v;break;}}
  g.edges[g.vertices[f.target].edges[0]].owner=0;fund(g,0,settlement);break;}
 case Kind::LastCity:case Kind::ExtraCity:
  f.kind=2;for(int i=0;i<(k==Kind::LastCity?3:4);i++)building(g,0,2);f.target=building(g,0);fund(g,0,city);break;
 case Kind::Setup3:case Kind::SetupReverse:case Kind::SetupSecond:case Kind::SetupFirst:
  prepareSetup(g,k==Kind::SetupReverse?2:k==Kind::SetupSecond?3:0);break;
 default:break;
 }
 g.updateAwards();
 return f;
}
}
