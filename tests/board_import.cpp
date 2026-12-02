#include "../main/board_import.hpp"
#include "../main/checkpoint.hpp"
#include <cassert>
#include <iostream>
#include <fstream>
#include <iterator>
extern "C" {
#include "../wroom_firmware/main/board_config.h"
}
int main(int argc,char** argv){
 using namespace board_import;Board b;
 const uint8_t cells[]={0x15,0x22,0x36,0x03,0x48,0x1a,0x29,0x3c,0x0b,0x50,0x44,0x18,0x2a,0x39,0x04,0x45,0x16,0x23,0x3b};
 std::copy(cells,cells+19,b.cells.begin());b.robber=0;b.slot=2;b.generation=3;b.request=42;
 assert(valid(b));catan_game::Game g(1);assert(apply(g,b));assert(g.robber==0&&g.hexes[0].number==5);
 assert(g.hexes[9].res==-1);for(auto&v:g.vertices)assert(v.port==-2);
 // Exercise the actual WROOM JSON parser and S3 importer together, not just
 // two copies of a numeric lookup. Check every terrain's human-readable meaning.
 assert(argc==2);std::ifstream input(argv[1]);assert(input);
 std::string json((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
 board_config_t parsed{};assert(board_config_parse(json.data(),json.size(),&parsed));
 Board fromJSON;std::copy(parsed.cells,parsed.cells+19,fromJSON.cells.begin());fromJSON.robber=parsed.robber;
 catan_game::Game semantic(1);assert(apply(semantic,fromJSON));
 struct Expected {int tile;const char* terrain;const char* resource;};
 const Expected expected[]={{0,"Forest","Lumber"},{1,"Pasture","Wool"},
  {2,"Fields","Grain"},{3,"Hills","Brick"},{4,"Mountains","Ore"},{9,"Desert",nullptr}};
 for(const auto& e:expected){
  int res=semantic.hexes[e.tile].res;
  assert(std::string(catan_game::terrainName(res))==e.terrain);
  if(e.resource){assert(res>=0&&res<5);assert(std::string(catan_game::resource[res])==e.resource);}
  else assert(res==-1);
 }
 assert(fromJSON.cells==b.cells&&semantic.robber==0);
 // Imported token and Robber values drive the existing resource distribution.
 int vertex=g.hexes[0].v[0];g.vertices[vertex].owner=0;g.vertices[vertex].level=1;
 g.produce(5);assert(g.p[0].hand[1]==0);g.robber=9;g.produce(5);assert(g.p[0].hand[1]==1);
 g.vertices[vertex].owner=-1;g.vertices[vertex].level=0;
 // Return the synthetic production grant before restoring an empty lobby.
 g.bank[1]+=g.p[0].hand[1];g.p[0].hand.fill(0);g.p[0].pending.fill(0);
 for(int i=0;i<19;++i)assert(g.hexes[i].number==(b.cells[i]&15));
 char text[120];int n=snprintf(text,sizeof(text),"BOARDV1:2:0000002a:00000003:0:");
 for(auto c:b.cells){snprintf(text+n,3,"%02X",c);n+=2;}
 uint32_t h=hash(text);snprintf(text+n,sizeof(text)-n,":%08x",h);Board decoded;
 assert(decode(text,decoded)&&decoded.robber==0&&decoded.cells==b.cells);
 std::string corrupt=text;corrupt[30]^=1;assert(!decode(corrupt,decoded));
 assert(!decode(std::string(text)+"junk",decoded));
 // Existing game checkpoints must preserve the imported board and Robber.
 checkpoint::Keys keys{}, restoredKeys{};catan_game::Game restored(2);
 auto encoded=checkpoint::encode(g,keys);assert(checkpoint::decode(encoded,restored,restoredKeys));
 assert(restored.robber==g.robber);
 for(int i=0;i<19;++i){assert(restored.hexes[i].res==g.hexes[i].res);assert(restored.hexes[i].number==g.hexes[i].number);}
 for(auto&v:restored.vertices)assert(v.port==-2);
 g.phase=catan_game::Phase::Actions;assert(!apply(g,b));
 b.cells[0]=0x05;assert(!valid(b));
 std::cout<<"UART board mapping and game import checks passed\n";
}
