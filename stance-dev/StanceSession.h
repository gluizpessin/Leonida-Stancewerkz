#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <set>
#include <vector>

namespace stance {
using Id = uint32_t;
enum class Axis { Front, Rear, Both };
enum class Control { Height, Camber, Spacing, Offset, Width, Diameter };
// Width is deliberately a single wheel-assembly slot, never an independent tire-only stretch.
// These are verified catalog categories, not continuous floating-point geometry offsets.
struct Slot { Control control; Axis axis; Id id; };
inline constexpr Slot slots[] = {
 {Control::Height,Axis::Front,0x5dabd1fe},{Control::Height,Axis::Rear,0xd2ba6a19},{Control::Height,Axis::Both,0xe6de018f},
 {Control::Camber,Axis::Front,0xf75a745a},{Control::Camber,Axis::Rear,0x96c92330},{Control::Camber,Axis::Both,0x22102152},
 {Control::Spacing,Axis::Front,0x45331854},{Control::Spacing,Axis::Rear,0x7c20a488},{Control::Spacing,Axis::Both,0x2709d15c},
 {Control::Offset,Axis::Front,0x53c722e4},{Control::Offset,Axis::Rear,0x3db98196},{Control::Offset,Axis::Both,0x6132676b},
 {Control::Width,Axis::Front,0x5b3d6626},{Control::Width,Axis::Rear,0x3e67c803},{Control::Width,Axis::Both,0xaff34718},
 {Control::Diameter,Axis::Front,0xc603838c},{Control::Diameter,Axis::Rear,0x8cbb1281},{Control::Diameter,Axis::Both,0x39d5e253}
};
inline const Slot* findSlot(Id id) {
 for (const auto& slot: slots) if(slot.id==id) return &slot;
 return nullptr;
}
struct Vehicle {uint64_t a=0,b=0; bool valid()const{return a&&b;} };
inline bool operator==(Vehicle a,Vehicle b){return a.a==b.a&&a.b==b.b;}
using Parts=std::set<Id>;
struct Backend {
 virtual ~Backend()=default;
 virtual Vehicle current()=0;
 virtual bool read(Vehicle,Parts&)=0;
 virtual Id category(Id)=0;
 virtual bool compatible(Vehicle,Id,Id)=0;
 // Must wait for the engine to settle, then return an observed snapshot. A bool from the add native alone is not proof.
 virtual bool add(Vehicle,Id)=0;
 virtual bool remove(Vehicle,Id)=0;
};
enum class Result { Ok, InvalidSession, UnknownSlot, Incompatible, Conflict, Rejected, Unverified, RollbackFailed };
class Session {
 Backend& api;
 Vehicle car{};
 Parts initial, expected;
 bool active=false, poisoned=false;
 bool valid(){return active&&!poisoned&&car==api.current();}
 bool fresh(){Parts now;return valid()&&api.read(car,now)&&now==expected;}
 // Only restore known changes to a single slot. Never repair bodywork or mutate unknown parts.
 Result restore(const Parts& before,const Parts& observed,Id slot) {
   if (!(car==api.current())) {poisoned=true;return Result::RollbackFailed;}
   for(Id p:observed)if(!before.count(p)&&api.category(p)!=slot){poisoned=true;return Result::RollbackFailed;}
   for(Id p:before)if(!observed.count(p)&&api.category(p)!=slot){poisoned=true;return Result::RollbackFailed;}
   bool ok=true;
   for(Id p:observed)if(!before.count(p))ok=api.remove(car,p)&&ok;
   for(Id p:before)if(!observed.count(p))ok=api.add(car,p)&&ok;
   Parts check;if(!ok||!api.read(car,check)||check!=before){poisoned=true;return Result::RollbackFailed;}
   expected=before;return Result::Rejected;
 }
public:
 explicit Session(Backend& b):api(b){}
 bool capture(){
   if(active)return false;car=api.current();initial.clear();expected.clear();poisoned=false;
   if(!car.valid()||!api.read(car,initial))return false;
   expected=initial;active=true;return true;
 }
 bool needsAttention()const{return poisoned;}
 bool hasSession()const{return active;}
 Result select(Id slot,Id part) {
   const auto* s=findSlot(slot);
   if(!s)return Result::UnknownSlot;
   if(!fresh())return Result::InvalidSession;
   if(!part||api.category(part)!=slot||!api.compatible(car,slot,part))return Result::Incompatible;
   // A combined-axle part and a single-axle part may target overlapping underlying attributes.
   // Refuse this combination until independent per-axle decomposition is verified.
   for(Id p:expected){const auto* existing=findSlot(api.category(p));if(existing&&existing->control==s->control&&existing->axis!=s->axis&&(existing->axis==Axis::Both||s->axis==Axis::Both))return Result::Conflict;}
   if(expected.count(part))return Result::Ok;
   Parts before=expected,after;
   bool call=api.add(car,part);
   if(!(car==api.current())||!api.read(car,after)){poisoned=true;return Result::Unverified;}
   Parts want=before;
   for(auto it=want.begin();it!=want.end();)if(api.category(*it)==slot)it=want.erase(it);else ++it;
   want.insert(part);
   if(call&&after==want){expected=after;return Result::Ok;}
   return restore(before,after,slot);
 }
 Result reset(Id slot) {
   if(!findSlot(slot))return Result::UnknownSlot;
   if(!fresh())return Result::InvalidSession;
   Parts before=expected,after;
   Parts want=before;
   for(auto it=want.begin();it!=want.end();)if(api.category(*it)==slot)it=want.erase(it);else ++it;
   for(Id p:initial)if(api.category(p)==slot)want.insert(p);
   if(want==before)return Result::Ok;
   bool ok=true;
   for(Id p:before)if(!want.count(p)){if(!valid()){poisoned=true;return Result::Unverified;}ok=api.remove(car,p)&&ok;}
   for(Id p:want)if(!before.count(p)){if(!valid()){poisoned=true;return Result::Unverified;}ok=api.add(car,p)&&ok;}
   if(!valid()||!api.read(car,after)){poisoned=true;return Result::Unverified;}
   if(ok&&after==want){expected=after;return Result::Ok;}
   return restore(before,after,slot);
 }
 Result cancel(){
   if(!fresh())return Result::InvalidSession;
   for(const auto& s:slots){auto result=reset(s.id);if(result!=Result::Ok)return result;}
   if(expected!=initial){poisoned=true;return Result::RollbackFailed;}
   active=false;return Result::Ok;
 }
 // Commit means leave confirmed native parts installed. Actual save/reload persistence must be tested separately.
 Result commit(){if(!fresh())return Result::InvalidSession;active=false;return Result::Ok;}
};
}
