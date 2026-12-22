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
using U=uint32_t;using P=uintptr_t;using B=unsigned char;using S=uint16_t;
constexpr U slot=0x1b060a0c;
// Verified raw -> original UI alias from 19 exact Paint Type node keys and extracted game metadata.
struct Finish{U raw,sku;};
constexpr Finish finishes[]={{0x7b31961f,0xf78ca205},{0xd3dc25ea,0x9429d3bd},{0x8f369d73,0xf7ba48ed},{0x09e4b122,0x4abe544f},{0xb4e88fd5,0xd5ca7221},{0x37a61856,0xd21501e3},{0xe9e1b33a,0x36b36c2f},{0xdad98e49,0xf98f5243},{0xdf0ecbe5,0x42d5b274},{0x883b9ea9,0x5f5955b0},{0x31cf0d5c,0xe2e3c639},{0xa0744ca5,0xf8c33f7d},{0x0a79a368,0x6bf3ff46},{0xbf6af134,0x10222876},{0x8b847804,0x7a1ae020},{0x5b2415c6,0xfee854b0},{0x4810c070,0x433647ed},{0xd6911bc0,0xa6efcf0a},{0xa7da4592,0x2a7f85b0}};
constexpr size_t N=sizeof(finishes)/sizeof(*finishes);static_assert(N==19);
struct List{U capacity,count;P ptr;};
bool read(P p,void* out,size_t n){SIZE_T got=0;return p>=0x10000&&p<=0x00007fffffffffffULL&&n&&ReadProcessMemory(GetCurrentProcess(),(void*)p,out,n,&got)&&got==n;}
template<class T>bool get(P p,T&v){return read(p,&v,sizeof(v));}
bool writable(P p,size_t n){MEMORY_BASIC_INFORMATION m{};if(!VirtualQuery((void*)p,&m,sizeof(m))||m.State!=MEM_COMMIT||(m.Protect&PAGE_GUARD))return false;DWORD x=m.Protect&255;return p+n<=(P)m.BaseAddress+m.RegionSize&&(x==PAGE_READWRITE||x==PAGE_EXECUTE_READWRITE||x==PAGE_WRITECOPY||x==PAGE_EXECUTE_WRITECOPY);}
template<class T>bool vec(P p,std::vector<T>&out,U max){List l{};if(!get(p,l)||l.count>l.capacity||l.capacity>max)return false;out.resize(l.count);return !l.count||read(l.ptr,out.data(),size_t(l.count)*sizeof(T));}
P base=0;
P alloc(size_t n){using F=void*(*)(U,size_t);__try{return (P)((F)(base+0x4d9c140))(4,n);}__except(EXCEPTION_EXECUTE_HANDLER){return 0;}}
bool expand(P a,const std::vector<U>&data){List old{};if(!writable(a,sizeof(List))||!get(a,old)||!old.count||old.count>old.capacity||data.size()<=old.count||data.size()>N)return false;P p=alloc(data.size()*4);if(!p||!writable(p,data.size()*4))return false;memcpy((void*)p,data.data(),data.size()*4);List now{};if(!get(a,now)||memcmp(&old,&now,sizeof(now)))return false;auto* live=(List*)a;InterlockedExchangePointer((void*volatile*)&live->ptr,(void*)p);InterlockedExchange((volatile LONG*)&live->capacity,(LONG)data.size());InterlockedExchange((volatile LONG*)&live->count,(LONG)data.size());return true;}
bool unlock(P p){if(!writable(p,6))return false;B before[6]{};if(!read(p,before,6))return false;for(int i=0;i<6;++i){B bits=i==5?15:255;if((before[i]&bits)!=bits)InterlockedOr8((volatile CHAR*)(p+i),(CHAR)bits);}return true;}
void run(){
 if(getGameVersion()!=0x6AF783D4)return;P db=0,arena=0,off=0,ks=0,koff=0,inv=0,table=0;U n=0,k=0;S ni=0;
 bool ready=false;for(int i=0;i<120;++i){base=(P)getGameBase();if(base&&get(base+0xab83eb8,db)&&db&&get(base+0xab83ec0,arena)&&arena&&get(db+0x14,n)&&n>1000&&n<100000&&get(db+0x18,off)&&off&&get(base+0xa922f20,ks)&&ks&&get(ks+0x14,k)&&k>0&&k<10000&&get(ks+0x18,koff)&&koff&&get(base+0xabb75a0,inv)&&inv&&get(inv+0x58,table)&&table&&get(inv+0x60,ni)&&ni>100){ready=true;break;}scriptWait(250);}
 if(!ready){logLine("GaragePaintFinish: catalog not ready; no changes");return;}
 const B sig[]={0x48,0x89,0xc8,0x48,0x89,0xd1,0x48,0x89,0xc2,0xe9};B got[sizeof(sig)]{};if(!read(base+0x4d9c140,got,sizeof(got))||memcmp(sig,got,sizeof(got)))return;
 std::unordered_map<U,U> expected;for(auto f:finishes)expected.emplace(f.raw,f.sku);
 std::vector<U> parts(n),kits(k);if(!read(off,parts.data(),n*4ull)||!read(koff,kits.data(),k*4ull))return;
 std::unordered_map<U,P> valid;
 for(U o:parts){if(!o)continue;P r=arena+o,m=0;B kind=0;U raw=0,s=0,sku=0;if(!get(r+0x20,raw)||!expected.count(raw)||!get(r+0x19,kind)||kind!=1||!get(r+0x10,m)||!m||!get(m+0xc,s)||s!=slot||!get(m+0x10,sku)||sku!=expected.at(raw))continue;
  // Read-only sorted table lookup; no calls to detoured inventory function.
  U lo=0,hi=ni;while(lo<hi){U mid=lo+(hi-lo)/2,h=0;if(!get(table+mid*0x68ull,h))return;if(h<sku)lo=mid+1;else hi=mid;}
  U actual=0,linked=0;if(lo>=ni||!get(table+lo*0x68ull,actual)||actual!=sku||!get(table+lo*0x68ull+0x30,linked)||linked!=raw)continue;
  if(!writable(m+0x40,6))continue;valid.emplace(raw,m);
 }
 char msg[180];snprintf(msg,sizeof(msg),"GaragePaintFinish: %zu/%zu explicit finish aliases validated against live raw parts and inventory SKUs",valid.size(),N);logLine(msg);
 if(valid.size()<15){logLine("GaragePaintFinish: too few matching records; no changes");return;}
 std::unordered_set<P> masks,seenGroups;for(const auto& p:valid)masks.insert(p.second+0x40);
 unsigned groups=0;
 for(U o:kits){if(!o)continue;P root=arena+o;B kind=0;std::vector<P> parents;if(!get(root+0x19,kind)||kind!=1||!vec(root+0x48,parents,2048))continue;
  for(P parent:parents){P pm=0;std::vector<U> pc;std::vector<P> children;if(!get(parent+0x10,pm)||!pm||!vec(pm+0x10,pc,1024)||pc.size()!=1||pc[0]!=slot||!vec(parent+0x28,children,2048))continue;
   bool safe=!children.empty();for(P child:children){P cm=0;std::vector<U> cc,ids;if(!get(child+0x10,cm)||!cm||!vec(cm+0x10,cc,1024)||cc.size()!=1||cc[0]!=slot||!vec(cm+0x20,ids,4096)||ids.empty()||!std::all_of(ids.begin(),ids.end(),[&](U id){return valid.count(id)!=0;})){safe=false;break;}}
   if(!safe)continue;masks.insert(pm+0x30);
   for(P child:children){P cm=0;std::vector<U> ids;if(!get(child+0x10,cm)||!seenGroups.insert(cm).second||!vec(cm+0x20,ids,4096))continue;masks.insert(cm+0x40);std::unordered_set<U> seen(ids.begin(),ids.end());for(auto f:finishes)if(valid.count(f.raw)&&seen.insert(f.raw).second)ids.push_back(f.raw);if(expand(cm+0x20,ids))++groups;}
  }
 }
 unsigned unlocked=0;for(P p:masks)if(unlock(p))++unlocked;
 snprintf(msg,sizeof(msg),"GaragePaintFinish: %u exact finish masks opened; %u existing pure finish lists expanded; no other slots changed",unlocked,groups);logLine(msg);
}
}
BOOL WINAPI DllMain(HINSTANCE self,DWORD why,LPVOID){if(why==DLL_PROCESS_ATTACH){DisableThreadLibraryCalls(self);scriptRegister(self,run);}return TRUE;}
