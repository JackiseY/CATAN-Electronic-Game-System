#pragma once
#include "game_validation.hpp"
#include <type_traits>
#include <memory>
#include <sstream>
#include <iomanip>
namespace checkpoint {
using namespace catan_game;
using Keys=std::array<std::string,4>;
struct Writer {
 std::ostringstream s;
 template<class T> void value(T& v){s<<int(v)<<' ';}
 void key(std::string& v){s<<(v.empty()?"-":v)<<' ';}
 void list(std::vector<int>& v){s<<v.size()<<' '; for(auto x:v)value(x);}
};
struct Reader {
 std::istringstream s;
 explicit Reader(const std::string& data):s(data){}
 template<class T> void value(T& v){int n;if(s>>n){
  if constexpr(std::is_same<T,bool>::value){if(n!=0&&n!=1){s.setstate(std::ios::failbit);return;}}
  v=static_cast<T>(n);
 }}
 void key(std::string& v){s>>v;if(v=="-")v.clear();}
 void list(std::vector<int>& v){int n;if(!(s>>n)||n<0||n>25){s.setstate(std::ios::failbit);return;}v.resize(n);for(auto& x:v)value(x);}
};
template<class A> void fields(A& a,Game& g,Keys& keys){
 for(auto& k:keys)a.key(k);
 for(auto& p:g.p){a.value(p.enabled);a.value(p.knights);
 for(auto* h:{&p.hand,&p.pending,&p.cards,&p.fresh})for(auto& v:*h)a.value(v);}
 for(auto& v:g.bank)a.value(v);
 for(auto& h:g.hexes){a.value(h.res);a.value(h.number);}
 for(auto& v:g.vertices){a.value(v.owner);a.value(v.level);a.value(v.port);}
 for(auto& e:g.edges)a.value(e.owner);
 for(auto& v:g.orderRoll)a.value(v);
 for(auto& v:g.owed)a.value(v);
 a.list(g.order);a.list(g.contenders);a.list(g.deck);
 for(auto& h:g.harbors)a.value(h);
 a.value(g.winner);
 a.value(g.phase);a.value(g.resume);a.value(g.devPlayed);
 for(auto* x:{&g.active,&g.setupStep,&g.setupVertex,&g.turn,&g.robber,&g.d1,&g.d2,&g.freeRoads,&g.longest,&g.army})a.value(*x);
}
// Version 2 adds explicit harbors and terminal victory. Legacy game checkpoints
// are rejected rather than guessed; board JSON and fixed NFC bindings are separate.
inline std::string encode(Game& g,Keys& k){Writer w;w.s<<"CATAN2 ";fields(w,g,k);return w.s.str();}
inline bool decode(const std::string& s,Game& g,Keys& k){
 if(s.size()>4096)return false;
 Reader r(s);std::string version;r.s>>version;if(version!="CATAN2")return false;
 auto storage=std::make_unique<Game>();Game& candidate=*storage;candidate.rng=g.rng;Keys ids{};fields(r,candidate,ids);
 if(r.s.fail())return false;
 r.s>>std::ws;if(!r.s.eof()||!validState(candidate))return false;
 for(int i=0;i<4;i++){
  if(!candidate.p[i].enabled){if(!ids[i].empty())return false;continue;}
  if((ids[i].size()!=8&&ids[i].size()!=14)||ids[i].find_first_not_of("0123456789ABCDEF")!=std::string::npos)return false;
  for(int j=0;j<i;j++)if(ids[j]==ids[i])return false;
 }
 // Only replace caller state once the complete payload has passed validation.
 g=std::move(candidate);k=std::move(ids);return true;
}
}
