// TEST prepares RAM fixtures and observes production UI actions. It never owns
// alternate purchase/trade/build rules. All persistence remains outside TEST.
using DemoKind=playable_demo::Kind;
struct DemoAudio {uint32_t id,at;std::string cue;bool done=false;unsigned dispatches=0;};
struct CheckoffSession {
 std::unique_ptr<Game> originalGame,before;
 std::unique_ptr<demo_receipt::Recorder> receipt;
 std::string frozen,heading,requestText;
 bool soundWaiting=false;uint32_t soundAt=0;
 std::function<void()> restore;
 checkpoint::Keys temporaryCards{};
 int selected=-1,category=0,target=-1,kind=0,forcedA=0,forcedB=0,uidEvents=0,confirmInputs=0;
 int scroll[5]={};
 uint32_t session=0,pingAt=0,statsAt=0,scenarioAt=0,resultAt=0,lastAudioAt=0,firstUidAt=0,missingAt=0;
 uint32_t raw=0,emitted=0,suppressed=0,misses=0,rawBase=0,emitBase=0,suppressBase=0,missBase=0;
 bool ready=false,forwarding=false,statsStarted=false,canceled=false,edited=false,rolled=false;
 bool outcome=false,duplicate=false,offline=false,expired=false;
 long long rollUs=0;
 std::string uid,live,result,lastSound;
 std::vector<DemoAudio> audio;
};
std::unique_ptr<CheckoffSession> demo;
lv_obj_t *testLiveLabel=nullptr,*testList=nullptr,*testEvidenceLabel=nullptr;
std::string demoEvidence();
std::string demoPreview(Page context);
std::string demoCompleted();
const char* const demoCues[]={"DICE","BUILD","ROBBER","SCAN","TRADE","ERROR"};
bool inCheckoff(){return bool(demo);}
DemoKind demoKind(){return playable_demo::scenarios[demo->selected].kind;}
void demoControl(const char* command){if(!demo||!demo->session)return;char s[72];snprintf(s,sizeof s,"TEST:%s:%08x\n",command,(unsigned)demo->session);uart_link_send(s);}
void demoClearPending(){
 if(rollTimer){lv_timer_delete(rollTimer);rollTimer=nullptr;}
 confirmed=nullptr;approving=false;tradeApproval=0;viewer=-1;verifiedTurn=-1;authWho=-1;
 if(demo){demo->forcedA=demo->forcedB=0;demo->forwarding=false;}
}
void demoMenu(){
 if(!demo){return;}demoControl("CLOSE");demoClearPending();
 demo->session=0;demo->selected=-1;demo->outcome=false;demo->audio.clear();testLiveLabel=nullptr;go(Page::TestMenu);
}
void closeCheckoff(){
 if(!demo){return;}demoControl("CLOSE");demoClearPending();
 game=std::move(demo->originalGame);demo->restore();demo.reset();testLiveLabel=nullptr;go(Page::Welcome);
 message="Normal game, saved checkpoint and fixed bindings preserved.";
}
void openCheckoff(){
 if(demo)return;
 if(dirty||awaitLoad||boardPending||approving||exitSavePending){message="Finish pending save/load/approval before TEST.";refresh();return;}
 demo=std::make_unique<CheckoffSession>();demo->originalGame=std::move(game);
 // Values touched by normal widgets while they operate on the fixture are
 // restored along with the original engine (including its RNG) on exit.
 const auto k=keys,c=cardKeys,d=cardDraft;const auto o=offer,q=request,da=discardAmount;
 const auto li=lastImage,si=saveState,cs=cardStorageError,cf=confirmation;
 const bool st=started,bl=boardLoaded,di=dirty,hs=hasSave,re=reportedSaveError,cr=cardSetupReview;
 const uint32_t sh=saveHash,sa=savedAt,at=sentAt,ap=approvalAt;
 const int av=authWho,v=viewer,vt=verifiedTurn,en=enroll,sl=cardSetupSlot,pa=partner,gr=giveR,tr=takeR,ba=batches,bk=buildKind,se=site,dk=devKind,r1=res1,r2=res2,hc=hexChoice;
 const Page cp=cancelPage,rp=returnPage;
 demo->restore=[=]{keys=k;cardKeys=c;cardDraft=d;offer=o;request=q;discardAmount=da;lastImage=li;saveState=si;cardStorageError=cs;confirmation=cf;started=st;boardLoaded=bl;dirty=di;hasSave=hs;reportedSaveError=re;cardSetupReview=cr;saveHash=sh;savedAt=sa;sentAt=at;approvalAt=ap;authWho=av;viewer=v;verifiedTurn=vt;enroll=en;cardSetupSlot=sl;partner=pa;giveR=gr;takeR=tr;batches=ba;buildKind=bk;site=se;devKind=dk;res1=r1;res2=r2;hexChoice=hc;cancelPage=cp;returnPage=rp;};
 game=std::make_unique<Game>(seed());started=false;boardLoaded=false;dirty=false;lastImage.clear();go(Page::TestMenu);
}
void demoFinish(const std::string& reason){
 if(!demo||demo->selected<0||demo->outcome)return;
 demo->receipt->observe(g());
 demo->result=reason;demo->live="Frozen result. Tap CLOSE when finished presenting.";demo->outcome=true;demo->resultAt=0;demo->forcedA=demo->forcedB=0;
 demo->soundWaiting=false;
 if(rollTimer){lv_timer_delete(rollTimer);rollTimer=nullptr;}
 demo->frozen=demoEvidence();
 g().observeResource=nullptr;
 confirmed=nullptr;approving=false;tradeApproval=0;
 std::printf("[DEMO] endpoint=%s scenario=%s conserved=%d\n",reason.c_str(),playable_demo::scenarios[demo->selected].title,g().conserved());
 go(Page::TestOutcome);
}
void selectDemo(int i){
 if(!demo||demo->outcome||i<0||i>=playable_demo::count)return;
 if(testList)demo->scroll[demo->category]=lv_obj_get_scroll_y(testList);
 demoControl("CLOSE");demoClearPending();
 auto fixture=playable_demo::prepare(playable_demo::scenarios[i].kind,seed());
 game=std::move(fixture.game);demo->before=std::make_unique<Game>(g());
 demo->receipt=std::make_unique<demo_receipt::Recorder>(g());
 demo->frozen.clear();demo->heading.clear();demo->requestText.clear();demo->soundWaiting=false;
 g().observeResource=[](int p,int r,int delta,const char* why){if(demo&&!demo->outcome)demo->receipt->resource(p,r,delta,why);};
 demo->selected=i;demo->category=playable_demo::scenarios[i].category;
 demo->target=fixture.target;demo->kind=fixture.kind;demo->forcedA=fixture.forcedA;demo->forcedB=fixture.forcedB;
 demo->outcome=demo->ready=demo->statsStarted=demo->canceled=demo->edited=demo->rolled=demo->duplicate=demo->offline=demo->expired=false;
 demo->audio.clear();demo->lastSound.clear();demo->uid.clear();demo->live="Waiting for WROOM session acknowledgment...";
 demo->uidEvents=demo->confirmInputs=0;demo->firstUidAt=demo->resultAt=demo->missingAt=0;demo->rollUs=0;
 static uint32_t generation=seed()|1u;if(!++generation)++generation;demo->session=generation;
 demo->scenarioAt=demo->pingAt=demo->statsAt=lv_tick_get();demoControl("OPEN");
 keys={};if(player_registry::valid(demo->temporaryCards))cardKeys=demo->temporaryCards;
 for(int p=0;p<4;p++)if(g().p[p].enabled)keys[p]=cardKeys[p];
 offer={};request={};discardAmount={};partner=1;giveR=0;takeR=1;batches=1;buildKind=fixture.kind;site=-1;devKind=fixture.card;res1=4;res2=3;hexChoice=0;
 started=false;boardLoaded=true;cardSetupReview=false;cardSetupSlot=-1;cardDraft={};
 const auto k=demoKind();
 if(k==DemoKind::Register3||k==DemoKind::Register4||k==DemoKind::RegisterDuplicate){
  if(k==DemoKind::RegisterDuplicate){cardDraft[0]=cardKeys[0];}go(Page::CardSetup);
 }else if(playable_demo::diagnostic(k)||k==DemoKind::Hold||k==DemoKind::RePresent||k==DemoKind::Latency||k>=DemoKind::HearDice)go(Page::TestCase);
 else if(!player_registry::valid(cardKeys)){go(Page::TestCase);demo->live="No complete fixed registry. Run Register 4 cards temporarily first.";}
 else if(g().phase==Phase::Settlement||g().phase==Phase::SetupRoad)gate(g().active,Page::Place);
 else route();
}
void demoInput(const std::string& label){
 if(!demo||demo->selected<0||demo->outcome)return;
 if(label=="CONFIRM")++demo->confirmInputs;
 // Capture the proposal before its callback can clear controls or advance phase.
 if(label=="CONFIRM"||label=="APPROVE TRADE"||label=="REVIEW & APPROVE"||label=="CANCEL"||label=="REJECT"||label.rfind("SUBMIT",0)==0){
  auto preview=demoPreview(page==Page::Confirm?cancelPage:page);
  demo->requestText=(page==Page::Confirm?confirmation+"\n":"Requested: "+label+"\n")+preview;
 }
}
void demoSoundSent(const char* cmd,uint32_t seq,const char* cue){
 if(!demo||demo->selected<0||demo->outcome)return;
 if(demo->audio.size()>=128){demoFinish("Observation limit reached; restart the scenario.");return;}
 demo->audio.push_back({seq,lv_tick_get(),cue,false,0});demo->lastSound=cmd;demo->lastAudioAt=lv_tick_get();
}
bool rollForUi(){
 if(!demo||demo->selected<0)return g().roll();
 auto begin=std::chrono::steady_clock::now();bool ok;
 if(g().phase==Phase::Roll&&demo->forcedA){g().d1=demo->forcedA;g().d2=demo->forcedB;demo->forcedA=demo->forcedB=0;ok=g().resolveRoll(g().d1+g().d2);}
 else ok=g().roll();
 demo->rollUs=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-begin).count();demo->rolled|=ok;return ok;
}
bool demoRejectedCase(DemoKind k){switch(k){
 case DemoKind::TradePoor:case DemoKind::TradeEmpty:case DemoKind::TradeOverlap:
 case DemoKind::BankPoor:case DemoKind::BankEmpty:case DemoKind::BankUnowned:case DemoKind::BankWrong:
 case DemoKind::RejectPurchase:case DemoKind::SecondCard:case DemoKind::WrongDiscard:return true;
 default:return false;}}
