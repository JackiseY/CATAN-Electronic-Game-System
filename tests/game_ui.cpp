// Exercise real LVGL widgets and production UI callbacks; UART and NVS are
// deterministic fakes. This executable never opens a serial port or real NVS.
#include <cassert>
#include <iostream>
#include <fstream>
#include <cstdlib>
#include "../main/catan_ui.cpp"
std::vector<std::string> sent;
extern "C" void uart_link_send(const char* line){sent.push_back(line);}
namespace player_registry {
bool load(Keys& out,std::string&){out={"01020304","11121314","21222324","31323334"};return true;}
bool save(const Keys&,std::string&){return true;}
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
void click(const std::string& label){pump();auto* obj=findButton(root,label);assert(obj&&!lv_obj_has_state(obj,LV_STATE_DISABLED));lv_obj_send_event(obj,LV_EVENT_CLICKED,nullptr);pump();}
void activeGame(){
 game=std::make_unique<Game>(123);for(int i=0;i<3;i++){g().p[i].enabled=true;keys[i]=cardKeys[i];}keys[3].clear();
 assert(g().start());g().orderRoll={{12,4,5,0}};assert(g().finishOrder());
 for(int n=0;n<6;n++){int v=0;while(!g().settlementLegal(v,true))v++;assert(g().build(1,v));int e=0;while(!g().roadLegal(e,true))e++;assert(g().build(0,e));}
 assert(g().acknowledge());started=true;boardLoaded=true;dirty=false;lastImage.clear();viewer=0;verifiedTurn=g().turn;
 wroomReady=true;readyAt=lv_tick_get();sdStatus="SD: READY";go(Page::Home);pump();sent.clear();
}
void ack(const char* type,unsigned hash){char line[80];snprintf(line,sizeof line,"SAVE:%s:%08x",type,hash);catan_ui_set_status(line);pump();}
int main(){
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
 assert(page==Page::Gate&&authWho==0);catan_ui_set_status("UID:21222324");pump();assert(page==Page::Gate);
 catan_ui_set_status("UID:01020304");pump();assert(page==Page::Robber);int old=g().robber;
 click("CONFIRM ROBBER");assert(page==Page::Confirm&&g().robber==old);click("CONFIRM");assert(g().robber!=old);
 // Exit confirmation neither saves nor abandons a game until a choice is made.
 activeGame();click("EXIT");assert(page==Page::Exit&&started&&sent.empty());capture("exit");click("CANCEL");assert(page==Page::Home&&started);
 sent.clear();click("EXIT");click("EXIT WITHOUT SAVING");assert(page==Page::Welcome&&!started&&sent.empty());
 activeGame();click("EXIT");click("SAVE & EXIT");assert(page==Page::Exit&&exitSavePending&&started);
 unsigned hash=saveHash;ack("OK",hash^1);assert(page==Page::Exit);ack("ERR",hash);assert(page==Page::Exit&&!exitSavePending&&started);
 click("SAVE & EXIT");hash=saveHash;auto payload=lastImage;ack("OK",hash);assert(page==Page::Welcome&&!started&&!dirty);
 // Main menu Resume restores that exact checkpoint and requires the correct card.
 click("RESUME SAVED GAME");char header[80];snprintf(header,sizeof header,"LOAD:BEGIN:%08x",digest(payload));catan_ui_set_status(header);
 for(size_t i=0;i<payload.size();i+=80)catan_ui_set_status(("LOAD:DATA:"+payload.substr(i,80)).c_str());
 catan_ui_set_status("LOAD:END");pump();assert(started&&page==Page::Gate&&authWho==0);
 catan_ui_set_status("UID:01020304");pump();assert(page==Page::Home);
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
 std::cout<<"LVGL UI: harbor setup, robber card gate, exit/cancel/save failure/timeout/ack and Resume passed\n";
}
