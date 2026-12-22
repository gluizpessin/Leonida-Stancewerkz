#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <string.h>
#include "stance-dev/StanceOrder.h"
extern "C" {
__declspec(dllimport) void scriptRegister(HMODULE,void(*)());
__declspec(dllimport) void scriptUnregister(HMODULE);
__declspec(dllimport) void scriptWait(DWORD);
__declspec(dllimport) uint32_t getGameVersion();
__declspec(dllimport) void* getGameBase();
__declspec(dllimport) void logLine(const char*);
}
namespace {
using U=uint32_t;using P=uintptr_t;using B=unsigned char;
constexpr U stance[]={0x22102152,0xf75a745a,0x96c92330,0x2709d15c,0x45331854,0x7c20a488,0x6132676b,0x53c722e4,0x3db98196,0xe6de018f,0x5dabd1fe,0xd2ba6a19};
constexpr const char* labels[]={"camber","front camber","rear camber","spacing","front spacing","rear spacing","offset","front offset","rear offset","suspension","front suspension","rear suspension"};
constexpr size_t nslots=sizeof(stance)/sizeof(*stance);
struct List { U capacity,count; P ptr; };
struct Change {P address;List old;P replacement;U newCount;};
std::vector<Change> changes;
std::vector<U> stock[nslots];
P base=0,kitStore=0;
bool read(P p,void* out,size_t n){
 if(p<0x10000||p>0x00007fffffffffffULL||!n)return false;
 SIZE_T got=0;return ReadProcessMemory(GetCurrentProcess(),(void*)p,out,n,&got)&&got==n;
}
template<class T>bool get(P p,T& value){return read(p,&value,sizeof(value));}
bool writable(P p,size_t n){
 MEMORY_BASIC_INFORMATION m{};if(!VirtualQuery((void*)p,&m,sizeof(m))||m.State!=MEM_COMMIT||(m.Protect&PAGE_GUARD))return false;
 DWORD x=m.Protect&0xff;
 return p+n<=(P)m.BaseAddress+m.RegionSize&&(x==PAGE_READWRITE||x==PAGE_EXECUTE_READWRITE||x==PAGE_WRITECOPY||x==PAGE_EXECUTE_WRITECOPY);
}
int index(U h){for(size_t i=0;i<nslots;i++)if(stance[i]==h)return (int)i;return -1;}
bool list(P p,List& v,U max){return get(p,v)&&v.count<=v.capacity&&v.capacity<=max&&(!v.count||v.ptr);}
bool getHashes(P p,std::vector<U>& out,U max){
 List v{};if(!list(p,v,max))return false;out.resize(v.count);
 return !v.count||read(v.ptr,out.data(),size_t(v.count)*4);
}
bool getPtrs(P p,std::vector<P>& out,U max){
 List v{};if(!list(p,v,max))return false;out.resize(v.count);
 return !v.count||read(v.ptr,out.data(),size_t(v.count)*8);
}
using Alloc=void*(*)(U,size_t);
void* allocate(size_t bytes){
 // Use the same engine allocator used by original mod collector.
 auto f=(Alloc)(base+0x4d9c140);
 __try{return f(4,bytes);}__except(EXCEPTION_EXECUTE_HANDLER){return nullptr;}
}
bool patch(P a,U mask){
 List old{};std::vector<U> data;
 if(!writable(a,sizeof(List))||!list(a,old,10000)||!getHashes(a,data,10000)||!old.count)return false;
 std::unordered_set<U> seen(data.begin(),data.end());
 for(size_t i=0;i<nslots;i++)if(mask&(1u<<i))for(U item:stock[i])if(seen.insert(item).second)data.push_back(item);
 bool reordered=stance_order::sort(data);
 if((data.size()==old.count&&!reordered)||data.size()>4096)return false;
 P mem=(P)allocate(data.size()*4);
 if(!mem||!writable(mem,data.size()*4))return false;
 memcpy((void*)mem,data.data(),data.size()*4);
 List check{};if(!get(a,check)||memcmp(&check,&old,sizeof(old)))return false;
 // Old readers can keep using the old allocation; the new allocation contains its entire prefix.
 changes.push_back({a,old,mem,(U)data.size()});
 auto* live=(List*)a;
 InterlockedExchangePointer((void* volatile*)&live->ptr,(void*)mem);
 InterlockedExchange((volatile LONG*)&live->capacity,(LONG)data.size());
 InterlockedExchange((volatile LONG*)&live->count,(LONG)data.size());
 return true;
}
void restore(){
 P store=0;if(!base||!get(base+0xa922f20,store)||store!=kitStore)return;
 for(auto it=changes.rbegin();it!=changes.rend();++it){
  List cur{};if(!writable(it->address,sizeof(List))||!get(it->address,cur)||cur.ptr!=it->replacement||cur.count!=it->newCount)continue;
  auto* p=(List*)it->address;
  InterlockedExchange((volatile LONG*)&p->count,it->old.count);
  InterlockedExchange((volatile LONG*)&p->capacity,it->old.capacity);
  InterlockedExchangePointer((void* volatile*)&p->ptr,(void*)it->old.ptr);
  // Deliberately retain old/new game-heap allocations until process exit, in case a reader holds them.
 }
 changes.clear();
}
void run(){
 for(int tries=0;tries<200&&!base;tries++){base=(P)getGameBase();if(!base)scriptWait(50);}
 if(!base||getGameVersion()!=0x6AF783D4){logLine("GarageNativeStance: unsupported build");return;}
 // Only activate after the live item and kit stores exist, before the garage is entered.
 P db=0,arena=0,itemOffsets=0,kitOffsets=0;U n=0,kits=0;
 for(int i=0;i<60;i++){
  if(get(base+0xab83eb8,db)&&db&&get(base+0xab83ec0,arena)&&arena&&
   get(base+0xa922f20,kitStore)&&kitStore&&get(db+0x14,n)&&n>1000&&n<100000&&
   get(db+0x18,itemOffsets)&&itemOffsets&&get(kitStore+0x14,kits)&&kits&&kits<10000&&get(kitStore+0x18,kitOffsets)&&kitOffsets)break;
  scriptWait(250);
 }
 if(!db||!arena||!kitStore||!itemOffsets||!kitOffsets||n<1000||n>100000||!kits||kits>10000){logLine("GarageNativeStance: catalog/kit stores unavailable");return;}
 char msg[150];snprintf(msg,sizeof(msg),"GarageNativeStance: inspecting %u live items and %u kits",n,kits);logLine(msg);
 std::vector<U> offsets(n);if(!read(itemOffsets,offsets.data(),size_t(n)*4))return;
 for(U off:offsets){
  if(!off)continue;
  P record=arena+off, meta=0;B kind=0;U hash=0,slot=0;
  if(get(record+0x19,kind)&&kind==1&&get(record+0x10,meta)&&meta&&get(record+0x20,hash)&&hash&&get(meta+0xc,slot)){
   int k=index(slot);if(k>=0)stock[k].push_back(hash);
  }
 }
 for(auto& v:stock){std::sort(v.begin(),v.end());v.erase(std::unique(v.begin(),v.end()),v.end());}
 size_t total=0;for(size_t i=0;i<nslots;i++){total+=stock[i].size();snprintf(msg,sizeof(msg),"GarageNativeStance: %s %08X catalog=%zu",labels[i],stance[i],stock[i].size());logLine(msg);} if(total<10||total>10000){logLine("GarageNativeStance: catalog validation failed; no changes");return;}
 std::unordered_set<U> itemSets[nslots];for(size_t i=0;i<nslots;i++)itemSets[i].insert(stock[i].begin(),stock[i].end());
 std::unordered_map<P,U> candidates;
 std::vector<U> kitOff(kits);if(!read(kitOffsets,kitOff.data(),size_t(kits)*4))return;
 U matchedKits=0;
 for(U off:kitOff){
  if(!off)continue;
  P root=arena+off; B kind=0; if(!get(root+0x19,kind)||kind!=1)continue;
  std::vector<P> parents; if(!getPtrs(root+0x48,parents,2048))continue;
  U selected=0;
  for(P parent:parents){
   P meta=0;std::vector<U> parentCats;std::vector<P> children;
   if(!parent||!get(parent+0x10,meta)||!meta||!getHashes(meta+0x10,parentCats,1024)||!getPtrs(parent+0x28,children,2048))continue;
   U mask=0;for(U h:parentCats){int k=index(h);if(k>=0)mask|=1u<<k;}
   mask&=~selected;if(!mask)continue;
   for(P child:children){
    P cm=0;std::vector<U> cats,hashes;
    if(!child||!get(child+0x10,cm)||!cm||!getHashes(cm+0x10,cats,1024)||!getHashes(cm+0x20,hashes,4096))continue;
    U bits=0;
    for(U h:cats){int k=index(h);if(k>=0&&(mask&(1u<<k))&&std::any_of(hashes.begin(),hashes.end(),[&](U part){return itemSets[k].count(part)!=0;}))bits|=1u<<k;}
    bits&=~selected;
    if(bits){ // Preserve non-stance groups and never modify lists shared with rim/tire categories.
      bool unsafe=false;for(U h:cats){if(h==0x5fbd8e4d||h==0xbb36e0ee||h==0xcd3c05e8||h==0x85be39be||h==0xa5fd0d42||h==0xcdad26d9){unsafe=true;break;}}
      if(!unsafe){candidates[cm+0x20]|=bits;selected|=bits;}
    }
    if((selected&mask)==mask)break;
   }
   if(selected==((1u<<nslots)-1))break;
  }
  if(selected)matchedKits++;
 }
 snprintf(msg,sizeof(msg),"GarageNativeStance: %u kits contain existing stance groups, %zu unique candidate lists",matchedKits,candidates.size());logLine(msg);
 if(!matchedKits||candidates.empty()||candidates.size()>4096){logLine("GarageNativeStance: no validated stance groups; no changes");return;}
 B expected[]={0x48,0x89,0xc8,0x48,0x89,0xd1,0x48,0x89,0xc2,0xe9};
 B got[sizeof(expected)];if(!read(base+0x4d9c140,got,sizeof(got))||memcmp(got,expected,sizeof(got))){logLine("GarageNativeStance: allocator mismatch; no changes");return;}
 // Never change kit root, slot declarations, mesh pointers or executable code.
 for(auto& c:candidates)patch(c.first,c.second);
 snprintf(msg,sizeof(msg),"GarageNativeStance: expanded %zu existing stance lists; catalog items=%zu",changes.size(),total);logLine(msg);
 for(;;)scriptWait(1000);
}
}
BOOL WINAPI DllMain(HINSTANCE self,DWORD reason,LPVOID reserved){
 if(reason==DLL_PROCESS_ATTACH){DisableThreadLibraryCalls(self);scriptRegister(self,run);}
 else if(reason==DLL_PROCESS_DETACH&&!reserved){scriptUnregister(self);restore();}
 return TRUE;
}