void demoAfterAction(const std::string& label,Page prior){
 if(!demo||demo->selected<0||demo->outcome)return;
 demo->receipt->observe(g());
 auto k=demoKind();auto& b=*demo->before;
 if((!g().error.empty()&&(label=="CONFIRM"||label=="APPROVE TRADE"||label=="ROLL_LANDED"))||(label=="REVIEW & APPROVE"&&!message.empty())){
  demoFinish(std::string(prior==Page::Trade||cancelPage==Page::Trade?"Trade rejected - ":"Action rejected - ")+(g().error.empty()?message:g().error));return;
 }
 if((prior==Page::Confirm&&label=="CANCEL")||label=="REJECT"){
  demo->canceled=true;
  if(k!=DemoKind::EditApproval){demoFinish("Canceled - presenter declined the pending action; no additional resources moved.");return;}
 }
 if(k==DemoKind::EditApproval&&demo->canceled&&(label=="+"||label=="-"))demo->edited=true;
 if(k==DemoKind::MissingApproval&&tradeApproval==2&&!demo->missingAt)demo->missingAt=lv_tick_get();
 bool done=false;
 switch(k){
 case DemoKind::BuyCard:case DemoKind::Once:case DemoKind::PurchaseApproval:done=g().deck.size()+1==b.deck.size();break;
 case DemoKind::Road:case DemoKind::LastRoad:done=g().roads(0)==b.roads(0)+1;break;
 case DemoKind::Settlement:case DemoKind::LastSettlement:done=g().pieces(0,1)==b.pieces(0,1)+1;break;
 case DemoKind::City:case DemoKind::LastCity:done=g().pieces(0,2)==b.pieces(0,2)+1;break;
 case DemoKind::Trade:case DemoKind::TradeApproval:done=g().p[0].hand!=b.p[0].hand&&tradeApproval==0;break;
 case DemoKind::Bank4:case DemoKind::Bank3:case DemoKind::Bank2:case DemoKind::BankApproval:done=g().bank!=b.bank;break;
 case DemoKind::Plenty:case DemoKind::Monopoly:done=g().devPlayed;break;
 case DemoKind::FreeRoads:done=g().devPlayed&&g().phase==Phase::Actions;break;
 case DemoKind::Knight:done=g().devPlayed&&g().phase==Phase::Actions;break;
 case DemoKind::Roll:case DemoKind::Produce:case DemoKind::ShortOne:case DemoKind::ShortMany:done=label=="ROLL_LANDED";break;
 case DemoKind::Seven:done=demo->rolled&&g().phase==Phase::Actions&&page!=Page::Rolling;break;
 case DemoKind::FullSeven:done=demo->rolled&&g().phase==Phase::Actions&&page!=Page::Rolling;break;
 case DemoKind::Robber:case DemoKind::RobberEmpty:case DemoKind::RobberNone:done=g().phase==Phase::Actions;break;
 case DemoKind::Setup3:done=g().phase==Phase::Handoff;break;
 case DemoKind::SetupReverse:done=g().setupStep==4;break;
 case DemoKind::SetupFirst:case DemoKind::SetupSecond:done=g().phase==Phase::SetupRoad;break;
 default:break;
 }
 if(done){demoFinish(demoCompleted());return;}
 if(k==DemoKind::ApprovalTimeout||k==DemoKind::ReaderFailure||k==DemoKind::InjectFailure){
  if((demo->expired||demo->offline)&&!approving&&!confirmed)demoFinish(demo->expired?"Real 60-second approval expired; pending action cleared.":"Reader OFFLINE invalidated the pending approval.");
 }
}
void demoLive(){if(testLiveLabel&&demo&&!demo->outcome)lv_label_set_text(testLiveLabel,demo->live.c_str());}
void demoUid(const std::string& uid,unsigned scanUs){
 if(!demo->ready||demo->outcome||!player_registry::validUID(uid))return;
 auto k=demoKind();Page prior=page;int priorSlot=cardSetupSlot;auto draftBefore=cardDraft;
 ++demo->uidEvents;
 if(demo->uid.empty()){demo->uid=uid;demo->firstUidAt=lv_tick_get();}
 if(k==DemoKind::Hold||k==DemoKind::RePresent||k==DemoKind::Latency){
  int who=player_registry::owner(cardKeys,uid);demo->live="Full UID "+uid+" | "+(who<0?"unregistered":player(who))+"\nAccepted events: "+std::to_string(demo->uidEvents)+" | reader transaction: "+std::to_string(scanUs)+" us\nThis is NOT physical presentation-to-identification latency.";sound("SCAN");demoLive();
  if(k==DemoKind::Latency&&who>=0)demoFinish(demo->live);
  if(k==DemoKind::RePresent&&demo->uidEvents>=2)demoFinish(uid==demo->uid?"Same full UID accepted after re-presentation.":"Different UID received; same-card re-presentation not established.");
  return;
 }
 // Only an acknowledged, tagged session reaches the exact production handler.
 demo->forwarding=true;catan_ui_set_status(("UID:"+uid).c_str());demo->forwarding=false;
 if(k==DemoKind::UnknownCard&&prior==Page::Gate&&player_registry::owner(cardKeys,uid)<0){demoFinish("Real unregistered UID rejected: "+uid);return;}
 if(k==DemoKind::RegisterDuplicate&&priorSlot>=0&&cardDraft==draftBefore&&player_registry::owner(draftBefore,uid)>=0){demoFinish("Duplicate full UID rejected; temporary registry unchanged.");return;}
 if(k==DemoKind::Register3||k==DemoKind::Register4){
  int count=0;for(auto& c:cardDraft)count+=!c.empty();
  if(count>=(k==DemoKind::Register3?3:4)){
   if(player_registry::valid(cardDraft))demo->temporaryCards=cardDraft;
   demoFinish(std::to_string(count)+" physical cards registered in RAM only; no NVS write.");return;
  }
 }
 demoAfterAction("NFC",prior);
}
bool demoStatus(const std::string& line){
 if(!demo)return false;
 if(demo->forwarding)return false;
 // Completed receipts are immutable. Heartbeats can update connection state,
 // but late UID/audio/save/load messages cannot alter or dismiss the receipt.
 if(demo->outcome){
  if(line=="WROOM:READY"){wroomReady=true;readyAt=lv_tick_get();}
  if(line=="NFC:READY"||line=="NFC:OFFLINE")uartStatus=line=="NFC:READY"?"NFC: READY":"NFC: OFFLINE";
  return true;
 }
 if(line=="WROOM:READY"){wroomReady=true;readyAt=lv_tick_get();}
 else if(line=="SD:READY")sdStatus="SD: READY";
 else if(line=="SD:ERROR")sdStatus="SD: ERROR";
 else if(line=="SD:CHECKING")sdStatus="SD: checking...";
 else if(line=="NFC:READY"||line=="NFC:OFFLINE"){
  if(line=="NFC:OFFLINE"&&demo->selected>=0&&approving)demo->offline=true;
  demo->forwarding=true;catan_ui_set_status(line.c_str());demo->forwarding=false;
  demoAfterAction("READER",page);
  if(line=="NFC:OFFLINE"&&demo->selected>=0&&!demo->outcome){
   const auto k=demoKind();
   if(k==DemoKind::Hold||k==DemoKind::RePresent||k==DemoKind::Latency||k==DemoKind::Register3||k==DemoKind::Register4||k==DemoKind::RegisterDuplicate)
    demoFinish("Reader OFFLINE: physical identification/hold demonstration did not complete.");
  }
 }else if(demo->selected>=0&&demo->session){
  unsigned session,id,a,b,c,d;int n=0,offset=0;
  if(sscanf(line.c_str(),"TEST:READY:%8x%n",&session,&n)==1&&n==(int)line.size()&&session==demo->session){demo->ready=true;demo->live="WROOM session ready. Perform the action above.";if(!demo->outcome)refresh();}
  if(sscanf(line.c_str(),"TEST:UID:%8x:%u:%n",&session,&a,&offset)==2&&offset>0&&session==demo->session)demoUid(line.substr(offset),a);
  n=0;if(sscanf(line.c_str(),"TEST:NFC:%8x:%u:%u:%u:%u%n",&session,&a,&b,&c,&d,&n)==5&&n==(int)line.size()&&session==demo->session){
   if(!demo->statsStarted){demo->rawBase=a;demo->emitBase=b;demo->suppressBase=c;demo->missBase=d;demo->statsStarted=true;}
   demo->raw=a-demo->rawBase;demo->emitted=b-demo->emitBase;demo->suppressed=c-demo->suppressBase;demo->misses=d-demo->missBase;
   if(demoKind()==DemoKind::Hold||demoKind()==DemoKind::RePresent){demo->live="Raw card reads: "+std::to_string(demo->raw)+" | emitted: "+std::to_string(demo->emitted)+"\nSuppressed: "+std::to_string(demo->suppressed)+" | no-card responses: "+std::to_string(demo->misses)+"\nCounters since first stats poll. UID: "+demo->uid+" | accepted here: "+std::to_string(demo->uidEvents);}
  }
  n=0;if(sscanf(line.c_str(),"TEST:AUDIO:DUP:%8x:%u%n",&session,&id,&n)==2&&n==(int)line.size()&&session==demo->session){for(auto& e:demo->audio)if(e.id==id){demo->duplicate=true;demo->live="Same SOUND event "+std::to_string(id)+" rejected by production replay guard.";if(demoKind()==DemoKind::SoundReplay)demoFinish(demo->live);}}
  for(auto& e:demo->audio){
   n=0;int cue;
   if(sscanf(line.c_str(),"TEST:AUDIO:DISPATCH:%8x:%u:%d:%u:%u%n",&session,&id,&cue,&a,&b,&n)==5&&n==(int)line.size()&&session==demo->session&&id==e.id){++e.dispatches;demo->live="Sound #"+std::to_string(id)+" "+e.cue+": dispatches "+std::to_string(e.dispatches)+", queue "+std::to_string(a)+" ms. Not acoustic timing.";}
   n=0;if(sscanf(line.c_str(),"TEST:AUDIO:DONE:%8x:%u%n",&session,&id,&n)==2&&n==(int)line.size()&&session==demo->session&&id==e.id){e.done=true;demo->lastAudioAt=lv_tick_get();demo->live="Sound #"+std::to_string(id)+" completed in software. Speaker output requires listening.";}
   n=0;if(sscanf(line.c_str(),"TEST:AUDIO:QUEUE_FULL:%8x:%u%n",&session,&id,&n)==2&&n==(int)line.size()&&session==demo->session&&id==e.id){demo->live="Audio queue full; clip was not dispatched.";if(demo->soundWaiting)demoFinish("Playback rejected - WROOM audio queue full; requested clip was not dispatched.");}
  }
 }
 // Normal untagged UID and any SAVE/LOAD/BOARD responses are consumed here.
 if(demo->soundWaiting&&!demo->audio.empty()&&demo->audio.back().done&&demoKind()!=DemoKind::SoundReplay)
  demoFinish("Playback acknowledged - "+demo->audio.back().cue+" completed in WROOM software. Presenter must verify audibility.");
 if(statusLabel){lv_label_set_text(statusLabel,statusText().c_str());}demoLive();return true;
}
void demoTick(){
 if(!demo||demo->selected<0||demo->outcome)return;
 if(wroomReady&&lv_tick_elaps(readyAt)>4500)wroomReady=false;
 if(lv_tick_elaps(demo->pingAt)>=10000){demoControl("PING");demo->pingAt=lv_tick_get();}
 if(lv_tick_elaps(demo->statsAt)>=1000){demoControl("STATS");demo->statsAt=lv_tick_get();}
 if(!demo->outcome){
  if(approving&&lv_tick_elaps(approvalAt)>=60000){demo->expired=true;sound("ERROR");confirmed=nullptr;approving=false;tradeApproval=0;route();demoAfterAction("TIMEOUT",Page::Confirm);}
  if(demoKind()==DemoKind::Hold&&demo->firstUidAt&&lv_tick_elaps(demo->firstUidAt)>=5000){
   demoFinish(demo->live+"\nFive-second window ended. Continuous physical hold must be observed by TA.");
  }
  if(demoKind()==DemoKind::MissingApproval&&demo->missingAt&&lv_tick_elaps(demo->missingAt)>=10000)demoFinish(tradeApproval==2?"Awaiting player approval - partner approval withheld for 10 seconds; transaction uncommitted.":"Withholding not demonstrated - partner approval was supplied.");
  if(!demo->ready&&lv_tick_elaps(demo->scenarioAt)>15000)demoFinish("No WROOM session acknowledgment; hardware demonstration unavailable.");
  if(page==Page::Gate&&(!wroomReady||uartStatus=="NFC: OFFLINE")&&lv_tick_elaps(demo->scenarioAt)>20000)demoFinish("Reader/MCU unavailable; identification did not complete.");
  if(lv_tick_elaps(demo->scenarioAt)>600000)demoFinish("Scenario timed out after 10 minutes; no completion claimed.");
 }
 if(demo->soundWaiting&&lv_tick_elaps(demo->soundAt)>=15000)
  demoFinish("Awaiting hardware confirmation - "+demo->audio.back().cue+" request sent; no complete playback/replay acknowledgment within 15 seconds. Audibility not verified.");

 demoLive();
}
void demoDiagnostic(){
 const auto k=demoKind();
 if(k==DemoKind::Below300||k==DemoKind::At300){nfc_card_filter_t filter{};const uint8_t uid[]={1,2,3,4};
  bool first=nfc_card_filter_update(&filter,uid,4,100);nfc_card_filter_update(&filter,nullptr,0,200);
  int gap=k==DemoKind::Below300?299:300;bool again=nfc_card_filter_update(&filter,uid,4,200+gap);
  demoFinish("SIMULATED timestamps / real filter: first accepted="+std::to_string(first)+", after "+std::to_string(gap)+" ms accepted="+std::to_string(again)+". No physical scan was injected.");return;
 }
 if(k==DemoKind::ManualTransfer)demoFinish("Unavailable: the full game has no manual-transfer action. No transaction performed.");
 else if(k==DemoKind::TradeInactive)demoFinish("UI/API boundary: trade() always uses the active player as initiator. A trade between two inactive players cannot be submitted. No transaction performed.");
 else if(k==DemoKind::Recovery){
  auto data=checkpoint::encode(g(),keys);Game recovered;checkpoint::Keys recoveredKeys;
  bool decoded=checkpoint::decode(data,recovered,recoveredKeys);auto before=data;
  const auto oldHash=saveHash;const auto oldSaved=savedAt;const bool oldHas=hasSave,oldDirty=dirty;auto oldState=saveState;
  saveHash=digest(data);char ack[64];snprintf(ack,sizeof ack,"SAVE:OK:%08x",(unsigned)saveHash);
  demo->forwarding=true;catan_ui_set_status(ack);catan_ui_set_status(ack);demo->forwarding=false;
  saveHash=oldHash;savedAt=oldSaved;hasSave=oldHas;dirty=oldDirty;saveState=oldState;
  demoFinish("Recovery diagnostic: RAM checkpoint decoded="+std::to_string(decoded)+"; replayed the same SAVE:OK identity twice through the production handler; game unchanged="+std::to_string(before==checkpoint::encode(g(),keys))+". No physical SD restart performed.");
 }
}
#include "demo_receipt_ui.inc"

