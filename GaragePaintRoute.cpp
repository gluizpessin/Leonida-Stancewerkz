#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include <algorithm>
#include <cstddef>
#include <unordered_set>
extern "C" {
__declspec(dllimport) void scriptRegister(HMODULE,void(*)());
__declspec(dllimport) void scriptWait(DWORD);
__declspec(dllimport) uint32_t getGameVersion();
__declspec(dllimport) void* getGameBase();
__declspec(dllimport) void logLine(const char*);
}
namespace {
using B=unsigned char;using U=uint32_t;using P=uintptr_t;
// Exact paint slots from the game's respray script and live native observations.
// The paint route is separate from the visual-category store union below.
#include "CrossShopCosmeticSlots.inc"
constexpr U paint[]={0x1b060a0c,0x45080836,0xe3bfb1ac,0xfdb508cb,0x96853611,0x5a3d8325,0xa19592cc,0xd552ef06,0x5e9867f7,0x32a87bf6};
constexpr P filtered=0x4ab0790,unfiltered=0x4ab0620;
constexpr B original[]={0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x81,0xec,0xe8,0x01,0,0};
constexpr B unfilteredSig[]={0x41,0x57,0x41,0x56,0x41,0x54,0x56,0x57,0x53,0x48,0x83,0xec,0x48};
bool read(P p,void* out,size_t n){SIZE_T got=0;return p&&ReadProcessMemory(GetCurrentProcess(),(void*)p,out,n,&got)&&got==n;}
void append(std::vector<B>&v,const void*p,size_t n){auto b=(const B*)p;v.insert(v.end(),b,b+n);}
void jump(std::vector<B>&v,P dest){constexpr B j[]={0xff,0x25,0,0,0,0};append(v,j,sizeof(j));append(v,&dest,8);}
// The filtered wrapper reads count at +8, stride at +0x10, and values from +0x28.
// It copies the uint32 values to a native list before resolving stock. It never retains or mutates the original array.
// This is a read-only input view, not a managed script object.
struct ShopMaskView { uint64_t unused0=0; U count=44,capacity=44,stride=4; B unused[20]{}; U value[44]{}; };
static_assert(offsetof(ShopMaskView,count)==8&&offsetof(ShopMaskView,stride)==16&&offsetof(ShopMaskView,value)==0x28);
const ShopMaskView allShops=[](){ShopMaskView s;for(U i=0;i<44;i++)s.value[i]=i;return s;}();
template<class T>bool get(P a,T& v){return read(a,&v,sizeof(v));}
bool writable(P a,size_t n){
 MEMORY_BASIC_INFORMATION m{};if(!VirtualQuery((void*)a,&m,sizeof(m))||m.State!=MEM_COMMIT||m.Protect&PAGE_GUARD)return false;
 DWORD f=m.Protect&255;return a+n<=(P)m.BaseAddress+m.RegionSize&&(f==PAGE_READWRITE||f==PAGE_EXECUTE_READWRITE||f==PAGE_WRITECOPY||f==PAGE_EXECUTE_WRITECOPY);
}
// Discover the game's exact native Upholstery Material branch in both garage trees.
struct ShopNode{U key,kind,flags,aux;B pad[8];P children;uint16_t count,cap;U reserved;P items;uint16_t itemCount,itemCap;U tail;};
static_assert(sizeof(ShopNode)==0x38);
void upholsteryWalk(P p,bool interior,bool material,unsigned depth,std::unordered_set<P>& seen,std::unordered_set<U>& out){
 if(depth>16||seen.size()>=4096||!seen.insert(p).second)return;
 ShopNode n{};if(!get(p,n)||n.count>512||(!n.children&&n.count))return;
 interior|=n.key==0xa38d597f;
 material|=interior&&n.key==0x000c0b84;
  if(material&&!(n.flags&0x10)&&n.kind==0xf797a3d8&&!n.count&&n.itemCount==1&&n.items&&n.aux==0x07e6c5f6){
  // Live Interior > Upholstery Material contains five type-5 leaves with this exact
  // material slot and one original descriptor (3E1A3EBD). Do not alter the descriptors.
  U descriptor=0;if(get(n.items,descriptor)&&descriptor==0x3e1a3ebd)out.insert(n.aux);
 }
 if(n.count){std::vector<P> children(n.count);if(!read(n.children,children.data(),children.size()*8))return;for(P child:children)upholsteryWalk(child,interior,material,depth+1,seen,out);}
}
std::unordered_set<U> upholsterySlots(P base){
 P tree=0,types=0;uint16_t count=0;std::unordered_set<U> out;
 if(!get(base+0xabb8e50,tree)||!tree||!get(tree+0x10,types)||!types||!get(tree+0x18,count)||!count||count>512)return out;
 for(unsigned i=0;i<count;++i){P t=types+40ull*i,roots=0;U key=0;uint16_t nr=0;
  if(!get(t,key)||(key!=0x497f3bbe&&key!=0x676bdeec)||!get(t+8,roots)||!roots||!get(t+0x10,nr)||!nr||nr>512)continue;
  std::unordered_set<P> seen;for(unsigned j=0;j<nr;++j){P root=0;if(get(roots+8ull*j,root)&&root)upholsteryWalk(root,false,false,0,seen,out);}
 }
 if(out.size()>24)out.clear();return out;
}
void run(){
 if(getGameVersion()!=0x6AF783D4)return;
 P base=(P)getGameBase();
 // Only original kind-1 item records with a real UI alias and some original shop stock are widened.
 // No list or kit membership changes; no new raw IDs. The game still resolves compatibility by the active model kit.
 P db=0,arena=0,offsets=0;U count=0;
 for(int t=0;t<80;t++){base=(P)getGameBase();if(base&&get(base+0xab83eb8,db)&&db&&get(base+0xab83ec0,arena)&&arena&&get(db+0x14,count)&&count>1000&&count<100000&&get(db+0x18,offsets)&&offsets)break;scriptWait(250);}
 if(!offsets||count<1000||count>100000)return;
 std::vector<U> records(count);if(!read(offsets,records.data(),count*4ull))return;
 std::unordered_set<U> allowed(std::begin(crossShopCosmeticSlots),std::end(crossShopCosmeticSlots)),live;
 auto upholstery=upholsterySlots(base);allowed.insert(upholstery.begin(),upholstery.end());
 std::vector<P> stocked;
 for(U o:records){if(!o)continue;P rec=arena+o,m=0;B kind=0,mask[6]{};U slot=0,alias=0;
  if(!get(rec+0x19,kind)||kind!=1||!get(rec+0x10,m)||!m||!get(m+0xc,slot)||!allowed.count(slot)||!get(m+0x10,alias)||!alias||alias==0xffffffff||!read(m+0x40,mask,6))continue;
  bool any=(mask[5]&0x0f)!=0;for(unsigned i=0;i<5;i++)any=any||mask[i];if(!any)continue;
  live.insert(slot);stocked.push_back(m+0x40);
 }
 if(live.size()<10||live.size()>150||stocked.empty()||stocked.size()>30000){logLine("GaragePaintRoute: cosmetic catalog validation failed");return;}
 B a[sizeof(original)]{},b[sizeof(unfilteredSig)]{};
 if(!read(base+filtered,a,sizeof(a))||memcmp(a,original,sizeof(a))||!read(base+unfiltered,b,sizeof(b))||memcmp(b,unfilteredSig,sizeof(b))){logLine("GaragePaintRoute: signature mismatch; inactive");return;}
 // Original native args: RCX entity pointer, EDX slot, R8 shop filter, R9 output array field.
 // Unfiltered native args are identical except output field is in R8. Both call the original vehicle resolver and model kit membership.
 // Preserve all non-paint callers byte for byte; the overwritten pushes/sub have no relative instructions.
 std::vector<B> code;
 std::vector<U> unfilteredSlots(std::begin(paint),std::end(paint)); for(U slot:upholstery)if(live.count(slot))unfilteredSlots.push_back(slot);
 for(U slot:unfilteredSlots){constexpr B cmp[]={0x81,0xfa};append(code,cmp,2);append(code,&slot,4);constexpr B skip[]={0x75,17};append(code,skip,2);constexpr B move[]={0x4d,0x89,0xc8};append(code,move,3);jump(code,base+unfiltered);}
 // A matched cosmetic slot changes only the input shop array, then executes the original prologue and native body.
 // Each comparison skips exactly a mov r8,imm64 plus the original prologue and indirect jump.
 std::vector<U> routed(allowed.begin(),allowed.end());std::sort(routed.begin(),routed.end());
 for(U slot:routed)if(live.count(slot)&&!upholstery.count(slot)){
  constexpr B cmp[]={0x81,0xfa};append(code,cmp,2);append(code,&slot,4);
  constexpr B skip[]={0x75,(B)(10+sizeof(original)+14)};append(code,skip,2);
  constexpr B mov[]={0x49,0xb8};append(code,mov,2);P mask=(P)&allShops;append(code,&mask,8);
  append(code,original,sizeof(original));jump(code,base+filtered+sizeof(original));
 }
 append(code,original,sizeof(original));jump(code,base+filtered+sizeof(original));
 size_t bytes=(code.size()+4095)&~size_t(4095);if(bytes>16384)return;
 auto stub=(B*)VirtualAlloc(nullptr,bytes,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);if(!stub)return;
 memcpy(stub,code.data(),code.size());DWORD old=0;if(!VirtualProtect(stub,bytes,PAGE_EXECUTE_READ,&old))return;
 FlushInstructionCache(GetCurrentProcess(),stub,code.size());
 std::vector<B> entry;jump(entry,(P)stub);entry.resize(sizeof(original),0x90);
 if(!read(base+filtered,a,sizeof(a))||memcmp(a,original,sizeof(a)))return;
 if(!VirtualProtect((void*)(base+filtered),sizeof(original),PAGE_EXECUTE_READWRITE,&old))return;
 memcpy((void*)(base+filtered),entry.data(),entry.size());FlushInstructionCache(GetCurrentProcess(),(void*)(base+filtered),entry.size());DWORD unused;VirtualProtect((void*)(base+filtered),sizeof(original),old,&unused);
 unsigned widened=0;
 for(P m:stocked){if(!writable(m,6))continue;bool changed=false;B prev[6]{};if(!read(m,prev,6))continue;for(unsigned i=0;i<6;i++){B bits=i==5?0x0f:0xff;if((prev[i]&bits)!=bits){InterlockedOr8((volatile CHAR*)(m+i),(CHAR)bits);changed=true;}}widened+=changed;}
 char msg[220];snprintf(msg,sizeof(msg),"GaragePaintRoute: paint/material unfiltered query; %zu stocked cosmetic slots incl. %zu verified upholstery slots, %u original item masks widened",live.size(),upholstery.size(),widened);logLine(msg);
 for(;;)scriptWait(1000);
}
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD why,LPVOID){if(why==DLL_PROCESS_ATTACH){DisableThreadLibraryCalls(h);scriptRegister(h,run);}return TRUE;}


