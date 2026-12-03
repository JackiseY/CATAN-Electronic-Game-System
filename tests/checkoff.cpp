#include "../main/checkoff.hpp"
#include <cassert>
#include <iostream>
int main(){
 for(int i=0;i<checkoff::count;i++){
  auto r=checkoff::run(i,123456);std::cout<<i<<" "<<checkoff::scenarios[i].title<<" "<<checkoff::label(r.status())<<"\n";
  for(auto& c:r.checks)if(c.status==checkoff::Status::Fail)std::cout<<"  "<<c.name<<": "<<c.observed<<"\n";
  if(i==15||i==16)assert(r.status()==checkoff::Status::Fail);
  else if(i==3||i==13||i==14||i==17)assert(r.status()==checkoff::Status::NeedsHardware);
  else assert(r.status()==checkoff::Status::Pass);
 }
 checkoff::Result bounded;bounded.ran=true;
 for(int i=0;i<1000;i++)bounded.expect(true,"repeat");
 assert(bounded.checks.size()==128&&bounded.status()==checkoff::Status::Fail);
}
