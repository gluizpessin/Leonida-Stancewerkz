#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include <unordered_set>
#include <unordered_map>
#include <algorithm>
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
constexpr U kitSeeds[]={0x26d5bff0,0xf58add5b,0x6f2dd0a3,0x80f2742c,0xe11bb7f5,0x084e8652,0x2928480d,0x3966e512,0xe7dd3fc0};
// Only these explicit kit slots may be expanded with all same-slot presets; broad/unknown slots use the named seeds alone.
bool universalKitSlot(U h){return h==0x8a4a3454||h==0xe1351513||h==0x820b5719;}
struct List{U capacity,count;P ptr;};
struct Part{U h,slot,ui;P meta;};
bool read(P p,void*out,size_t n){SIZE_T got=0;return p>=0x10000&&p<=0x00007fffffffffffULL&&n&&ReadProcessMemory(GetCurrentProcess(),(void*)p,out,n,&got)&&got==n;}
template<class T>bool get(P p,T&v){return read(p,&v,sizeof(v));}
bool writable(P p,size_t n){MEMORY_BASIC_INFORMATION m{};if(!VirtualQuery((void*)p,&m,sizeof(m))||m.State!=MEM_COMMIT||(m.Protect&PAGE_GUARD))return false;DWORD x=m.Protect&255;return p+n<=(P)m.BaseAddress+m.RegionSize&&(x==PAGE_READWRITE||x==PAGE_EXECUTE_READWRITE||x==PAGE_WRITECOPY||x==PAGE_EXECUTE_WRITECOPY);}
template<class T>bool vec(P p,std::vector<T>&out,U max){List l{};if(!get(p,l)||l.count>l.capacity||l.capacity>max)return false;out.resize(l.count);return !l.count||read(l.ptr,out.data(),size_t(l.count)*sizeof(T));}
using Alloc=void*(*)(U,size_t);
P base=0;
P allocate(size_t bytes){__try{return (P)((Alloc)(base+0x4d9c140))(4,bytes);}__except(EXCEPTION_EXECUTE_HANDLER){return 0;}}
bool expand(P a,const std::vector<U>&data){
 List old{};if(!writable(a,sizeof(List))||!get(a,old)||!old.count||old.count>old.capacity||data.size()<=old.count||data.size()>4096)return false;
 P p=allocate(data.size()*4);if(!p||!writable(p,data.size()*4))return false;
 memcpy((void*)p,data.data(),data.size()*4);List now{};if(!get(a,now)||memcmp(&old,&now,sizeof(old)))return false;
 auto* live=(List*)a;InterlockedExchangePointer((void*volatile*)&live->ptr,(void*)p);InterlockedExchange((volatile LONG*)&live->capacity,(LONG)data.size());InterlockedExchange((volatile LONG*)&live->count,(LONG)data.size());return true;
}
bool unlock(P p){if(!writable(p,6))return false;B old[6];if(!read(p,old,6))return false;bool changed=false;for(unsigned i=0;i<6;i++){B bits=i==5?0x0f:0xff;if((old[i]&bits)!=bits){InterlockedOr8((volatile CHAR*)(p+i),(CHAR)bits);changed=true;}}return changed;}
void run(){
 if(getGameVersion()!=0x6AF783D4){logLine("GarageKitStock: unsupported build");return;}
 P db=0,arena=0,ks=0,off=0,koff=0;U n=0,k=0;
 for(int t=0;t<80;t++){
  base=(P)getGameBase();if(base&&get(base+0xab83eb8,db)&&db&&get(base+0xab83ec0,arena)&&arena&&get(base+0xa922f20,ks)&&ks&&get(db+0x14,n)&&n>1000&&n<100000&&get(db+0x18,off)&&off&&get(ks+0x14,k)&&k>0&&k<10000&&get(ks+0x18,koff)&&koff)break;scriptWait(250);
 }
 if(!off||!koff||n<1000||n>100000||!k||k>10000)return;
 const B expected[]={0x48,0x89,0xc8,0x48,0x89,0xd1,0x48,0x89,0xc2,0xe9};B got[sizeof(expected)];if(!read(base+0x4d9c140,got,sizeof(got))||memcmp(expected,got,sizeof(got)))return;
 std::vector<U> offsets(n),kits(k);if(!read(off,offsets.data(),n*4ull)||!read(koff,kits.data(),k*4ull))return;
 std::unordered_set<U> slots,seeds(std::begin(kitSeeds),std::end(kitSeeds));std::vector<Part> parts;parts.reserve(n);std::unordered_set<U> chosen;
 for(U o:offsets){if(!o)continue;P r=arena+o,m=0;B kind=0;U h=0,s=0,ui=0;if(get(r+0x19,kind)&&kind==1&&get(r+0x10,m)&&m&&get(m+0xc,s)&&s&&get(r+0x20,h)&&h&&get(m+0x10,ui)){parts.push_back({h,s,ui,m});if(seeds.count(h)||seeds.count(ui)){slots.insert(s);chosen.insert(h);}}}
 char msg[200];snprintf(msg,sizeof(msg),"GarageKitStock: %zu named suspension/stance preset parts in %zu slots",chosen.size(),slots.size());logLine(msg);if(chosen.size()<2||chosen.size()>200)return;
 std::unordered_map<U,std::vector<U>> catalog;std::unordered_map<U,U> partSlot;std::unordered_set<P> masks;
 for(const auto& p:parts)if(slots.count(p.slot)&&(universalKitSlot(p.slot)||chosen.count(p.h))){catalog[p.slot].push_back(p.h);partSlot[p.h]=p.slot;masks.insert(p.meta+0x40);}
 for(auto& x:catalog){snprintf(msg,sizeof(msg),"GarageKitStock: preset slot %08X compatible candidates=%zu universal=%d",x.first,x.second.size(),universalKitSlot(x.first));logLine(msg);}if(partSlot.size()<2||partSlot.size()>1000)return;
 std::unordered_set<P> scanned;unsigned modified=0;
 for(U o:kits){if(!o)continue;P root=arena+o;B kind=0;std::vector<P> parents;if(!get(root+0x19,kind)||kind!=1||!vec(root+0x48,parents,2048))continue;
  for(P parent:parents){P pm=0;std::vector<U> pc;std::vector<P> children;if(!get(parent+0x10,pm)||!pm||!vec(pm+0x10,pc,1024)||!vec(parent+0x28,children,2048))continue;
   bool allChildrenSafe=!children.empty(),oneSafe=false;
   for(P child:children){P cm=0;std::vector<U> ids;if(!get(child+0x10,cm)||!cm||!vec(cm+0x20,ids,4096)){allChildrenSafe=false;break;}if(ids.empty())continue;
    if(!std::all_of(ids.begin(),ids.end(),[&](U id){return partSlot.count(id)!=0;})){allChildrenSafe=false;break;}oneSafe=true;}
   bool parentCos=!pc.empty()&&std::all_of(pc.begin(),pc.end(),[&](U x){return slots.count(x)!=0;});if((parentCos||allChildrenSafe)&&oneSafe&&allChildrenSafe)masks.insert(pm+0x30);
   for(P child:children){P cm=0;std::vector<U> cc,ids;if(!get(child+0x10,cm)||!cm||!scanned.insert(cm).second||!vec(cm+0x10,cc,1024)||!vec(cm+0x20,ids,4096)||ids.empty())continue;
    bool onlyCos=!cc.empty()&&std::all_of(cc.begin(),cc.end(),[&](U x){return slots.count(x)!=0;});if(onlyCos&&std::all_of(ids.begin(),ids.end(),[&](U id){return partSlot.count(id)!=0;}))masks.insert(cm+0x40);
    std::unordered_set<U> exact,seen(ids.begin(),ids.end());
    for(U id:ids){auto it=partSlot.find(id);if(it!=partSlot.end()&&std::find(cc.begin(),cc.end(),it->second)!=cc.end()&&std::find(pc.begin(),pc.end(),it->second)!=pc.end())exact.insert(it->second);}
    if(exact.empty())continue;
    // Only append actual parts with the SAME catalog slot as an existing kit part. Never alias liveries between models or add chassis meshes.
    for(U s:exact)for(U id:catalog[s])if(seen.insert(id).second)ids.push_back(id);
    if(expand(cm+0x20,ids))++modified;
   }
  }
 }
 unsigned flags=0;for(P p:masks)if(unlock(p))++flags;
 snprintf(msg,sizeof(msg),"GarageKitStock: expanded %u exact-slot lists; unlocked %u preset-only masks; no body/engine masks or native watchers",modified,flags);logLine(msg);
 for(;;)scriptWait(1000);
}
}
BOOL WINAPI DllMain(HINSTANCE self,DWORD reason,LPVOID){if(reason==DLL_PROCESS_ATTACH){DisableThreadLibraryCalls(self);scriptRegister(self,run);}return TRUE;}
