#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#include <array>
#include <unordered_map>
#include "stance-dev/StanceProducts.h"
#include "stance-dev/CamberPresets.h"
extern "C" {
__declspec(dllimport) void scriptRegister(HMODULE,void(*)());
__declspec(dllimport) void scriptWait(DWORD);
__declspec(dllimport) uint32_t getGameVersion();
__declspec(dllimport) void* getGameBase();
__declspec(dllimport) void logLine(const char*);
__declspec(dllimport) void nativeInit(uint64_t);
__declspec(dllimport) void nativePush64(uint64_t);
__declspec(dllimport) uint64_t* nativeCall();
}
namespace {
using namespace stance_products;
using P=uintptr_t; using S=uint16_t; using Byte=unsigned char;
using Ui=Row<12>; using Price=Row<8>;
static_assert(sizeof(Ui)==48&&sizeof(Price)==32);
static_assert(presets[22].sku==targetSKU);
volatile LONG tick=0,published=0,pilotReady=0;
Byte pilotUnlockFlags[presetCount]{};
void note(const char* s){logLine(s);}
bool read(P p,void* out,size_t size){SIZE_T got=0;return p>=0x10000&&p<=0x00007fffffffffffULL&&size&&ReadProcessMemory(GetCurrentProcess(),(void*)p,out,size,&got)&&got==size;}
template<typename T> bool get(P p,T& x){return read(p,&x,sizeof(x));}
bool writable(P p,size_t n){MEMORY_BASIC_INFORMATION m{};if(!VirtualQuery((void*)p,&m,sizeof(m))||m.State!=MEM_COMMIT||(m.Protect&PAGE_GUARD))return false;DWORD v=m.Protect&255;return p+n<=(P)m.BaseAddress+m.RegionSize&&(v==PAGE_READWRITE||v==PAGE_WRITECOPY||v==PAGE_EXECUTE_READWRITE||v==PAGE_EXECUTE_WRITECOPY);}
struct Ref{P field=0,data=0;S count=0,capacity=0;};
bool ref(P field,Ref& r){r.field=field;return get(field,r.data)&&r.data&&get(field+8,r.count)&&get(field+10,r.capacity)&&r.count>1000&&r.count<65535;}
bool matches(const Ref&r){Ref n;return ref(r.field,n)&&n.data==r.data&&n.count==r.count&&n.capacity==r.capacity;}
struct Source{P a=0,b=0;Ref r[5]{};};
bool source(P base,Source& s){return get(base+0xabb9aa8,s.a)&&s.a&&get(base+0xabb75a0,s.b)&&s.b&&ref(s.a+0x18,s.r[0])&&ref(s.a+0x30,s.r[1])&&ref(s.b+0x58,s.r[2])&&ref(s.b+0x110,s.r[3])&&ref(s.a+0x90,s.r[4]);}
bool stable(const Source& s){for(const auto&r:s.r)if(!matches(r))return false;return true;}
bool equal(const Source&a,const Source&b){if(a.a!=b.a||a.b!=b.b)return false;for(int i=0;i<5;i++)if(a.r[i].field!=b.r[i].field||a.r[i].data!=b.r[i].data||a.r[i].count!=b.r[i].count||a.r[i].capacity!=b.r[i].capacity)return false;return true;}
template<class T> bool snapshot(const Ref&r,std::vector<T>&v){v.resize(r.count);if(!read(r.data,v.data(),v.size()*sizeof(T))||!matches(r)||!sorted(v))return false;return true;}
// Only the single chosen real catalog part may acquire the new alias. It is not applied to a car by this plugin.
bool targetMetadata(P base,P (&result)[presetCount]){P db=0,arena=0,offs=0;U count=0;if(!get(base+0xab83eb8,db)||!db||!get(base+0xab83ec0,arena)||!arena||!get(db+0x14,count)||count<1000||count>100000||!get(db+0x18,offs)||!offs)return false;
 std::vector<U> offsets(count);if(!read(offs,offsets.data(),count*sizeof(U)))return false;
 std::unordered_map<U,size_t> wanted;wanted.reserve(presetCount);for(size_t i=0;i<presetCount;++i)if(!wanted.emplace(presets[i].raw,i).second)return false;
 size_t examined=0;for(U offset:offsets){if(++examined%4096==0)scriptWait(0);if(!offset)continue;P row=arena+offset;U raw=0;if(!get(row+0x20,raw))continue;auto it=wanted.find(raw);if(it==wanted.end())continue;
  size_t i=it->second;P m=0;Byte kind=0;U slot=0,alias=0,metaRaw=0;if(!get(row+0x19,kind)||kind!=1||!get(row+0x10,m)||!m||!get(m+8,metaRaw)||metaRaw!=raw||!get(m+12,slot)||slot!=presets[i].slot||!get(m+16,alias)||alias||result[i])return false;result[i]=m;
 }
 for(auto m:result)if(!m)return false;return true;
}
// Long-lived storage is allocated ahead of publication. Never free any storage after publication,
// because readers can retain addresses until the game shuts down.
struct Allocation{P data=0;size_t size=0;};
struct Pool{std::vector<Allocation> blocks;bool committed=false;~Pool(){if(!committed)for(auto&x:blocks)VirtualFree((void*)x.data,0,MEM_RELEASE);}P copy(const void*p,size_t n){P a=(P)VirtualAlloc(nullptr,n,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);if(!a)return 0;blocks.push_back({a,n});memcpy((void*)a,p,n);return a;}};
template<class T> P retain(Pool& p,const std::vector<T>& v){return p.copy(v.data(),v.size()*sizeof(T));}
P unpack(const U* a){P p=0;memcpy(&p,a,8);return p;}void pack(U* a,P p){memcpy(a,&p,8);}
// Verify original exact profile, preserving the source price rules and data pointers.
bool makeUiPrice(const std::vector<Ui>& ui,const std::vector<Price>& prices,Pool& pool,Ui& out,Price& pr,U sku,U labelKey,U descriptionKey){
 if(contains(ui,sku)||contains(prices,sku))return false;auto* old=unique(ui,templateSKU);auto* price=unique(prices,templateSKU);if(!old||!price)return false;
 if((*old)[2]!=templateSKU||(*old)[1]||(*old)[3]||(*old)[6]!=0x00020002||(*old)[7]||(*old)[8]||(*old)[9]||(*old)[10]||(*old)[11])return false;
 if((*price)[2]!=templateSKU||(*price)[1]||(*price)[3]||(*price)[6]!=0x00010001||(*price)[7])return false;
 U priceFirst[2]{};if(!read(unpack(price->data()+4),priceFirst,sizeof(priceFirst))||priceFirst[0]==templateSKU||priceFirst[1]==templateSKU||priceFirst[0]==templateRaw||priceFirst[1]==templateRaw)return false;
 struct Label{U type,zero;P values;S count,cap;U tail;};static_assert(sizeof(Label)==24);Label labels[2]{};
 if(!read(unpack(old->data()+4),labels,sizeof(labels)))return false;
 if(labels[0].type!=0x73186832||labels[1].type!=0x1e32a1bb)return false;
 for(auto&l:labels){U text=0;if(l.zero||l.count!=1||l.cap!=1||l.tail||!get(l.values,text)||text!=0xef68d23b)return false;}
 P labelValue=pool.copy(&labelKey,sizeof(labelKey)),descriptionValue=pool.copy(&descriptionKey,sizeof(descriptionKey));if(!labelValue||!descriptionValue)return false;labels[0].values=labelValue;labels[1].values=descriptionValue;P labelRows=pool.copy(labels,sizeof(labels));if(!labelRows)return false;
 out=*old;out[0]=out[2]=sku;pack(out.data()+4,labelRows);
 pr=*price;pr[0]=pr[2]=sku;return true;
}
bool makeNested(Product& p,Pool& pool,U sku){U options=0,extra[24]{},component[4]{},classKey=0;
 if(!get(unpack(p.item.data()+8),options)||options!=templateSKU||!read(unpack(p.extra.data()+6),extra,sizeof(extra))||!read(unpack(p.def.data()+18),component,sizeof(component))||!get(unpack(p.def.data()+2),classKey)||classKey!=p.def[5])return false;
 if(extra[0]!=0x82f1e033||extra[12]!=0xc96fec6b||extra[1]!=1||extra[13]!=1||extra[2]!=0x537ee473||extra[14]!=0x537ee473||component[0]!=1||component[1]||component[2]!=0xd7e2d44a||component[3])return false;
 options=sku;P p1=pool.copy(&options,4),p2=pool.copy(extra,sizeof(extra)),p3=pool.copy(component,sizeof(component));if(!p1||!p2||!p3)return false;
 pack(p.item.data()+8,p1);pack(p.extra.data()+6,p2);pack(p.def.data()+18,p3);return true;
}
bool publish(P base,const Source& s){
 if(InterlockedCompareExchange(&tick,0,0))return false;
 Tables t;std::vector<Ui> ui;std::vector<Price> prices;
 if(!snapshot(s.r[0],t.item)||!snapshot(s.r[1],t.extra)||!snapshot(s.r[2],t.def)||!snapshot(s.r[3],ui)||!snapshot(s.r[4],prices)){note("GarageStanceRegister: failed stable table snapshot");return false;}
 Product p;if(!build(t,p)){note("GarageStanceRegister: template profile or key collision; skipped");return false;}
 // The real raw part was verified on this exact build in prior live sessions.
 // Do not require the part database to load before the inventory: this pilot never writes its alias.
 Pool pool;Tables shadow=t;
 for(const auto& preset:presets){
  Product row=p;row.item[0]=row.item[2]=row.extra[0]=row.extra[4]=row.def[0]=row.def[4]=preset.sku;row.def[12]=preset.raw;
  Ui newUi{};Price newPrice{};if(!makeNested(row,pool,preset.sku)||!makeUiPrice(ui,prices,pool,newUi,newPrice,preset.sku,preset.label,preset.descriptionLabel)||!add(shadow.item,row.item)||!add(shadow.extra,row.extra)||!add(shadow.def,row.def)||!add(ui,newUi)||!add(prices,newPrice)){note("GarageStanceRegister: multi-preset catalog staging failed; no writes");return false;}
 }
 for(const auto& ref:s.r)if(ref.count>65535-presetCount)return false;
 P arrays[]={retain(pool,shadow.item),retain(pool,shadow.extra),retain(pool,shadow.def),retain(pool,ui),retain(pool,prices)};
 for(P a:arrays)if(!a){note("GarageStanceRegister: preallocation failed");return false;}
 Source current{};if(!source(base,current)||!equal(s,current)||!stable(s)||InterlockedCompareExchange(&tick,0,0)){note("GarageStanceRegister: startup window closed or another catalog mod changed the tables; skipped");return false;}
 for(const auto&r:s.r)if(!writable(r.field,12)){note("GarageStanceRegister: table header not writable; skipped");return false;}
 // Publish exactly one record per table. All data is prepared and all guards are checked first.
 // The original arrays remain allocated. Keep the alias unset until native verification on the game thread.
 pool.committed=true;
 for(int i=0;i<5;i++){
  InterlockedExchangePointer((void*volatile*)s.r[i].field,(void*)arrays[i]);
  // If capacity is a real atArray capacity, keep the count/capacity invariant. Unknown zero/opaque capacity is untouched.
  if(s.r[i].capacity>=s.r[i].count)InterlockedExchange16((volatile SHORT*)(s.r[i].field+10),(SHORT)(s.r[i].count+presetCount));
  InterlockedExchange16((volatile SHORT*)(s.r[i].field+8),(SHORT)(s.r[i].count+presetCount));
 }
 InterlockedExchange(&published,1);note("GarageStanceRegister: expanded original stance preset SKUs published to five global tables BEFORE first plugin script tick; alias not yet assigned");return true;
}
DWORD WINAPI startup(void*){ULONGLONG start=GetTickCount64();Source prior{};unsigned ready=0;
 // Slow archive loads can exceed three minutes. Still stop immediately at the first script tick.
 while(GetTickCount64()-start<900000){
  if(InterlockedCompareExchange(&tick,0,0)){note("GarageStanceRegister: first script tick reached before safe early publication; no writes");return 0;}
  P base=(P)getGameBase();Source s{};if(base&&getGameVersion()==0x6af783d4&&source(base,s)){
   if(equal(s,prior))++ready;else{ready=0;prior=s;}
   if(ready>=3){char b[160];snprintf(b,sizeof(b),"GarageStanceRegister: five tables stable after %llu ms",(unsigned long long)(GetTickCount64()-start));note(b);publish(base,s);return 0;}
  }else ready=0;
  Sleep(25);
 }
 note("GarageStanceRegister: startup timed out without publication");return 0;}
bool nativeBool(uint64_t id,U key){nativeInit(id);nativePush64(key);nativePush64(0);auto*r=nativeCall();return r&&r[0]!=0;}
// The game has a separate unlock hash map. We hold an independent byte of flags for exactly our
// verified SKU, and expose it only for that exact map/key. No original unlock row is altered.
struct Hook{P address=0;std::vector<Byte> before,after;P stub=0;};
void bytes(std::vector<Byte>&v,const void*p,size_t n){auto b=(const Byte*)p;v.insert(v.end(),b,b+n);}
void absJump(std::vector<Byte>&v,P p){const Byte op[]={0xff,0x25,0,0,0,0};bytes(v,op,sizeof(op));bytes(v,&p,8);}
void immRax(std::vector<Byte>&v,P value){const Byte op[]={0x48,0xb8};bytes(v,op,2);bytes(v,&value,8);}
bool finishHook(Hook& h,std::vector<Byte>&code){
 if(code.empty()||code.size()>65536)return false;size_t pages=(code.size()+4095)&~size_t(4095);h.stub=(P)VirtualAlloc(nullptr,pages,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);if(!h.stub)return false;
 memcpy((void*)h.stub,code.data(),code.size());DWORD old=0;if(!VirtualProtect((void*)h.stub,pages,PAGE_EXECUTE_READ,&old))return false;
 FlushInstructionCache(GetCurrentProcess(),(void*)h.stub,code.size());absJump(h.after,h.stub);h.after.resize(h.before.size(),0x90);return true;
}
bool matchesBytes(P p,const std::vector<Byte>&v){std::vector<Byte>b(v.size());return read(p,b.data(),b.size())&&b==v;}
bool swapCode(const Hook& h,bool forward){const auto& from=forward?h.before:h.after;const auto& to=forward?h.after:h.before;if(!matchesBytes(h.address,from))return false;DWORD old=0;
 if(!VirtualProtect((void*)h.address,to.size(),PAGE_EXECUTE_READWRITE,&old))return false;memcpy((void*)h.address,to.data(),to.size());FlushInstructionCache(GetCurrentProcess(),(void*)h.address,to.size());DWORD discard=0;VirtualProtect((void*)h.address,to.size(),old,&discard);return matchesBytes(h.address,to);
}
// Read source flags via the exact open-addressed map observed in the running build. No map writes.
bool originalFlags(P base,Byte& flags){P obj=0,rows=0;U cap=0,used=0;if(!get(base+0xa922f90,obj)||!obj||!get(obj,cap)||cap<1024||cap>1048576||(cap&(cap-1))||!get(obj+4,used)||used>=cap||!get(obj+8,rows)||!rows)return false;
 for(U i=templateSKU&(cap-1),n=0;n<256;++n,i=(i+1)&(cap-1)){U key=0;P flagsPtr=0;if(!get(rows+16ull*i,key)||!key)return false;if(key==templateSKU)return get(rows+16ull*i+8,flagsPtr)&&get(flagsPtr,flags)&&(flags&6)==6;}
 return false;
}
bool installUnlock(P base){Byte sourceFlags=0;if(!originalFlags(base,sourceFlags))return false;for(auto& f:pilotUnlockFlags)f=sourceFlags&6; // unlocked + visible, no other state inherited
 Hook valid{base+0x15003e0,{0x56,0x53,0x85,0xd2,0x74,0x78,0x83,0x79,0x04,0x00,0x74,0x76,0x44,0x8b,0x09},{},0};
 Hook lookup{base+0x93e950,{0x56,0x57,0x53,0x48,0x83,0xec,0x20,0x48,0x8d,0x71,0x28,0x48,0x89,0xcb},{},0};
 if(!matchesBytes(valid.address,valid.before)||!matchesBytes(lookup.address,lookup.before)){note("GarageStanceRegister: existing unlock hook conflict; no patches");return false;}
 auto buildStub=[&](Hook& h,bool isValid){std::vector<Byte> c;
  immRax(c,base+0xa922f90);const Byte cmpMap[]={0x48,0x3b,0x08,0x0f,0x85};bytes(c,cmpMap,sizeof(cmpMap));size_t skip=c.size();const U zero=0;bytes(c,&zero,4);
  // Balanced exact-key decision tree: misses and matches take logarithmic comparisons, not a full scan.
  std::vector<size_t> order(presetCount),misses;for(size_t i=0;i<presetCount;++i)order[i]=i;
  std::sort(order.begin(),order.end(),[](size_t x,size_t y){return presets[x].sku<presets[y].sku;});
  for(size_t i=1;i<order.size();++i)if(presets[order[i-1]].sku==presets[order[i]].sku)return false;
  auto patchRel=[&](size_t at,size_t dst){int32_t rel=(int32_t)(dst-at-4);memcpy(c.data()+at,&rel,4);};
  auto emit=[&](auto&& self,size_t lo,size_t hi)->void{
   if(lo==hi){c.push_back(0xe9);misses.push_back(c.size());bytes(c,&zero,4);return;}
   size_t mid=lo+(hi-lo)/2,i=order[mid];const Byte cmp[]={0x81,0xfa};bytes(c,cmp,2);bytes(c,&presets[i].sku,4);c.push_back(0x75);
   if(isValid){const Byte yes[]={6,0xb8,1,0,0,0,0xc3};bytes(c,yes,sizeof(yes));}else{c.push_back(11);immRax(c,(P)&pilotUnlockFlags[i]);c.push_back(0xc3);}
   const Byte jb[]={0x0f,0x82};bytes(c,jb,2);size_t left=c.size();bytes(c,&zero,4);
   self(self,mid+1,hi);patchRel(left,c.size());self(self,lo,mid);
  };emit(emit,0,order.size());size_t original=c.size();patchRel(skip,original);for(size_t at:misses)patchRel(at,original);
  if(isValid){const Byte a[]={0x56,0x53,0x85,0xd2,0x75,14};bytes(c,a,sizeof(a));absJump(c,h.address+0x7e);const Byte b[]={0x83,0x79,4,0,0x75,14};bytes(c,b,sizeof(b));absJump(c,h.address+0x82);const Byte d[]={0x44,0x8b,0x09};bytes(c,d,3);}else bytes(c,h.before.data(),h.before.size());
  absJump(c,h.address+h.before.size());return finishHook(h,c);
 };
 if(!buildStub(valid,true)||!buildStub(lookup,false)||!matchesBytes(valid.address,valid.before)||!matchesBytes(lookup.address,lookup.before))return false;
 if(!swapCode(valid,true))return false;if(!swapCode(lookup,true)){swapCode(valid,false);return false;}
 bool all=true;size_t verified=0;for(const auto& p:presets){all=all&&nativeBool(0xa690db2a8556e584ULL,p.sku)&&nativeBool(0x8a50f6947a775eb4ULL,p.sku)&&nativeBool(0x49fbf18a3b499f38ULL,p.sku);if(!all)break;if(++verified%32==0)scriptWait(0);}
 if(!all||!nativeBool(0x8a50f6947a775eb4ULL,templateSKU)||!nativeBool(0x49fbf18a3b499f38ULL,templateSKU)){
  swapCode(lookup,false);swapCode(valid,false);note("GarageStanceRegister: synthetic unlock validation failed; restored original functions");return false;
 }
 note("GarageStanceRegister: independent runtime SKU unlock valid, visible and unlocked; original control unchanged");return true;
}
U aliasNative(U raw){nativeInit(0x84df289bc5755c43ULL);nativePush64(raw);auto*r=nativeCall();return r?(U)r[0]:0;}
bool installAlias(P base){
 P metadata[presetCount]{};if(!targetMetadata(base,metadata))return false;
 for(size_t i=0;i<presetCount;++i){if(!writable(metadata[i]+16,4)||aliasNative(presets[i].raw)!=0)return false;if((i+1)%64==0)scriptWait(0);}
 auto h=GetModuleHandleW(L"ViceHook.dll");using Set=BOOL(*)(U,const char*);using Get=int(*)(U,char*,int);auto set=(Set)GetProcAddress(h,"textLabelSet");auto getLabel=(Get)GetProcAddress(h,"textLabelGet");if(!set||!getLabel)return false;
 for(size_t i=0;i<23;++i){const auto& p=presets[i];char name[64]{};if(!set(p.label,p.title)||getLabel(p.label,name,sizeof(name))<=0||strcmp(name,p.title))return false;char desc[160]{};if(!set(p.descriptionLabel,p.description)||getLabel(p.descriptionLabel,desc,sizeof(desc))<=0||strcmp(desc,p.description))return false;
  // Raw metadata also has a dedicated source label. Supply it only if the game has no text, never overwrite an existing label.
  char existing[512]{};if(getLabel(p.sourceLabel,existing,sizeof(existing))<=0)set(p.sourceLabel,p.title);
 }
 size_t installed=0;for(;installed<presetCount;++installed){if(InterlockedCompareExchange((volatile LONG*)(metadata[installed]+16),(LONG)presets[installed].sku,0)!=0)break;}
 bool ok=installed==presetCount;for(size_t i=0;i<installed;++i)if(aliasNative(presets[i].raw)!=presets[i].sku)ok=false;
 if(!ok){for(size_t i=0;i<installed;++i)InterlockedCompareExchange((volatile LONG*)(metadata[i]+16),0,(LONG)presets[i].sku);return false;}
 note("GarageStanceRegister: native raw-to-SKU mappings verified for expanded stance catalog; other parts unchanged");return true;
}
void run(){InterlockedExchange(&tick,1);if(getGameVersion()!=0x6af783d4)return;if(!InterlockedCompareExchange(&published,0,0)){note("GarageStanceRegister: global registration not activated; normal garage unchanged");return;}
 bool valid=nativeBool(0x77ccc02e92a2ae4eULL,targetSKU),control=nativeBool(0x77ccc02e92a2ae4eULL,templateSKU),visible=nativeBool(0x8a50f6947a775eb4ULL,targetSKU),unlocked=nativeBool(0x49fbf18a3b499f38ULL,targetSKU);
 char b[180];snprintf(b,sizeof(b),"GarageStanceRegister: native verification new valid=%d original valid=%d visible=%d unlocked=%d; no purchase or menu",valid,control,visible,unlocked);note(b);
 if(!valid||!control){note("GarageStanceRegister: key validation failed; no garage injection");return;}
 P base=(P)getGameBase();if(!installUnlock(base)||!installAlias(base)){note("GarageStanceRegister: unlock/alias validation failed; no garage injection");return;}
 size_t checked=0;for(const auto& p:presets){if(!nativeBool(0x77ccc02e92a2ae4eULL,p.sku)){note("GarageStanceRegister: a preset SKU failed verification; no menu injection");return;}if(++checked%64==0)scriptWait(0);}
 // Buyable award and award-definition checks from the actual purchase path. One startup line,
 // no nativeWatch, no polling, no artificial result overrides or purchase side effects.
 U lift=0;for(const auto&p:presets)if(p.slot==0xe6de018f){lift=p.sku;break;}
 auto status=[](U sku){return (nativeBool(0xc05bddebb318acdfULL,sku)?1u:0u)|(nativeBool(0xb3f7481910dab0e5ULL,sku)?2u:0u);};
 char purchase[192];snprintf(purchase,sizeof(purchase),"GarageStanceRegister: purchase award gates (bit0=buyable,bit1=definition) diameter=%u camber=%u lift=%u",status(templateSKU),status(targetSKU),lift?status(lift):0);note(purchase);
 InterlockedExchange(&pilotReady,1);note("GarageStanceRegister: 449 stance SKUs ready for independent native menu experiment; purchase not validated");
}
}
extern "C" __declspec(dllexport) LONG GarageStancePilotReady(){return InterlockedCompareExchange(&pilotReady,0,0);}
BOOL WINAPI DllMain(HINSTANCE self,DWORD why,LPVOID){if(why==DLL_PROCESS_ATTACH){DisableThreadLibraryCalls(self);scriptRegister(self,run);HANDLE t=CreateThread(nullptr,0,startup,nullptr,0,nullptr);if(t)CloseHandle(t);}return TRUE;}
