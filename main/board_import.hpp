#pragma once
#include "catan_game.hpp"
#include <array>
#include <cstdio>
#include <cstring>
namespace board_import {
inline uint32_t hash(const std::string& s){uint32_t h=2166136261u;for(unsigned char c:s)h=(h^c)*16777619u;return h;}
struct Board {std::array<uint8_t,19> cells{}; unsigned robber=0,slot=0,request=0,generation=0;};
inline bool valid(const Board& b){
 if(b.robber>=19)return false;
 int terrain[6]={},numbers[13]={};const int expected[6]={3,4,4,4,3,1};
 for(auto c:b.cells){unsigned t=c>>4,n=c&15;if(t>5||(t==5?n!=0:(n<2||n>12||n==7)))return false;++terrain[t];++numbers[n];}
 for(int i=0;i<6;++i)if(terrain[i]!=expected[i])return false;
 for(int i=2;i<=12;++i)if(i!=7&&numbers[i]!=((i==2||i==12)?1:2))return false;
 return true;
}
// Decode only a complete checksummed response. Selection/request matching is
// checked by the UI before replacing a preview, never during an active game.
inline bool decode(const std::string& line,Board& out){
 Board b;char hex[39]={};unsigned checksum;int used=0;
 if(std::sscanf(line.c_str(),"BOARDV1:%u:%8x:%8x:%u:%38[0123456789ABCDEF]:%8x%n",&b.slot,&b.request,&b.generation,&b.robber,hex,&checksum,&used)!=6 || used!=(int)line.size() || std::strlen(hex)!=38 || b.slot>=3 || !b.generation)return false;
 auto colon=line.rfind(':');if(colon==std::string::npos||hash(line.substr(0,colon))!=checksum)return false;
 for(int i=0;i<19;++i){unsigned c;if(std::sscanf(hex+i*2,"%2x",&c)!=1)return false;b.cells[i]=c;}
 if(!valid(b))return false;
 out=b;return true;
}
inline bool apply(catan_game::Game& game,const Board& b){
 if(game.phase!=catan_game::Phase::Registration||!valid(b))return false;
 for(const auto& v:game.vertices)if(v.owner>=0)return false;
 for(const auto& e:game.edges)if(e.owner>=0)return false;
 for(int i=0;i<19;++i){unsigned t=b.cells[i]>>4;game.hexes[i].res=t==5?-1:t;game.hexes[i].number=b.cells[i]&15;}
 game.robber=b.robber;
 // Phone JSON stays unchanged; configure physical harbors on the S3 before play.
 game.clearHarbors();
 return true;
}
}
