// Exercise real LVGL widgets and production UI callbacks; UART and NVS are
// deterministic fakes. This executable never opens a serial port or real NVS.
#include <cassert>
#include <iostream>
#include <fstream>
#include <cstdlib>
#include "../main/catan_ui.cpp"
#include "../main/uart_ui_dispatch.h"
// Exercise the exact production receive allowlist before delivering UART lines.
void receiveFromWroom(const char* line){if(catan_uart_is_ui_message(line))catan_ui_set_status(line);}
std::vector<std::string> sent;
int registryWrites=0;
extern "C" void uart_link_send(const char* line){sent.push_back(line);}
namespace player_registry {
bool load(Keys& out,std::string&){out={"01020304","11121314","21222324","31323334"};return true;}
bool save(const Keys&,std::string&){registryWrites++;return true;}
}
static uint16_t pixels[800*480];
void pump(){for(int i=0;i<3;i++){lv_tick_inc(10);lv_timer_handler();}}
void capture(const char* name){
 const char* dir=std::getenv("CATAN_UI_CAPTURE_DIR");if(!dir)return;
 pump();lv_refr_now(nullptr);std::ofstream f(std::string(dir)+"/"+name+".ppm",std::ios::binary);f<<"P6\n800 480\n255\n";
 for(uint16_t p:pixels){unsigned char rgb[]={static_cast<unsigned char>(((p>>11)&31)*255/31),static_cast<unsigned char>(((p>>5)&63)*255/63),static_cast<unsigned char>((p&31)*255/31)};f.write((char*)rgb,3);}
}
lv_obj_t* findButton(lv_obj_t* obj,const std::string& label){
 if(lv_obj_check_type(obj,&lv_button_class)&&lv_obj_get_child_count(obj)){
  auto* child=lv_obj_get_child(obj,0);if(lv_obj_check_type(child,&lv_label_class)&&label==lv_label_get_text(child))return obj;
 }
 for(uint32_t i=0;i<lv_obj_get_child_count(obj);i++)if(auto* found=findButton(lv_obj_get_child(obj,i),label))return found;
 return nullptr;
}
lv_obj_t* findLabel(lv_obj_t* obj,const std::string& value){
 if(lv_obj_check_type(obj,&lv_label_class)&&value==lv_label_get_text(obj))return obj;
 for(uint32_t i=0;i<lv_obj_get_child_count(obj);i++)if(auto* found=findLabel(lv_obj_get_child(obj,i),value))return found;
 return nullptr;
}
void click(const std::string& label){pump();auto* obj=findButton(root,label);assert(obj&&!lv_obj_has_state(obj,LV_STATE_DISABLED));lv_obj_send_event(obj,LV_EVENT_CLICKED,nullptr);pump();}
void activeGame(){
 game=std::make_unique<Game>(123);for(int i=0;i<3;i++){g().p[i].enabled=true;keys[i]=cardKeys[i];}keys[3].clear();
 assert(g().start());g().orderRoll={{12,4,5,0}};assert(g().finishOrder());
 for(int n=0;n<6;n++){int v=0;while(!g().settlementLegal(v,true))v++;assert(g().build(1,v));int e=0;while(!g().roadLegal(e,true))e++;assert(g().build(0,e));}
 assert(g().acknowledge());started=true;boardLoaded=true;dirty=false;lastImage.clear();viewer=0;verifiedTurn=g().turn;
 wroomReady=true;readyAt=lv_tick_get();sdStatus="SD: READY";go(Page::Home);pump();sent.clear();
}
void ack(const char* type,unsigned hash){char line[80];snprintf(line,sizeof line,"SAVE:%s:%08x",type,hash);receiveFromWroom(line);pump();}
int main(){
 assert(!catan_uart_is_ui_message(nullptr));
 assert(!catan_uart_is_ui_message("OTHER:READY"));
 assert(!catan_uart_is_ui_message("TESTING:READY"));
 for(const char* line:{"WROOM:READY","NFC:READY","SD:READY","UID:01020304","SAVE:OK:12345678","LOAD:END","BOARDV1:ERR:0:12345678","TEST:READY:12345678","TEST:UID:12345678:900:01020304","TEST:NFC:12345678:10:1:9:0","TEST:AUDIO:DONE:12345678:1"})assert(catan_uart_is_ui_message(line));
 lv_init();auto* display=lv_display_create(800,480);
 lv_display_set_buffers(display,pixels,nullptr,sizeof pixels,LV_DISPLAY_RENDER_MODE_FULL);
 lv_display_set_flush_cb(display,[](lv_display_t* d,const lv_area_t*,uint8_t*){lv_display_flush_ready(d);});
 catan_ui_init();pump();
 click("START GAME");click("LOAD / RELOAD");click("CONFIRM BOARD");assert(page==Page::Harbors);
 assert(g().harborCount()==9);capture("harbors");click("CONFIRM HARBORS");assert(page==Page::Players);
 // Missing harbors are explicit and can be set without changing phone JSON.
 go(Page::Harbors);pump();click("CLEAR ALL HARBORS");assert(g().harborCount()==0);
 click("CONTINUE WITHOUT HARBORS (4:1)");assert(page==Page::Players);
 activeGame();g().phase=Phase::Robber;g().resume=Phase::Actions;viewer=2;route();pump();
 assert(page==Page::Gate&&authWho==0);receiveFromWroom("UID:21222324");pump();assert(page==Page::Gate);
 receiveFromWroom("UID:01020304");pump();assert(page==Page::Robber);int old=g().robber;
 click("CONFIRM ROBBER");assert(page==Page::Confirm&&g().robber==old);click("CONFIRM");assert(g().robber!=old);
 // Exit confirmation neither saves nor abandons a game until a choice is made.
 activeGame();click("EXIT");assert(page==Page::Exit&&started&&sent.empty());capture("exit");click("CANCEL");assert(page==Page::Home&&started);
 sent.clear();click("EXIT");click("EXIT WITHOUT SAVING");assert(page==Page::Welcome&&!started&&sent.empty());
 activeGame();click("EXIT");click("SAVE & EXIT");assert(page==Page::Exit&&exitSavePending&&started);
 unsigned hash=saveHash;ack("OK",hash^1);assert(page==Page::Exit);ack("ERR",hash);assert(page==Page::Exit&&!exitSavePending&&started);
 click("SAVE & EXIT");hash=saveHash;auto payload=lastImage;ack("OK",hash);assert(page==Page::Welcome&&!started&&!dirty);
 // Main menu Resume restores that exact checkpoint and requires the correct card.
 click("RESUME SAVED GAME");char header[80];snprintf(header,sizeof header,"LOAD:BEGIN:%08x",digest(payload));receiveFromWroom(header);
 for(size_t i=0;i<payload.size();i+=80)receiveFromWroom(("LOAD:DATA:"+payload.substr(i,80)).c_str());
 receiveFromWroom("LOAD:END");pump();assert(started&&page==Page::Gate&&authWho==0);
 receiveFromWroom("UID:01020304");pump();assert(page==Page::Home);
 activeGame();click("EXIT");click("SAVE & EXIT");lv_tick_inc(8100);lv_timer_handler();pump();assert(page==Page::Exit&&!exitSavePending&&started);
 // All newly introduced pages render through the actual embedded widget code.
 activeGame();go(Page::Awards);pump();capture("scores");go(Page::Harbors);pump();
 g().phase=Phase::Actions;for(auto& v:g().vertices)if(v.owner==0)v.level=2;
 int v=0;while(!g().settlementLegal(v,true))v++;g().vertices[v].owner=0;g().vertices[v].level=1;
 for(int i=0;i<4;i++){auto it=std::find(g().deck.begin(),g().deck.end(),4);g().deck.erase(it);g().p[0].cards[4]++;}
 auto it=std::find(g().deck.begin(),g().deck.end(),4);g().deck.erase(it);g().deck.push_back(4);
 for(int r:{2,3,4}){g().bank[r]--;g().p[0].hand[r]++;}
 go(Page::Build);pump();click("DEVELOPMENT | wool + grain + ore");click("CONFIRM");
 assert(g().winner==0&&g().points(0)==10);Game restored;checkpoint::Keys restoredKeys;
 assert(checkpoint::decode(checkpoint::encode(g(),keys),restored,restoredKeys)&&restored.phase==Phase::Finished);
 capture("finished");assert(page==Page::Finished&&!findButton(root,"ROLL DICE"));
 // Playable TEST uses real widgets on isolated engine fixtures.
 activeGame();auto original=checkpoint::encode(g(),keys);auto rng=g().rng;auto bindings=cardKeys;
 go(Page::Welcome);pump();dirty=true;render();assert(lv_obj_has_state(findButton(root,"TEST"),LV_STATE_DISABLED));
 openCheckoff();assert(!inCheckoff());dirty=false;pump();render();sent.clear();click("TEST");
 assert(inCheckoff()&&page==Page::TestMenu);capture("demo-menu");
 auto reply=[](const std::string& tail){char prefix[64];snprintf(prefix,sizeof prefix,"TEST:%s",tail.c_str());receiveFromWroom(prefix);pump();};
 (void)reply;
 auto beginDemo=[](DemoKind k){selectDemo(playable_demo::index(k));pump();assert(demo->receipt->transfers.empty()&&demo->frozen.empty());char line[80];snprintf(line,sizeof line,"TEST:READY:%08x",demo->session);receiveFromWroom(line);receiveFromWroom("WROOM:READY");receiveFromWroom("NFC:READY");pump();};
 auto scan=[](const std::string& uid){char line[96];snprintf(line,sizeof line,"TEST:UID:%08x:900:%s",demo->session,uid.c_str());receiveFromWroom(line);pump();};
 auto finishAudio=[](){auto events=demo->audio;for(auto e:events){if(e.done)continue;char line[100];snprintf(line,sizeof line,"TEST:AUDIO:DISPATCH:%08x:%u:0:5:100",demo->session,e.id);receiveFromWroom(line);snprintf(line,sizeof line,"TEST:AUDIO:DONE:%08x:%u",demo->session,e.id);receiveFromWroom(line);}pump();};
 auto closeReceipt=[&](){
  assert(page==Page::TestOutcome);auto frozen=demo->frozen;auto state=checkpoint::encode(g(),keys);auto category=demo->category;
  assert(demo->receipt->reconciles(*demo->before,g()));
  auto* close=findButton(root,"CLOSE");assert(close);lv_obj_update_layout(root);lv_area_t area;lv_obj_get_coords(close,&area);assert(area.y1>=402&&area.y2<480);
  auto* content=findLabel(root,frozen);assert(content);auto* box=lv_obj_get_parent(content);
  lv_obj_scroll_to_y(box,400,LV_ANIM_OFF);pump();lv_area_t afterScroll;lv_obj_get_coords(close,&afterScroll);assert(afterScroll.y1==area.y1&&afterScroll.y2==area.y2);
  finishAudio();scan(bindings[0]);receiveFromWroom("NFC:OFFLINE");receiveFromWroom("SAVE:OK:00000000");receiveFromWroom("LOAD:END");
  lv_obj_send_event(root,LV_EVENT_CLICKED,nullptr);
  lv_tick_inc(61000);demoTick();pump();refresh();pump();
  assert(page==Page::TestOutcome&&demo->frozen==frozen&&checkpoint::encode(g(),keys)==state);
  click("CLOSE");assert(page==Page::TestMenu&&demo->selected<0&&demo->category==category&&checkpoint::encode(g(),keys)==state);
 };
 // Disconnected UART must not block category navigation. Exercise the actual
 // menu buttons, timeout result and manual CLOSE, without WROOM replies.
 click("Sound Effects");assert(page==Page::TestMenu&&demo->category==4);
 click("Hear a Sound: Dice Roll  [6.1]");assert(page==Page::TestCase&&!demo->ready);
 assert(lv_obj_has_state(findButton(root,"PLAY DICE"),LV_STATE_DISABLED));
 lv_tick_inc(15001);demoTick();pump();assert(page==Page::TestOutcome);
 assert(demo->result.find("No WROOM session acknowledgment")!=std::string::npos);
 closeReceipt();assert(demo->category==4&&findButton(root,"Hear a Sound: Dice Roll  [6.1]"));
 for(const auto& scenario:playable_demo::scenarios){auto f=playable_demo::prepare(scenario.kind,27);assert(validState(*f.game));}
 // Purchase acceptance: user identifies, opens Build, buys and sees actual card.
 beginDemo(DemoKind::BuyCard);assert(page==Page::Gate);auto initialDeck=g().deck.size();
 receiveFromWroom("UID:01020304");pump();assert(page==Page::Gate); // untagged old UID cannot authorize TEST
 scan(bindings[1]);assert(page==Page::Gate);scan(bindings[0]);assert(page==Page::Home);
 click("BUILD & EXPAND");click("DEVELOPMENT | wool + grain + ore");assert(page==Page::Confirm&&g().deck.size()==initialDeck);
 auto* purchaseConfirm=findButton(root,"CONFIRM");lv_obj_send_event(purchaseConfirm,LV_EVENT_CLICKED,nullptr);lv_obj_send_event(purchaseConfirm,LV_EVENT_CLICKED,nullptr);pump();
 assert(page==Page::TestOutcome&&g().deck.size()+1==initialDeck&&demo->confirmInputs==1);
 assert(g().p[0].hand==Hand{}&&g().conserved());capture("demo-card-outcome");
 // Viewing starts after render; pending playback prevents early persistent receipts.
 lv_tick_inc(3200);demoTick();pump();assert(page==Page::TestOutcome);closeReceipt();
 // Full seven acceptance: keep running through both discards, move and theft.
 beginDemo(DemoKind::FullSeven);scan(bindings[0]);click("ROLL DICE");assert(page==Page::Rolling);
 for(int n=0;n<dice_art::frames+20;n++){lv_tick_inc(65);lv_timer_handler();pump();}
 assert(page==Page::Gate&&authWho==1&&g().phase==Phase::Discard);scan(bindings[1]);assert(page==Page::Discard);
 discardAmount={};discardAmount[1]=4;refresh();pump();click("CONFIRM DISCARD");click("CONFIRM");
 assert(!demo->outcome&&g().phase==Phase::Discard&&authWho==2);scan(bindings[2]);discardAmount={};discardAmount[2]=4;refresh();pump();click("CONFIRM DISCARD");click("CONFIRM");
 assert(!demo->outcome&&g().phase==Phase::Robber&&g().p[0].hand[0]==7);scan(bindings[0]);hexChoice=0;click("CONFIRM ROBBER");click("CONFIRM");
 assert(!demo->outcome&&page==Page::Victim);click("Player 2");click("CONFIRM");
 assert(page==Page::TestOutcome&&g().phase==Phase::Actions&&g().total(g().p[0].hand)==8&&g().total(g().p[1].hand)==3&&g().total(g().p[2].hand)==5&&g().conserved());assert(demo->receipt->transfers.size()==3);
 assert(demo->receipt->transfers[0].from==1&&demo->receipt->transfers[0].to==-1&&demo->receipt->transfers[0].amount==4);
 assert(demo->receipt->transfers[1].from==2&&demo->receipt->transfers[1].to==-1&&demo->receipt->transfers[1].amount==4);
 assert(demo->receipt->transfers[2].from==1&&demo->receipt->transfers[2].to==0&&demo->receipt->transfers[2].amount==1);
 capture("demo-seven-outcome");closeReceipt();
 // Normal placement UI, not a diagnostic, makes the city and returns a piece.
 beginDemo(DemoKind::City);scan(bindings[0]);click("BUILD & EXPAND");click("CITY | 2 grain + 3 ore");int selectedSite=site;click("CONFIRM PLACEMENT");click("CONFIRM");
 assert(page==Page::TestOutcome&&g().vertices[selectedSite].level==2&&g().pieces(0,1)==0);
 assert(demo->receipt->transfers.size()==2&&demo->receipt->transfers[0].resource==3&&demo->receipt->transfers[0].amount==2&&demo->receipt->transfers[1].resource==4&&demo->receipt->transfers[1].amount==3);
 assert(demo->frozen.find("cities 4 -> 3")!=std::string::npos&&demo->frozen.find("settlements 4 -> 5")!=std::string::npos);
 capture("demo-city-outcome");closeReceipt();
 beginDemo(DemoKind::RejectPurchase);scan(bindings[0]);click("BUILD & EXPAND");auto before=checkpoint::encode(g(),keys);click("DEVELOPMENT | wool + grain + ore");click("CONFIRM");assert(page==Page::TestOutcome&&checkpoint::encode(g(),keys)==before);closeReceipt();
 beginDemo(DemoKind::CancelPurchase);scan(bindings[0]);click("BUILD & EXPAND");before=checkpoint::encode(g(),keys);click("DEVELOPMENT | wool + grain + ore");click("CANCEL");assert(page==Page::TestOutcome&&checkpoint::encode(g(),keys)==before);closeReceipt();
 // Remaining interactive families use the same actual confirmation widgets.
 for(auto k:{DemoKind::Road,DemoKind::Settlement,DemoKind::LastRoad,DemoKind::LastSettlement,DemoKind::LastCity}){
  beginDemo(k);scan(bindings[0]);click("BUILD & EXPAND");
  click(demo->kind==0?"ROAD | brick + lumber":demo->kind==1?"SETTLEMENT | brick + lumber + wool + grain":"CITY | 2 grain + 3 ore");
  click("CONFIRM PLACEMENT");click("CONFIRM");assert(page==Page::TestOutcome&&g().conserved());closeReceipt();
 }
 for(auto& scenario:playable_demo::scenarios)if(playable_demo::placementDiagnostic(scenario.kind)){
  beginDemo(scenario.kind);scan(bindings[0]);click("BUILD & EXPAND");
  click(demo->kind==0?"ROAD | brick + lumber":demo->kind==1?"SETTLEMENT | brick + lumber + wool + grain":"CITY | 2 grain + 3 ore");
  before=checkpoint::encode(g(),keys);click("SUBMIT EXCLUDED SITE");assert(page==Page::TestOutcome&&checkpoint::encode(g(),keys)==before);closeReceipt();
 }
 for(auto k:{DemoKind::Bank4,DemoKind::Bank3,DemoKind::Bank2,DemoKind::BankUnowned,DemoKind::BankWrong,DemoKind::BankPoor,DemoKind::BankEmpty,DemoKind::BankApproval}){
  beginDemo(k);scan(bindings[0]);click("BANK & HARBORS");click("CONFIRM EXCHANGE");click("CONFIRM");assert(page==Page::TestOutcome);closeReceipt();
 }
 for(auto k:{DemoKind::Trade,DemoKind::TradePoor,DemoKind::TradeOverlap,DemoKind::TradeApproval}){
  beginDemo(k);scan(bindings[0]);click("PLAYER TRADE");offer={};request={};offer[0]=k==DemoKind::TradeOverlap?1:2;request[k==DemoKind::TradeOverlap?0:4]=k==DemoKind::TradePoor?2:1;refresh();pump();
  if(k==DemoKind::TradePoor)assert(demoTradeCheck().find("holds 1, short 1")!=std::string::npos);
  capture(k==DemoKind::TradePoor?"demo-trade-shortage":"demo-trade-proposal");
  before=checkpoint::encode(g(),keys);click("REVIEW & APPROVE");click("CONFIRM");assert(page==Page::Gate&&checkpoint::encode(g(),keys)==before);
  scan(bindings[0]);assert(page==Page::Gate);scan(bindings[1]);click("APPROVE TRADE");assert(page==Page::TestOutcome);
  if(k==DemoKind::Trade||k==DemoKind::TradeApproval){assert(demo->receipt->transfers.size()==2);assert(demo->receipt->transfers[0].from==0&&demo->receipt->transfers[0].amount==2);assert(demo->receipt->transfers[1].from==1&&demo->receipt->transfers[1].resource==4);}
  else{assert(demo->receipt->transfers.empty());assert(demo->frozen.find("Outcome: rejected")!=std::string::npos);}
  closeReceipt();
 }
 beginDemo(DemoKind::TradeEmpty);scan(bindings[0]);click("PLAYER TRADE");click("REVIEW & APPROVE");assert(page==Page::TestOutcome);closeReceipt();
 for(auto k:{DemoKind::Knight,DemoKind::Monopoly,DemoKind::Plenty,DemoKind::FreeRoads,DemoKind::SecondCard}){
  beginDemo(k);scan(bindings[0]);click("YOUR CARDS");click("PLAY SELECTED CARD");click("CONFIRM");
  if(k==DemoKind::Knight){assert(!demo->outcome);hexChoice=0;click("CONFIRM ROBBER");click("CONFIRM");click("Player 2");click("CONFIRM");}
  if(k==DemoKind::FreeRoads){assert(!demo->outcome);click("CONFIRM PLACEMENT");click("CONFIRM");assert(!demo->outcome);click("CONFIRM PLACEMENT");click("CONFIRM");}
  assert(page==Page::TestOutcome&&g().conserved());closeReceipt();
 }
 for(auto k:{DemoKind::Produce,DemoKind::ShortOne,DemoKind::ShortMany,DemoKind::Roll}){
  beginDemo(k);scan(bindings[0]);click("ROLL DICE");for(int n=0;n<dice_art::frames+20;n++){lv_tick_inc(65);lv_timer_handler();pump();}assert(page==Page::TestOutcome);closeReceipt();
 }
 beginDemo(DemoKind::RollAgain);scan(bindings[0]);assert(lv_obj_has_state(findButton(root,"ROLL DICE"),LV_STATE_DISABLED));click("TRY SECOND ROLL");assert(page==Page::TestOutcome);closeReceipt();
 for(auto k:{DemoKind::Robber,DemoKind::RobberEmpty,DemoKind::RobberNone}){
  beginDemo(k);scan(bindings[0]);hexChoice=0;click("CONFIRM ROBBER");click("CONFIRM");
  if(k==DemoKind::Robber){assert(!demo->outcome);click("Player 2");click("CONFIRM");}assert(page==Page::TestOutcome);closeReceipt();
 }
 beginDemo(DemoKind::RobberSame);scan(bindings[0]);click("SUBMIT CURRENT HEX");assert(page==Page::TestOutcome);closeReceipt();
 beginDemo(DemoKind::RobberIneligible);scan(bindings[0]);click("SUBMIT NONADJACENT P3");assert(page==Page::TestOutcome);closeReceipt();
 beginDemo(DemoKind::WrongDiscard);scan(bindings[1]);click("CONFIRM DISCARD");click("CONFIRM");assert(page==Page::TestOutcome);closeReceipt();
 for(auto k:{DemoKind::Setup3,DemoKind::SetupReverse,DemoKind::SetupFirst,DemoKind::SetupSecond}){
  beginDemo(k);for(int step=0;step<12&&!demo->outcome;step++){if(page==Page::Gate)scan(bindings[authWho]);click("CONFIRM PLACEMENT");if(page==Page::Gate)scan(bindings[authWho]);click("CONFIRM");}assert(page==Page::TestOutcome);closeReceipt();
 }
 beginDemo(DemoKind::MissingApproval);scan(bindings[0]);click("PLAYER TRADE");offer[0]=2;request[4]=1;refresh();pump();click("REVIEW & APPROVE");click("CONFIRM");before=checkpoint::encode(g(),keys);lv_tick_inc(10001);demoTick();pump();assert(page==Page::TestOutcome&&checkpoint::encode(g(),keys)==before);closeReceipt();
 beginDemo(DemoKind::EditApproval);scan(bindings[0]);click("PLAYER TRADE");offer[0]=2;request[4]=1;refresh();pump();click("REVIEW & APPROVE");click("CANCEL");click("-");click("INSPECT OLD APPROVAL");assert(page==Page::TestOutcome&&!confirmed);closeReceipt();
 for(auto k:{DemoKind::Recovery,DemoKind::ManualTransfer,DemoKind::TradeInactive,DemoKind::Below300,DemoKind::At300}){
  beginDemo(k);click(k==DemoKind::Below300?"INJECT 299 ms":k==DemoKind::At300?"INJECT 300 ms":"INSPECT DIAGNOSTIC");assert(page==Page::TestOutcome);closeReceipt();
 }
 // Re-entry, early exit and stale timers/telemetry cannot affect a new scenario.
 beginDemo(DemoKind::FullSeven);scan(bindings[0]);click("ROLL DICE");auto oldSession=demo->session;demoMenu();pump();assert(!rollTimer);
 beginDemo(DemoKind::BuyCard);before=checkpoint::encode(g(),keys);char stale[100];snprintf(stale,sizeof stale,"TEST:UID:%08x:900:01020304",oldSession);receiveFromWroom(stale);lv_tick_inc(2000);lv_timer_handler();pump();assert(page==Page::Gate&&checkpoint::encode(g(),keys)==before&&!demo->forcedA);
 click("EXIT TEST");closeReceipt();beginDemo(DemoKind::Register4);
 for(int i=0;i<4;i++){click(player(i)+"\nNOT BOUND");scan(bindings[i]);}
 assert(page==Page::TestOutcome&&demo->temporaryCards==bindings&&registryWrites==0);closeReceipt();
 beginDemo(DemoKind::RegisterDuplicate);click("Player 2\nNOT BOUND");scan(bindings[0]);assert(page==Page::TestOutcome);closeReceipt();
 beginDemo(DemoKind::HearDice);pump();click("PLAY DICE");assert(page==Page::TestCase);finishAudio();assert(page==Page::TestOutcome);assert(demo->frozen.find("START -> END BALANCES")==std::string::npos);closeReceipt();
 // A sent command is not playback success; a late DONE cannot rewrite timeout evidence.
 beginDemo(DemoKind::HearRobber);click("PLAY ROBBER");assert(page==Page::TestCase&&demo->soundWaiting);
 assert(lv_obj_has_state(findButton(root,"PLAY ROBBER"),LV_STATE_DISABLED));
 lv_tick_inc(15001);demoTick();pump();assert(page==Page::TestOutcome&&demo->frozen.find("awaiting hardware confirmation")!=std::string::npos);closeReceipt();
 beginDemo(DemoKind::HearDice);click("PLAY DICE");char queueFull[100];snprintf(queueFull,sizeof queueFull,"TEST:AUDIO:QUEUE_FULL:%08x:%u",demo->session,demo->audio.back().id);receiveFromWroom(queueFull);pump();assert(page==Page::TestOutcome&&demo->frozen.find("queue full")!=std::string::npos);closeReceipt();
 beginDemo(DemoKind::SoundReplay);click("PLAY DICE");auto soundCommand=demo->lastSound;click("REPLAY SAME EVENT");assert(sent.back()==soundCommand);finishAudio();char dup[100];snprintf(dup,sizeof dup,"TEST:AUDIO:DUP:%08x:%u",demo->session,demo->audio.back().id);receiveFromWroom(dup);pump();assert(page==Page::TestOutcome&&demo->duplicate);closeReceipt();
 beginDemo(DemoKind::ApprovalTimeout);scan(bindings[0]);click("BUILD & EXPAND");click("DEVELOPMENT | wool + grain + ore");before=checkpoint::encode(g(),keys);lv_tick_inc(60001);demoTick();pump();assert(page==Page::TestOutcome&&checkpoint::encode(g(),keys)==before&&!confirmed&&!approving);closeReceipt();
 beginDemo(DemoKind::InjectFailure);scan(bindings[0]);click("BUILD & EXPAND");click("DEVELOPMENT | wool + grain + ore");before=checkpoint::encode(g(),keys);click("INJECT OFFLINE (SIMULATED)");assert(page==Page::TestOutcome&&checkpoint::encode(g(),keys)==before&&!confirmed);closeReceipt();
 for(auto k:{DemoKind::PurchaseApproval,DemoKind::Once}){beginDemo(k);scan(bindings[0]);click("BUILD & EXPAND");click("DEVELOPMENT | wool + grain + ore");click("CONFIRM");assert(page==Page::TestOutcome);closeReceipt();}
 beginDemo(DemoKind::CancelApproval);scan(bindings[0]);click("BUILD & EXPAND");click("DEVELOPMENT | wool + grain + ore");click("CANCEL");assert(page==Page::TestOutcome);closeReceipt();
 beginDemo(DemoKind::ReaderFailure);scan(bindings[0]);click("BUILD & EXPAND");click("DEVELOPMENT | wool + grain + ore");before=checkpoint::encode(g(),keys);receiveFromWroom("NFC:OFFLINE");pump();assert(page==Page::TestOutcome&&checkpoint::encode(g(),keys)==before);closeReceipt();
 beginDemo(DemoKind::Register3);for(int i=0;i<3;i++){click(player(i)+"\nNOT BOUND");scan(bindings[i]);}assert(page==Page::TestOutcome);closeReceipt();
 beginDemo(DemoKind::UnknownCard);scan("AABBCCDD");assert(page==Page::TestOutcome);closeReceipt();
 beginDemo(DemoKind::Latency);scan(bindings[0]);assert(page==Page::TestOutcome);closeReceipt();
 beginDemo(DemoKind::RePresent);scan(bindings[0]);assert(!demo->outcome);lv_tick_inc(350);scan(bindings[0]);assert(page==Page::TestOutcome);closeReceipt();
 beginDemo(DemoKind::Hold);scan(bindings[0]);char stats[128];snprintf(stats,sizeof stats,"TEST:NFC:%08x:100:10:90:40",demo->session);receiveFromWroom(stats);snprintf(stats,sizeof stats,"TEST:NFC:%08x:150:10:140:40",demo->session);receiveFromWroom(stats);assert(demo->raw==50&&demo->suppressed==50&&demo->uidEvents==1);lv_tick_inc(5001);receiveFromWroom("WROOM:READY");demoTick();pump();assert(page==Page::TestOutcome);closeReceipt();
 for(auto k:{DemoKind::HearRobber,DemoKind::HearError,DemoKind::HearBuild,DemoKind::HearTrade,DemoKind::HearScan}){
  beginDemo(k);click(k==DemoKind::HearRobber?"PLAY ROBBER":k==DemoKind::HearError?"PLAY ERROR":k==DemoKind::HearBuild?"PLAY BUILD":k==DemoKind::HearTrade?"PLAY TRADE":"PLAY SCAN");assert(page==Page::TestCase);finishAudio();assert(page==Page::TestOutcome);closeReceipt();
 }
 beginDemo(DemoKind::Seven);scan(bindings[0]);click("ROLL DICE");for(int n=0;n<dice_art::frames+20;n++){lv_tick_inc(65);lv_timer_handler();pump();}scan(bindings[1]);discardAmount={};discardAmount[1]=4;click("CONFIRM DISCARD");click("CONFIRM");assert(!demo->outcome);scan(bindings[2]);discardAmount={};discardAmount[2]=4;click("CONFIRM DISCARD");click("CONFIRM");assert(!demo->outcome&&g().phase==Phase::Robber);scan(bindings[0]);hexChoice=0;click("CONFIRM ROBBER");click("CONFIRM");click("Player 2");click("CONFIRM");assert(page==Page::TestOutcome);closeReceipt();
 beginDemo(DemoKind::Hold);scan(bindings[0]);receiveFromWroom("NFC:OFFLINE");pump();assert(page==Page::TestOutcome&&demo->result.find("did not complete")!=std::string::npos);closeReceipt();
 // Navigation preserves the selected category and scroll after manual CLOSE.
 click("Trading & Purchases");lv_obj_scroll_to_y(testList,200,LV_ANIM_OFF);int scrollBefore=lv_obj_get_scroll_y(testList);
 beginDemo(DemoKind::BuyCard);scan(bindings[0]);capture("demo-turn");click("BUILD & EXPAND");click("DEVELOPMENT | wool + grain + ore");click("CONFIRM");capture("demo-card-outcome");closeReceipt();assert(demo->category==0&&lv_obj_get_scroll_y(testList)==scrollBefore);
 // Missing feedback produces a timed failure, never leaves a pending fixture.
 selectDemo(playable_demo::index(DemoKind::BuyCard));pump();lv_tick_inc(15001);demoTick();pump();assert(page==Page::TestOutcome&&!demo->ready);closeReceipt();
 receiveFromWroom("SAVE:OK:00000000");receiveFromWroom("LOAD:BEGIN:00000000");receiveFromWroom("LOAD:DATA:bad");receiveFromWroom("LOAD:END");
 for(const auto& line:sent)assert(line.rfind("BEGIN:",0)!=0&&line.rfind("DATA:",0)!=0&&line!="END\n"&&line!="LOAD\n");
 click("RETURN HOME");assert(!demo&&page==Page::Welcome&&checkpoint::encode(g(),keys)==original&&g().rng==rng&&cardKeys==bindings&&registryWrites==0&&!dirty);
 auto priorStatus=uartStatus;receiveFromWroom(stale);assert(uartStatus==priorStatus);
 click("START GAME");assert(page==Page::Board&&!demo); // normal flow still available
 // Existing production UI approvals: cancellation, late UID and duplicate tap.
 activeGame();g().phase=Phase::Actions;g().bank[0]-=4;g().p[0].hand[0]+=4;giveR=0;takeR=1;batches=1;
 go(Page::Bank);pump();original=checkpoint::encode(g(),keys);click("CONFIRM EXCHANGE");
 click("CANCEL");assert(checkpoint::encode(g(),keys)==original);
 click("CONFIRM EXCHANGE");
 auto* confirmButton=findButton(root,"CONFIRM");assert(confirmButton);
 lv_obj_send_event(confirmButton,LV_EVENT_CLICKED,nullptr);auto once=checkpoint::encode(g(),keys);
 lv_obj_send_event(confirmButton,LV_EVENT_CLICKED,nullptr);assert(checkpoint::encode(g(),keys)==once);pump();auto committed=checkpoint::encode(g(),keys);assert(committed!=original&&page==Page::Home);
 receiveFromWroom("UID:01020304");assert(checkpoint::encode(g(),keys)==committed);
 go(Page::Bank);pump();original=checkpoint::encode(g(),keys);click("CONFIRM EXCHANGE");receiveFromWroom("NFC:OFFLINE");pump();assert(!approving&&!confirmed&&checkpoint::encode(g(),keys)==original);
 receiveFromWroom("NFC:READY");viewer=0;verifiedTurn=g().turn;go(Page::Bank);pump();click("CONFIRM EXCHANGE");lv_tick_inc(60001);lv_timer_handler();pump();assert(!approving&&!confirmed&&checkpoint::encode(g(),keys)==original);
 // Both actual production trade approvals, wrong cards and duplicate final taps.
 activeGame();g().phase=Phase::Actions;g().bank[0]-=3;g().p[0].hand[0]+=3;g().bank[1]-=3;g().p[1].hand[1]+=3;
 partner=1;offer=Hand{{1,0,0,0,0}};request=Hand{{0,1,0,0,0}};tradeApproval=0;viewer=-1;verifiedTurn=-1;
 go(Page::Trade);pump();original=checkpoint::encode(g(),keys);click("REVIEW & APPROVE");assert(page==Page::Gate);
 receiveFromWroom("UID:11121314");pump();assert(page==Page::Gate&&checkpoint::encode(g(),keys)==original);
 receiveFromWroom("UID:01020304");pump();assert(page==Page::Confirm);click("CONFIRM");assert(page==Page::Gate&&checkpoint::encode(g(),keys)==original);
 receiveFromWroom("UID:01020304");pump();assert(page==Page::Gate);
 receiveFromWroom("UID:11121314");pump();assert(page==Page::Trade&&tradeApproval==2&&checkpoint::encode(g(),keys)==original);
 auto* approve=findButton(root,"APPROVE TRADE");assert(approve);
 lv_obj_send_event(approve,LV_EVENT_CLICKED,nullptr);committed=checkpoint::encode(g(),keys);assert(committed!=original);
 lv_obj_send_event(approve,LV_EVENT_CLICKED,nullptr);assert(checkpoint::encode(g(),keys)==committed);pump();
 // Recovery acknowledgment replay cannot execute the already committed action.
 hash=saveHash;ack("OK",hash);ack("OK",hash);assert(checkpoint::encode(g(),keys)==committed);
 go(Page::Welcome);pump();click("RESUME SAVED GAME");
 snprintf(header,sizeof header,"LOAD:BEGIN:%08x",digest(committed));receiveFromWroom(header);
 for(size_t i=0;i<committed.size();i+=80)receiveFromWroom(("LOAD:DATA:"+committed.substr(i,80)).c_str());
 receiveFromWroom("LOAD:END");pump();ack("OK",hash);ack("OK",hash);assert(checkpoint::encode(g(),keys)==committed);
 // Canceled proposal cannot execute after its draft changes; a new action can.
 activeGame();g().phase=Phase::Actions;g().bank[0]-=8;g().p[0].hand[0]+=8;giveR=0;takeR=1;batches=1;
 go(Page::Bank);pump();original=checkpoint::encode(g(),keys);click("CONFIRM EXCHANGE");click("CANCEL");takeR=2;
 receiveFromWroom("UID:01020304");assert(!confirmed&&!approving&&checkpoint::encode(g(),keys)==original);
 click("CONFIRM EXCHANGE");click("CONFIRM");assert(checkpoint::encode(g(),keys)!=original);
 original=checkpoint::encode(g(),keys);go(Page::Bank);pump();click("CONFIRM EXCHANGE");click("CONFIRM");assert(checkpoint::encode(g(),keys)!=original);
 std::cout<<"Playable demo acceptance, persistent receipts, session isolation, no SD/NVS writes and original production checks passed\n";
 std::cout<<"LVGL UI: harbor setup, robber card gate, exit/cancel/save failure/timeout/ack and Resume passed\n";
}
