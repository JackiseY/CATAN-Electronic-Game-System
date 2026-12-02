#pragma once
#include "checkpoint.hpp"
#include <cstring>
// Physical card labels are provisioned once, independently of each game's seats.
namespace player_registry {
using Keys = checkpoint::Keys;
inline bool validUID(const std::string& uid) {
 return (uid.size()==8 || uid.size()==14) && uid.find_first_not_of("0123456789ABCDEF")==std::string::npos;
}
inline int owner(const Keys& keys,const std::string& uid) {
 if(!validUID(uid))return -1;
 for(int i=0;i<4;++i)if(keys[i]==uid)return i;
 return -1;
}
inline bool valid(const Keys& keys) {
 for(int i=0;i<4;++i){if(!validUID(keys[i]))return false;for(int j=0;j<i;++j)if(keys[i]==keys[j])return false;}
 return true;
}
inline bool assign(Keys& draft,int player,const std::string& uid) {
 if(player<0||player>=4||!validUID(uid))return false;
 int other=owner(draft,uid);if(other>=0&&other!=player)return false;
 draft[player]=uid;return true;
}
inline bool gameMatches(const Keys& registry,const catan_game::Game& game,const Keys& keys) {
 if(!valid(registry))return false;
 for(int i=0;i<4;++i)if(game.p[i].enabled ? keys[i]!=registry[i] : !keys[i].empty())return false;
 return true;
}
// Fixed-size, versioned blob. NVS supplies power-loss recovery and CRC checking.
struct Record { uint32_t version; char uid[4][15]; };
inline bool encode(const Keys& keys,Record& out) {
 if(!valid(keys))return false;
 out={};out.version=1;for(int i=0;i<4;++i)std::memcpy(out.uid[i],keys[i].c_str(),keys[i].size()+1);return true;
}
inline bool decode(const Record& record,Keys& out) {
 if(record.version!=1)return false;
 Keys candidate;
 for(int i=0;i<4;++i){if(!std::memchr(record.uid[i],0,15))return false;candidate[i]=record.uid[i];}
 if(!valid(candidate))return false;
 out=candidate;return true;
}
// These functions touch only S3 internal NVS, never the removable SD card.
bool load(Keys& out,std::string& error);
bool save(const Keys& keys,std::string& error);
}
