#include "StanceSession.h"
#include <cassert>
#include <map>
#include <iostream>
using namespace stance;
constexpr Id FC=0xf75a745a,RC=0x96c92330,BC=0x22102152,FW=0x5b3d6626,RW=0x3e67c803;
struct Fake:Backend{
 Vehicle v{1,2}; Parts p={1,10,20,30,40}; std::map<Id,Id> cats={{1,999},{10,FC},{11,FC},{12,FC},{13,FC},{20,RC},{21,RC},{30,FW},{31,FW},{40,RW},{41,RW},{50,BC}};
 bool reject=false,alterOther=false,failRead=false,readFailAfterAdd=false,changeCar=false,lie=false;
 int adds=0,removes=0;
 Vehicle current()override{return v;}
 bool read(Vehicle car,Parts& out)override{if(failRead||!(car==v))return false;out=p;return true;}
 Id category(Id id)override {return cats.count(id)?cats[id]:0;}
 bool compatible(Vehicle car,Id slot,Id id)override{return car==v&&category(id)==slot&&id!=13;}
 bool add(Vehicle car,Id id)override{++adds;if(!(car==v)||reject)return false;if(lie)return true;Id s=category(id);for(auto it=p.begin();it!=p.end();)if(category(*it)==s)it=p.erase(it);else ++it;p.insert(id);if(alterOther)p.erase(1);if(readFailAfterAdd)failRead=true;if(changeCar)v={9,9};return true;}
 bool remove(Vehicle car,Id id)override{++removes;if(!(car==v))return false;return p.erase(id)!=0;}
};
int main(){
 {Fake b;Session s(b);assert(s.capture());assert(!s.capture());assert(s.select(FC,11)==Result::Ok);assert(b.p.count(20));assert(s.select(RC,21)==Result::Ok);assert(b.p.count(11));assert(s.select(FW,31)==Result::Ok);assert(b.p.count(40));assert(s.select(RW,41)==Result::Ok);assert(b.p.count(31));assert(s.cancel()==Result::Ok);assert((b.p==Parts{1,10,20,30,40}));}
 {Fake b;Session s(b);assert(s.capture());assert(s.select(FC,13)==Result::Incompatible);assert(s.select(FC,21)==Result::Incompatible);assert(s.select(123,1)==Result::UnknownSlot);assert(s.select(BC,50)==Result::Conflict);assert(b.adds==0);}
 {Fake b;Session s(b);assert(s.capture());b.lie=true;assert(s.select(FC,11)==Result::Rejected);assert(b.p.count(10));assert(!s.needsAttention());}
 {Fake b;Session s(b);assert(s.capture());b.alterOther=true;assert(s.select(FC,11)==Result::RollbackFailed);assert(s.needsAttention());assert(b.removes==0);}
 {Fake b;Session s(b);assert(s.capture());b.readFailAfterAdd=true;assert(s.select(FC,11)==Result::Unverified);assert(s.needsAttention());}
 {Fake b;Session s(b);assert(s.capture());b.changeCar=true;assert(s.select(FC,11)==Result::Unverified);assert(b.removes==0);}
 {Fake b;Session s(b);assert(s.capture());b.p.insert(55);assert(s.select(FC,11)==Result::InvalidSession);assert(b.adds==0);}
 {Fake b;Session s(b);assert(s.capture());assert(s.select(FC,11)==Result::Ok);assert(s.commit()==Result::Ok);assert(b.p.count(11));assert(!s.hasSession());}
 std::cout<<"PASS: independent axles and width; cancel/reset; invalid slots; incompatibility; combined-axle conflict; false native success; unexpected mutation; stale vehicle; unreadable native result; commit.\n";
}