void demoDecorate(){
 panel(0,5,800,56,DARK);text("TEST / "+std::string(playable_demo::scenarios[demo->selected].title),12,8,620,GOLD,LV_FONT_DEFAULT);
 text(demo->ready?playable_demo::scenarios[demo->selected].instruction:"Starting TEST link: keep cards away until this instruction changes.",12,28,620,CREAM,LV_FONT_DEFAULT);
 button("EXIT TEST",640,8,150,[]{demoFinish("Canceled - presenter exited the scenario before completion.");},true,44);
 auto k=demoKind();
 if(page==Page::Place&&playable_demo::placementDiagnostic(k))button("SUBMIT EXCLUDED SITE",440,349,335,[]{bool ok=g().build(demo->kind,demo->target);if(!ok)sound("ERROR");demoFinish(std::string("Validator diagnostic at ")+(demo->kind==0?"E":"V")+std::to_string(demo->target+1)+": "+(ok?"accepted":g().error));},true,42);
 if(k==DemoKind::RollAgain&&page==Page::Home)button("TRY SECOND ROLL",22,411,340,[]{bool ok=g().roll();if(!ok)sound("ERROR");demoFinish(ok?"Second roll accepted unexpectedly.":"Validator rejected second roll: "+g().error);});
 if(k==DemoKind::RobberSame&&page==Page::Robber)button("SUBMIT CURRENT HEX",440,349,335,[]{bool ok=g().moveRobber(g().robber);if(!ok)sound("ERROR");demoFinish(ok?"Current hex accepted.":"Rejected: "+g().error);},true,42);
 if(k==DemoKind::RobberIneligible&&page==Page::Victim)button("SUBMIT NONADJACENT P3",22,349,390,[]{bool ok=g().steal(2);if(!ok)sound("ERROR");demoFinish(ok?"P3 accepted.":"Rejected: "+g().error);},true,42);
 if(k==DemoKind::InjectFailure&&page==Page::Confirm)button("INJECT OFFLINE (SIMULATED)",22,290,480,[]{auto actualStatus=uartStatus;catan_ui_set_status("NFC:OFFLINE");uartStatus=actualStatus;},true,44);
 if(k==DemoKind::EditApproval&&page==Page::Trade&&demo->canceled)button("INSPECT OLD APPROVAL",22,353,380,[]{if(!demo->edited){message="Change a quantity first.";refresh();return;}demoFinish(std::string("Canceled proposal edited; pending callback=")+(confirmed?"present":"cleared")+", approving="+std::to_string(approving)+". No stale approval executed.");},true,42);
}
void renderCheckoff(){
 chrome();
 if(page==Page::TestMenu){
  header("PLAYABLE TEST");
  for(int c=0;c<5;c++){auto* b=button(playable_demo::categories[c],12+c*158,66,150,[c]{if(testList)demo->scroll[demo->category]=lv_obj_get_scroll_y(testList);demo->category=c;refresh();},true,65);lv_obj_set_style_text_font(lv_obj_get_child(b,0),LV_FONT_DEFAULT,0);}
  testList=lv_obj_create(root);lv_obj_set_pos(testList,16,143);lv_obj_set_size(testList,768,249);lv_obj_set_style_bg_color(testList,lv_color_hex(DARK),0);lv_obj_set_style_pad_all(testList,7,0);
  int row=0;for(int i=0;i<playable_demo::count;i++)if(playable_demo::scenarios[i].category==demo->category){auto& s=playable_demo::scenarios[i];auto* b=button(std::string(s.title)+"  ["+s.ids+"]",0,row++*57,728,[i]{selectDemo(i);},true,50);lv_obj_set_style_text_font(lv_obj_get_child(b,0),LV_FONT_DEFAULT,0);lv_obj_set_parent(b,testList);}
  lv_obj_update_layout(testList);lv_obj_scroll_to_y(testList,demo->scroll[demo->category],LV_ANIM_OFF);
  button("RETURN HOME",20,411,240,[]{closeCheckoff();});text("Prepare -> perform real actions -> inspect receipt -> CLOSE.\nTest fixtures and card drafts stay in RAM. No saves.",280,414,500,MUTED,LV_FONT_DEFAULT);return;
 }
 const auto& s=playable_demo::scenarios[demo->selected];
 if(page==Page::TestOutcome){
  header(demo->heading);
  text("TEST: "+std::string(s.title)+"  |  TIDR "+s.ids,22,65,750,GOLD,LV_FONT_DEFAULT);
  demoScrollText(demo->frozen,22,100,756,292);
  button("CLOSE",590,411,185,[]{demoMenu();});
  text("Result stays here until CLOSE. Scroll for details.",22,422,550,GOLD,LV_FONT_DEFAULT);
  if(!demo->resultAt)demo->resultAt=lv_tick_get();
  return;
 }
 header(s.title);button("EXIT TEST",630,10,155,[]{demoFinish("Canceled - presenter exited the scenario before completion.");},true,40);
 text(s.instruction,22,78,750,GOLD);statusLabel=text(statusText(),22,145,750,MUTED,LV_FONT_DEFAULT);
 testLiveLabel=text(demo->live,22,195,750,CREAM,LV_FONT_DEFAULT);
 const auto k=demoKind();
 if(playable_demo::diagnostic(k))button(k==DemoKind::Below300?"INJECT 299 ms":k==DemoKind::At300?"INJECT 300 ms":"INSPECT DIAGNOSTIC",22,325,550,[]{demoDiagnostic();});
 else if(k>=DemoKind::HearDice){
  const char* cue=k==DemoKind::HearRobber?"ROBBER":k==DemoKind::HearError?"ERROR":k==DemoKind::HearBuild?"BUILD":k==DemoKind::HearTrade?"TRADE":k==DemoKind::HearScan?"SCAN":"DICE";
  button(std::string("PLAY ")+cue,22,325,350,[cue]{demo->soundWaiting=true;demo->soundAt=lv_tick_get();sound(cue);demo->live=std::string(cue)+" cue sent to WROOM; awaiting playback acknowledgment. Listen to the speaker.";refresh();},demo->ready&&!demo->soundWaiting);
  if(k==DemoKind::SoundReplay)button("REPLAY SAME EVENT",390,325,385,[]{if(!demo->lastSound.empty())uart_link_send(demo->lastSound.c_str());},demo->ready);
 }
 button("RESTART SCENARIO",22,411,340,[]{selectDemo(demo->selected);});
}

// Avoid nesting rich TEST previews under the normal renderer's large stack frame.
__attribute__((noinline)) void renderDemoTransaction(){
 chrome();
 if(page==Page::Trade)demoTradePage();
 else if(page==Page::Bank)demoBankPage();
 else {
  demoScrollText(confirmation+"\n\n"+demoPreview(cancelPage),22,70,756,325);
  button("CANCEL",22,411,245,[]{confirmed=nullptr;approving=false;tradeApproval=0;go(cancelPage);});
  button("CONFIRM",450,411,325,[]{auto fn=std::move(confirmed);if(lv_tick_elaps(approvalAt)>=60000){demo->expired=true;approving=false;tradeApproval=0;demoFinish("Approval expired - pending action not committed.");return;}approving=tradeApproval==1;if(fn)fn();});
 }
 demoDecorate();
}
