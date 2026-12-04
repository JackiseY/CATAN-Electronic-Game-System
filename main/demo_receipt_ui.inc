// Included only in the S3 TEST UI. Normal game privacy and approvals are unchanged.
std::string demoTradeCheck(){
 if(partner<0||partner>=4)return "Choose a partner.";
 auto s=demo_receipt::shortage(g().p[g().active].hand,offer,player(g().active));
 s+=demo_receipt::shortage(g().p[partner].hand,request,player(partner));
 if(!Game::total(offer)||!Game::total(request))s+="Both sides must offer at least one resource.\n";
 for(int r=0;r<5;r++)if(offer[r]&&request[r])s+=std::string(resource[r])+" appears on both sides; invalid trade.\n";
 return s.empty()?"Both players can afford this proposal; approvals still required.":s;
}
std::string demoRate(){
 int rate=g().rate(giveR);std::string s="Exchange ratio "+std::to_string(rate)+":1. ";
 if(rate==4)return s+"Standard bank rate; no qualifying owned harbor.";
 for(size_t v=0;v<g().vertices.size();v++)if(g().vertices[v].owner==g().active&&g().vertices[v].port==(rate==3?-1:giveR))
  return s+player(g().active)+" owns V"+std::to_string(v+1)+(rate==3?" at a generic harbor.":" at the "+std::string(resource[giveR])+" harbor.");
 return s;
}
std::string demoPreview(Page context){
 auto who=player(g().active);std::string s;
 if(context==Page::Trade&&partner>=0){
  s=who+" offers "+demo_receipt::amounts(offer)+" to "+player(partner)+".\n"+player(partner)+" offers "+demo_receipt::amounts(request)+" to "+who+".\n"+demoTradeCheck();
  s+="\nTEST HANDS\n"+who+": "+hand(g().p[g().active].hand)+"\n"+player(partner)+": "+hand(g().p[partner].hand);
 }else if(context==Page::Bank){
  Hand cost{},take{};cost[giveR]=batches*g().rate(giveR);take[takeR]=batches;
  s=demoRate()+"\n"+who+" -> Bank: "+demo_receipt::amounts(cost)+"\nBank -> "+who+": "+demo_receipt::amounts(take)+"\n";
  auto deficit=demo_receipt::shortage(g().p[g().active].hand,cost,who)+demo_receipt::shortage(g().bank,take,"Bank");
  if(giveR==takeR)deficit+="Give and receive resources must differ.\n";
  s+=deficit.empty()?"Resources available; confirmation still required.\n":deficit;
  s+=who+": "+hand(g().p[g().active].hand)+"\nBank: "+hand(g().bank);
 }else if(context==Page::Build||context==Page::Place){
  Hand cost=context==Page::Build?Hand{{0,0,1,1,1}}:buildKind==0?Hand{{1,1,0,0,0}}:buildKind==1?Hand{{1,1,1,1,0}}:Hand{{0,0,0,2,3}};
  if(context==Page::Place&&(g().phase==Phase::Settlement||g().phase==Phase::SetupRoad||g().phase==Phase::FreeRoad))cost={};
  s=who+" pays Bank: "+demo_receipt::amounts(cost)+"\n"+who+" holds: "+hand(g().p[g().active].hand)+"\n";
  auto deficit=demo_receipt::shortage(g().p[g().active].hand,cost,who);s+=deficit.empty()?"Cost affordable; location/piece/card rules still apply.":deficit;
 }else if(context==Page::Discard){int p=g().discardPlayer();if(p>=0)s=player(p)+" -> Bank: "+demo_receipt::amounts(discardAmount)+"\nRequired: "+std::to_string(g().owed[p])+"; selected: "+std::to_string(Game::total(discardAmount))+"\nHeld: "+hand(g().p[p].hand);}
 else if(context==Page::Cards)s=who+" requests "+cardName[devKind]+"; selected resources: "+resource[res1]+", "+resource[res2]+". Ready count "+std::to_string(g().p[g().active].cards[devKind])+"; new count "+std::to_string(g().p[g().active].fresh[devKind])+".";
 else if(context==Page::Robber)s="Requested robber destination H"+std::to_string(hexChoice+1)+"; current H"+std::to_string(g().robber+1)+".";
 return s;
}
std::string demoCompleted(){
 auto& b=*demo->before;const int actor=b.active;
 for(size_t v=0;v<g().vertices.size();v++)if(g().vertices[v].level==2&&b.vertices[v].level==1)
  return "City built - "+player(g().vertices[v].owner)+" upgraded its settlement at intersection V"+std::to_string(v+1)+".";
 if(g().deck.size()<b.deck.size())return "Development card bought - "+player(actor)+" paid the Bank and drew one card.";
 if(demo->rolled&&g().d1+g().d2==7)return "Robber sequence completed - discards, movement and any eligible theft are recorded below.";
 if(demo->rolled)return "Dice resolved - "+std::to_string(g().d1)+" + "+std::to_string(g().d2)+" = "+std::to_string(g().d1+g().d2)+"; actual production recorded below.";
 for(auto& t:demo->receipt->transfers)if(t.reason=="Player trade")return "Trade completed - "+player(actor)+" and "+player(partner)+" exchanged their approved offers.";
 for(auto& t:demo->receipt->transfers)if(t.reason=="Bank trade")return "Bank exchange completed - "+player(actor)+" exchanged at "+std::to_string(b.rate(giveR))+":1.";
 if(g().devPlayed&&!b.devPlayed)return "Development card played - "+player(actor)+" completed "+cardName[devKind]+".";
 if(g().robber!=b.robber)return "Robber moved - H"+std::to_string(b.robber+1)+" to H"+std::to_string(g().robber+1)+(demo->receipt->transfers.empty()?"; no eligible theft.":"; theft recorded below.");
 if(!demo->receipt->steps.empty())return "Placement completed - "+demo->receipt->steps.back();
 return "Scenario ended - inspect the recorded operations below.";
}
std::string demoEvidence(){
 const auto& b=*demo->before;const auto& scenario=playable_demo::scenarios[demo->selected];const auto k=demoKind();
 auto& receipt=*demo->receipt;
 bool rejected=demo->result.find("Rejected")!=std::string::npos||demo->result.find("rejected")!=std::string::npos||(!g().error.empty()&&!demo->canceled);
 bool canceled=demo->result.find("Canceled")!=std::string::npos;
 bool waiting=demo->result.find("Awaiting")!=std::string::npos||demo->result.find("No WROOM")!=std::string::npos;
 bool unavailable=demo->result.find("unavailable")!=std::string::npos||demo->result.find("Unavailable")!=std::string::npos||demo->result.find("OFFLINE")!=std::string::npos||demo->result.find("timed out")!=std::string::npos||demo->expired;
 bool diagnostic=playable_demo::diagnostic(k);
 bool gameScenario=scenario.category<3||(k>=DemoKind::TradeApproval&&k<=DemoKind::ApprovalTimeout);
 demo->heading=rejected?"ACTION REJECTED":canceled?"ACTION CANCELED":waiting?"AWAITING CONFIRMATION":unavailable?"ACTION NOT COMPLETED":diagnostic?"DIAGNOSTIC RESULT":"RECORDED RESULT";
 if(!rejected&&!canceled&&!waiting&&!unavailable&&!diagnostic){auto end=demo->result.find(" - ");if(end!=std::string::npos)demo->heading=demo->result.substr(0,end);}
 std::string s=demo->result+"\n";
 s+="Outcome: "+std::string(rejected?"rejected":canceled?"canceled":waiting?(demo->result.find("player approval")!=std::string::npos?"awaiting player approval":"awaiting hardware confirmation"):unavailable?"not completed":diagnostic?"diagnostic only":"completed")+"\n";
 if(rejected)s+=demoRejectedCase(k)||playable_demo::placementDiagnostic(k)||k==DemoKind::RobberSame||k==DemoKind::RobberIneligible||k==DemoKind::RollAgain||k==DemoKind::RegisterDuplicate||k==DemoKind::UnknownCard?"Rejection is the intended behavior of this test.\n":"Unexpected rejection; inspect the reason.\n";
 if(gameScenario)s+="Acting player: "+player(b.active)+"\n";
 s+="\nEXCHANGES (committed order)\n"+receipt.exchanges();
 if(!demo->requestText.empty())s+="\nREQUEST / PRE-ACTION CHECK\n"+demo->requestText+"\n";
 if(!receipt.steps.empty()){s+="\nACTION DETAILS\n";for(auto& step:receipt.steps)s+=step+"\n";}
 bool bank=false;for(auto& t:receipt.transfers)bank|=t.from<0||t.to<0;
 if(gameScenario){
  s+="\n"+demo_receipt::balances(b,g(),bank||scenario.category==0);
  for(int p=0;p<4;p++)if(b.roads(p)!=g().roads(p)||b.pieces(p,1)!=g().pieces(p,1)||b.pieces(p,2)!=g().pieces(p,2))
   s+="\n"+player(p)+" pieces remaining: roads "+std::to_string(15-b.roads(p))+" -> "+std::to_string(15-g().roads(p))+", settlements "+std::to_string(5-b.pieces(p,1))+" -> "+std::to_string(5-g().pieces(p,1))+", cities "+std::to_string(4-b.pieces(p,2))+" -> "+std::to_string(4-g().pieces(p,2))+"\n";
  if(receipt.commits==0)s+="\nNo game-state change committed: resources, pieces and development deck unchanged.\n";
  s+="\nTransfer ledger matches balances: "+std::string(receipt.reconciles(b,g())?"yes":"NO - receipt incomplete")+"\nResource conservation: "+(g().conserved()?"yes":"NO")+"\n";
  s+="Committed state-changing steps: "+std::to_string(receipt.commits)+". Result view accepts CLOSE only; further taps/scans cannot charge again.\n";
 }
 if(k==DemoKind::Register3||k==DemoKind::Register4||k==DemoKind::RegisterDuplicate)for(int p=0;p<4;p++)s+=player(p)+": "+(cardDraft[p].empty()?"unbound":cardDraft[p])+" (temporary RAM)\n";
 if(!demo->uid.empty())s+="\nDetected full UID: "+demo->uid+"\nRecognized identity: "+(player_registry::owner(cardKeys,demo->uid)>=0?player(player_registry::owner(cardKeys,demo->uid)):"unregistered")+"\nAccepted tagged scan events: "+std::to_string(demo->uidEvents)+"\n";
 if(!demo->audio.empty()){
  s+="\nAUDIO AT RECEIPT CAPTURE\n";
  for(auto& e:demo->audio)s+=e.cue+" #"+std::to_string(e.id)+": request sent; dispatch acknowledgments "+std::to_string(e.dispatches)+(e.done?"; playback completion acknowledged":"; playback completion unconfirmed")+"\n";
  if(demo->duplicate)s+="Identical sound event rejected by WROOM replay guard.\n";
  s+="Software acknowledgment does not prove speaker audibility. Presenter must listen. Later feedback does not rewrite this receipt.\n";
 }
 if(k==DemoKind::Recovery)s+="SD: no physical save requested, no write verified, no read-back verified. This is a RAM/replayed-ACK diagnostic only.\n";
 return s;
}
lv_obj_t* demoScrollText(const std::string& content,int x,int y,int w,int h){
 auto* box=lv_obj_create(root);lv_obj_set_pos(box,x,y);lv_obj_set_size(box,w,h);lv_obj_set_style_bg_color(box,lv_color_hex(DARK),0);lv_obj_set_style_pad_all(box,12,0);
 lv_obj_set_scroll_dir(box,LV_DIR_VER);
 auto* l=lv_label_create(box);lv_obj_set_width(l,w-36);lv_label_set_text(l,content.c_str());lv_obj_set_style_text_color(l,lv_color_hex(CREAM),0);lv_obj_set_style_text_font(l,font(),0);lv_obj_set_style_text_line_space(l,5,0);
 return box;
}
void demoTradePage(){
 if(tradeApproval==2){
  demoScrollText(player(partner)+" reviews proposal\n"+demoPreview(Page::Trade),22,70,756,325);
  button("REJECT",22,411,240,[]{approving=false;tradeApproval=0;gate(g().active,Page::Home);});
  button("APPROVE TRADE",450,411,325,[]{if(!approving||lv_tick_elaps(approvalAt)>=60000){demo->expired=true;approving=false;tradeApproval=0;demoFinish("Approval expired - no trade committed.");return;}approving=false;if(g().trade(partner,offer,request)){sound("TRADE");tradeApproval=0;gate(g().active,Page::Home);}else error();});return;
 }
 text(player(g().active)+" offers / "+player(partner)+" returns",22,65,460,GOLD);
 std::vector<int> ids;std::vector<std::string> names;for(int i=0;i<4;i++)if(i!=g().active&&g().p[i].enabled){ids.push_back(i);names.push_back(player(i));}
 dropdown(names,std::find(ids.begin(),ids.end(),partner)-ids.begin(),530,61,245,[ids](int i){partner=ids[i];request={};refresh();});
 text("Resource",22,112,110,GOLD,LV_FONT_DEFAULT);text("Your held / give",145,112,245,GOLD,LV_FONT_DEFAULT);text("Partner held / give",430,112,330,GOLD,LV_FONT_DEFAULT);
 for(int r=0;r<5;r++){
  int y=138+r*40;
  text(resource[r],22,y+8,110);text(std::to_string(g().p[g().active].hand[r])+" / "+std::to_string(offer[r]),145,y+8,110);
  button("-",260,y,50,[r]{offer[r]=std::max(0,offer[r]-1);refresh();},true,36);
  button("+",320,y,50,[r]{offer[r]=std::min(19,offer[r]+1);refresh();},true,36);
  text(std::to_string(g().p[partner].hand[r])+" / "+std::to_string(request[r]),430,y+8,110);
  button("-",570,y,50,[r]{request[r]=std::max(0,request[r]-1);refresh();},true,36);
  button("+",630,y,50,[r]{request[r]=std::min(19,request[r]+1);refresh();},true,36);
 }
 demoScrollText(demoTradeCheck(),22,344,756,55);
 back();button("REVIEW & APPROVE",450,411,325,[]{tradeReview();});
}
void demoBankPage(){
 std::vector<std::string> opts(resource,resource+5);
 dropdown(opts,giveR,22,70,330,[](int i){giveR=i;refresh();});dropdown(opts,takeR,425,70,350,[](int i){takeR=i;refresh();});
 demoScrollText(demoPreview(Page::Bank),22,124,756,210);
 text("Receive batches: "+std::to_string(batches),22,354,330,GOLD);
 button("-",425,345,95,[]{batches=std::max(1,batches-1);refresh();},true,45);button("+",545,345,95,[]{batches=std::min(19,batches+1);refresh();},true,45);
 back();button("CONFIRM EXCHANGE",435,411,340,[]{confirm("Confirm bank / harbor exchange?",[]{if(g().bankTrade(giveR,takeR,batches)){sound("TRADE");go(Page::Home);}else error();},Page::Bank);});
}
