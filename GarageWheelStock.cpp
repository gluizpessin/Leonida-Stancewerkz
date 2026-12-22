#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include <unordered_set>
#include <unordered_map>
#include <algorithm>
#include "stance-dev/StanceOrder.h"
extern "C" {
__declspec(dllimport) void scriptRegister(HMODULE,void(*)());
__declspec(dllimport) void scriptWait(DWORD);
__declspec(dllimport) uint32_t getGameVersion();
__declspec(dllimport) void* getGameBase();
__declspec(dllimport) void logLine(const char*);
}
namespace {
using U=uint32_t;using P=uintptr_t;using B=unsigned char;
#include "CosmeticSlots.inc"
// Wheel/tire slots confirmed in live catalog and prior stock tests. Wheel composites retain original kit membership.
constexpr U wheelSlots[]={0x5fbd8e4d,0xbb36e0ee,0xcd3c05e8,0x975ac445,0x820b5719,0x85be39be,0xa5fd0d42,0xcdad26d9,0x90c4ff07,0x892f1b11,0xfb87b9b9,0x17937b6a,0xe8cb93ed,0x5247aae2,0x39d5e253,0xc603838c,0x8cbb1281,0x70cc453c,0xaff34718,0x5b3d6626,0x3e67c803,0x011a656d,0xf58f0e57,0x2709d15c,0x45331854,0x7c20a488,0x6132676b,0x53c722e4,0x3db98196,0x22102152,0xf75a745a,0x96c92330,0xe6de018f,0x5dabd1fe,0xd2ba6a19};
// Shared script f_549D80 maps these to the same respray purchase category. Include only actual live catalog slots.
constexpr U paintCategories[]={0x45080836,0xfdb508cb,0x96853611,0x5a3d8325,0xa19592cc,0xd552ef06,0x5e9867f7};
bool noExpand(U h){return h==0x975ac445||h==0x820b5719||h==0x90c4ff07;}

struct List{U capacity,count;P ptr;};
struct Part{U h,slot;P meta;};
bool read(P p,void*out,size_t n){SIZE_T got=0;return p>=0x10000&&p<=0x00007fffffffffffULL&&n&&ReadProcessMemory(GetCurrentProcess(),(void*)p,out,n,&got)&&got==n;}
template<class T>bool get(P p,T&v){return read(p,&v,sizeof(v));}
bool writable(P p,size_t n){MEMORY_BASIC_INFORMATION m{};if(!VirtualQuery((void*)p,&m,sizeof(m))||m.State!=MEM_COMMIT||(m.Protect&PAGE_GUARD))return false;DWORD x=m.Protect&255;return p+n<=(P)m.BaseAddress+m.RegionSize&&(x==PAGE_READWRITE||x==PAGE_EXECUTE_READWRITE||x==PAGE_WRITECOPY||x==PAGE_EXECUTE_WRITECOPY);}
template<class T>bool vec(P p,std::vector<T>&out,U max){List l{};if(!get(p,l)||l.count>l.capacity||l.capacity>max)return false;out.resize(l.count);return !l.count||read(l.ptr,out.data(),size_t(l.count)*sizeof(T));}
using Alloc=void*(*)(U,size_t);
P base=0;
P allocate(size_t bytes){__try{return (P)((Alloc)(base+0x4d9c140))(4,bytes);}__except(EXCEPTION_EXECUTE_HANDLER){return 0;}}
bool expand(P a,const std::vector<U>&data){
 List old{};if(!writable(a,sizeof(List))||!get(a,old)||!old.count||old.count>old.capacity||data.size()<old.count||data.size()>4096)return false;
 P p=allocate(data.size()*4);if(!p||!writable(p,data.size()*4))return false;
 memcpy((void*)p,data.data(),data.size()*4);List now{};if(!get(a,now)||memcmp(&old,&now,sizeof(old)))return false;
 auto* live=(List*)a;InterlockedExchangePointer((void*volatile*)&live->ptr,(void*)p);InterlockedExchange((volatile LONG*)&live->capacity,(LONG)data.size());InterlockedExchange((volatile LONG*)&live->count,(LONG)data.size());return true;
}
bool unlock(P p){if(!writable(p,6))return false;B old[6];if(!read(p,old,6))return false;bool changed=false;for(unsigned i=0;i<6;i++){B bits=i==5?0x0f:0xff;if((old[i]&bits)!=bits){InterlockedOr8((volatile CHAR*)(p+i),(CHAR)bits);changed=true;}}return changed;}
void run(){
 if(getGameVersion()!=0x6AF783D4){logLine("GarageWheelStock: unsupported build");return;}
 P db=0,arena=0,ks=0,off=0,koff=0;U n=0,k=0;
 for(int t=0;t<80;t++){
  base=(P)getGameBase();if(base&&get(base+0xab83eb8,db)&&db&&get(base+0xab83ec0,arena)&&arena&&get(base+0xa922f20,ks)&&ks&&get(db+0x14,n)&&n>1000&&n<100000&&get(db+0x18,off)&&off&&get(ks+0x14,k)&&k>0&&k<10000&&get(ks+0x18,koff)&&koff)break;scriptWait(250);
 }
 if(!off||!koff||n<1000||n>100000||!k||k>10000)return;
 const B expected[]={0x48,0x89,0xc8,0x48,0x89,0xd1,0x48,0x89,0xc2,0xe9};B got[sizeof(expected)];if(!read(base+0x4d9c140,got,sizeof(got))||memcmp(expected,got,sizeof(got)))return;
 std::vector<U> offsets(n),kits(k);if(!read(off,offsets.data(),n*4ull)||!read(koff,kits.data(),k*4ull))return;
 std::unordered_set<U> slots(std::begin(wheelSlots),std::end(wheelSlots));slots.insert(std::begin(paintCategories),std::end(paintCategories));std::unordered_set<U> seeds(std::begin(paintSeeds),std::end(paintSeeds));
 std::vector<Part> parts;parts.reserve(n);unsigned found=0;
 for(U o:offsets){if(!o)continue;P r=arena+o,m=0;B kind=0;U h=0,s=0;if(get(r+0x19,kind)&&kind==1&&get(r+0x10,m)&&m&&get(m+0xc,s)&&s&&get(r+0x20,h)&&h){parts.push_back({h,s,m});if(seeds.count(h)){slots.insert(s);++found;}}}
 if(found<10){logLine("GarageWheelStock: paint seed validation failed; no changes");return;}
 std::unordered_map<U,std::vector<U>> catalog;std::unordered_map<U,U> partSlot;std::unordered_set<P> masks;
 for(const auto& p:parts)if(slots.count(p.slot)){catalog[p.slot].push_back(p.h);partSlot[p.h]=p.slot;masks.insert(p.meta+0x40);}
 char msg[200];snprintf(msg,sizeof(msg),"GarageWheelStock: %u verified paint seeds, %zu wheel/paint/stance slots with %zu distinct item IDs",found,catalog.size(),partSlot.size());logLine(msg);
 if(partSlot.size()<100||partSlot.size()>18000)return;
 std::unordered_set<P> scanned;unsigned modified=0;
 for(U o:kits){if(!o)continue;P root=arena+o;B kind=0;std::vector<P> parents;if(!get(root+0x19,kind)||kind!=1||!vec(root+0x48,parents,2048))continue;
  for(P parent:parents){P pm=0;std::vector<U> pc;std::vector<P> children;if(!get(parent+0x10,pm)||!pm||!vec(pm+0x10,pc,1024)||!vec(parent+0x28,children,2048))continue;
   bool allChildrenSafe=!children.empty(),oneSafe=false;
   for(P child:children){P cm=0;std::vector<U> ids;if(!get(child+0x10,cm)||!cm||!vec(cm+0x20,ids,4096)){allChildrenSafe=false;break;}if(ids.empty())continue;
    if(!std::all_of(ids.begin(),ids.end(),[&](U id){return partSlot.count(id)!=0;})){allChildrenSafe=false;break;}oneSafe=true;}
   bool parentCos=!pc.empty()&&std::all_of(pc.begin(),pc.end(),[&](U x){return slots.count(x)!=0;});if((parentCos||allChildrenSafe)&&oneSafe&&allChildrenSafe)masks.insert(pm+0x30);
   for(P child:children){P cm=0;std::vector<U> cc,ids;if(!get(child+0x10,cm)||!cm||!scanned.insert(cm).second||!vec(cm+0x10,cc,1024)||!vec(cm+0x20,ids,4096)||ids.empty())continue;
    bool onlyCos=!cc.empty()&&std::all_of(cc.begin(),cc.end(),[&](U x){return slots.count(x)!=0;});if((onlyCos||std::any_of(cc.begin(),cc.end(),[&](U x){return slots.count(x)!=0;}))&&std::all_of(ids.begin(),ids.end(),[&](U id){return partSlot.count(id)!=0;}))masks.insert(cm+0x40);
    std::unordered_set<U> exact,seen(ids.begin(),ids.end());
    for(U id:ids){auto it=partSlot.find(id);if(it!=partSlot.end()&&std::find(cc.begin(),cc.end(),it->second)!=cc.end()&&std::find(pc.begin(),pc.end(),it->second)!=pc.end())exact.insert(it->second);}
    if(exact.empty())continue;
    // Only append actual parts with the SAME catalog slot as an existing kit part. Never alias liveries between models or add chassis meshes.
    for(U s:exact)if(!noExpand(s))for(U id:catalog[s])if(seen.insert(id).second)ids.push_back(id);
    bool reordered=stance_order::sort(ids);List before{};if(get(cm+0x20,before)&&(reordered||ids.size()>before.count)&&expand(cm+0x20,ids))++modified;
   }
  }
 }
 unsigned flags=0;for(P p:masks)if(unlock(p))++flags;
 snprintf(msg,sizeof(msg),"GarageWheelStock: expanded %u exact-slot lists; unlocked %u wheel/paint/stance-only masks; no body/engine masks or native watchers",modified,flags);logLine(msg);
 for(;;)scriptWait(1000);
}
}
BOOL WINAPI DllMain(HINSTANCE self,DWORD reason,LPVOID){if(reason==DLL_PROCESS_ATTACH){DisableThreadLibraryCalls(self);scriptRegister(self,run);}return TRUE;}
