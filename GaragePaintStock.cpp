#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include <unordered_set>
#include <algorithm>
#include <unordered_map>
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
#include "PaintSlots.inc"
// Three existing item collector mask checks; ebx is the requested exact slot, validated by two preceding equality checks.
struct Patch {P rva,success;B original[16];U len;B* stub;};
Patch patches[]={
 {0x32ecbd3,0x32ecc23,{0x48,0x8b,0x4c,0x24,0x20,0x8a,0x09,0x84,0x08,0x75,0x45,0x48,0x8b,0x4c,0x24,0x20},16,nullptr},
 {0x32ecc81,0x32ecccd,{0x48,0x8b,0x4c,0x24,0x20,0x8a,0x09,0x84,0x08,0x75,0x41,0x48,0x8b,0x4c,0x24,0x20},16,nullptr},
 {0x32ece23,0x32ece5a,{0x48,0x8b,0x54,0x24,0x20,0x8a,0x0a,0x84,0x08,0x75,0x2c,0x8a,0x4a,0x01},14,nullptr}};
P base=0;
bool read(P a,void*out,size_t n){SIZE_T got=0;return a>=0x10000&&a<=0x00007fffffffffffULL&&n&&ReadProcessMemory(GetCurrentProcess(),(void*)a,out,n,&got)&&got==n;}
template<class T>bool get(P p,T&v){return read(p,&v,sizeof(v));}
void append(std::vector<B>& b,const void*p,size_t n){auto x=(const B*)p;b.insert(b.end(),x,x+n);}
void jump(std::vector<B>& b,P dst){const B op[]={0xff,0x25,0,0,0,0};append(b,op,6);append(b,&dst,8);}
void shortJcc(std::vector<B>& b,B op){b.push_back(op);b.push_back(14);}
bool prepare(Patch& p,const std::vector<U>&slots){
 B actual[16]{};if(!read(base+p.rva,actual,p.len)||memcmp(actual,p.original,p.len))return false;
 std::vector<B> body;body.reserve(4096);
 // Each cmp ebx, immediate; if it matches, use the original allowed-stock branch. No calls, stack, or extra registers.
 for(U h:slots){B cmp[]={0x81,0xfb};append(body,cmp,2);append(body,&h,4);shortJcc(body,0x75);jump(body,base+p.success);}
 // Other slots execute the original instructions unchanged. Translate the displaced relative branch into an absolute jump.
 append(body,p.original,9);shortJcc(body,0x74);jump(body,base+p.success);append(body,p.original+11,p.len-11);jump(body,base+p.rva+p.len);
 if(body.size()>4096)return false;
 p.stub=(B*)VirtualAlloc(nullptr,4096,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);if(!p.stub)return false;memcpy(p.stub,body.data(),body.size());DWORD old=0;if(!VirtualProtect(p.stub,4096,PAGE_EXECUTE_READ,&old))return false;FlushInstructionCache(GetCurrentProcess(),p.stub,body.size());return true;
}
bool write(Patch& p,bool install){B before[16]{},next[16]{};std::vector<B> j;jump(j,(P)p.stub);memset(next,0x90,p.len);memcpy(next,j.data(),j.size());P a=base+p.rva;if(!read(a,before,p.len)||memcmp(before,install?p.original:next,p.len))return false;DWORD old=0,ignored=0;if(!VirtualProtect((void*)a,p.len,PAGE_EXECUTE_READWRITE,&old))return false;memcpy((void*)a,install?next:p.original,p.len);FlushInstructionCache(GetCurrentProcess(),(void*)a,p.len);VirtualProtect((void*)a,p.len,old,&ignored);return true;}
struct Node{U key,kind,flags,aux;B option,pad[7];P children;uint16_t count,cap;U reserved;P items;uint16_t itemCount,itemCap;U tail;};
bool paintRoot(U h){switch(h){case 0x45080836:case 0xd18d0714:case 0xfdb508cb:case 0x96853611:case 0x5a3d8325:case 0xa19592cc:case 0xd552ef06:case 0x5e9867f7:case 0xe3bfb1ac:return true;default:return false;}}
void discover(P p,bool inPaint,unsigned depth,std::unordered_set<P>&seen,const std::unordered_set<U>&live,std::unordered_set<U>&candidates,unsigned&added){if(depth>16||seen.size()>4096||!seen.insert(p).second)return;Node n{};if(!get(p,n)||n.count>512||(!n.children&&n.count))return;inPaint=inPaint||paintRoot(n.key)||paintRoot(n.aux);if(inPaint){U slot=n.aux?n.aux:n.key;if((n.kind==0xa22dc76e||n.kind==0xf797a3d8||n.kind==0x2587fed1)&&live.count(slot)&&candidates.insert(slot).second)++added;}for(unsigned i=0;i<n.count;i++){P child=0;if(get(n.children+8ull*i,child))discover(child,inPaint,depth+1,seen,live,candidates,added);}}
void run(){
 if(getGameVersion()!=0x6AF783D4)return;P db=0,arena=0,off=0;U count=0;
 for(int t=0;t<80;t++){base=(P)getGameBase();if(base&&get(base+0xab83eb8,db)&&db&&get(base+0xab83ec0,arena)&&arena&&get(db+0x14,count)&&count>1000&&count<100000&&get(db+0x18,off)&&off)break;scriptWait(250);}
 if(!off||count<1000||count>100000)return;std::vector<U> offsets(count);if(!read(off,offsets.data(),count*4ull))return;
 // Script categories are verified by f_549D80; add actual metadata slots found from named paint items. Exclude generic liveries/body/engine.
 constexpr U categories[]={0x1b060a0c,0x45080836,0xfdb508cb,0x96853611,0x5a3d8325,0xa19592cc,0xd552ef06,0x5e9867f7,0xd18d0714,0x32a87bf6,0xe3bfb1ac};
 std::unordered_set<U> candidates(std::begin(categories),std::end(categories)),seeds(std::begin(paintSeeds),std::end(paintSeeds)),live; candidates.insert(std::begin(namedPaintSlots),std::end(namedPaintSlots));
 constexpr U finishIds[]={0x02961940,0x30f075f4,0x575ec2d0,0x1e51d0b7,0xcda82f61,0xee67f23c,0x8eadb60d,0xec0970c3,0xc51e9faa,0xb4a7b299,0x7de21476,0x4b0f5278,0xc9f1dd2d};
 std::unordered_set<U> finishSeeds(std::begin(finishIds),std::end(finishIds));
 std::unordered_map<U,std::unordered_set<U>> finishSlots;
 unsigned found=0;for(U o:offsets){if(!o)continue;P r=arena+o,m=0;B k=0;U h=0,s=0,ui=0;if(get(r+0x19,k)&&k==1&&get(r+0x10,m)&&m&&get(r+0x20,h)&&get(m+0xc,s)&&s){live.insert(s);get(m+0x10,ui);if(finishSeeds.count(h))finishSlots[s].insert(h);if(finishSeeds.count(ui))finishSlots[s].insert(ui);if(seeds.count(h)||seeds.count(ui)){candidates.insert(s);++found;}}}
 unsigned finishAdded=0;for(const auto& f:finishSlots){if(f.second.size()>=2&&candidates.insert(f.first).second)++finishAdded;char b[128];snprintf(b,sizeof(b),"GaragePaintStock: finish slot=%08X distinct known finish IDs=%zu",f.first,f.second.size());logLine(b);}
 // This is the actual Suspension Kits slot explicitly singled out by f_54AC76.
 // It keeps the vehicle kit membership and exact slot equality tests; only the store-mask branches are widened.
 const bool kitIncluded=live.count(0x8a4a3454)!=0;
 // A composite kit can be obtained through this native slot even if it is not a kind-1 item.
 candidates.insert(0x8a4a3454);
 unsigned added=0;P tree=0,types=0;uint16_t nt=0;if(get(base+0xabb8e50,tree)&&tree&&get(tree+0x10,types)&&types&&get(tree+0x18,nt)&&nt<512){for(unsigned i=0;i<nt;i++){P t=types+40ull*i,roots=0;U key=0;uint16_t nr=0;if(!get(t,key)||(key!=0x497f3bbe&&key!=0x676bdeec)||!get(t+8,roots)||!get(t+0x10,nr)||nr>512)continue;std::unordered_set<P> seen;for(unsigned j=0;j<nr;j++){P root=0;if(get(roots+8ull*j,root))discover(root,false,0,seen,live,candidates,added);}}}char info[120];snprintf(info,sizeof(info),"GaragePaintStock: discovered %u extra paint menu slot queries",added);logLine(info);
 if(found<10){logLine("GaragePaintStock: paint seed validation failed");return;}
 char extra[160];snprintf(extra,sizeof(extra),"GaragePaintStock: %u finish slots newly identified, suspension kit slot kind-1 record=%d",finishAdded,int(kitIncluded));logLine(extra);
 std::vector<U> slots;for(U h:candidates)if(live.count(h)||h==0x8a4a3454)slots.push_back(h);std::sort(slots.begin(),slots.end());if(slots.empty()||slots.size()>128)return;
 for(auto&p:patches)if(!prepare(p,slots)){logLine("GaragePaintStock: collector signature mismatch or allocation failed; no patch");return;}
 unsigned n=0;for(auto&p:patches){if(!write(p,true)){while(n)write(patches[--n],false);logLine("GaragePaintStock: patch failed; rolled back");return;}++n;}
 char msg[160];snprintf(msg,sizeof(msg),"GaragePaintStock: %u verified paint seeds, %zu live paint/kit slots, 3 exact-slot stock checks; other slots unchanged",found,slots.size());logLine(msg);
 for(;;)scriptWait(1000);
}
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,LPVOID){if(reason==DLL_PROCESS_ATTACH){DisableThreadLibraryCalls(h);scriptRegister(h,run);}return TRUE;}

