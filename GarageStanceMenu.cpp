#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include <unordered_set>
#include <unordered_map>
#include <array>
#include <algorithm>
#include "stance-dev/StanceProducts.h"
#include "stance-dev/CamberPresets.h"
extern "C" {
__declspec(dllimport) void scriptRegister(HMODULE,void(*)());
__declspec(dllimport) void scriptWait(DWORD);
__declspec(dllimport) uint32_t getGameVersion();
__declspec(dllimport) void* getGameBase();
__declspec(dllimport) void logLine(const char*);
}
namespace {
using P=uintptr_t;using U=uint32_t;using S=uint16_t;using B=unsigned char;
// Menu tree and player garage category keys confirmed by shared script f_936047 / f_3A04E5.
constexpr U wheelMenu=0xA8994901,performance=0x784F9A50,modRoot=0x3CCEB8F5,rims=0x5FBD8E4D,suspension=0xE6DE018F,suspensionKits=0x8A4A3454,rimStyle=0x8B728E2F,rimSize=0x39D5E253,wheelKits=0xE1351513;
struct Stance {U slot;const char* title;U folderKey;const char* folderTitle;};
constexpr Stance stance[]={
 { 0x22102152, "Camber", 0x3462160E, "Camber" },
 { 0xf75a745a, "Front Camber", 0xF5BF1D10, "Front Camber" },
 { 0x96c92330, "Rear Camber", 0x5F5E15F6, "Rear Camber" },
 { 0x2709d15c, "Wheel Spacing", 0xE065A3CB, "Wheel Spacing" },
 { 0x45331854, "Front Wheel Spacing", 0xFB5357AB, "Front Wheel Spacing" },
 { 0x7c20a488, "Rear Wheel Spacing", 0x7EAF4B4D, "Rear Wheel Spacing" },
 { 0x6132676b, "Rim Offset", 0x1F50338A, "Rim Offset" },
 { 0x53c722e4, "Front Rim Offset", 0xBDD8B00E, "Front Rim Offset" },
 { 0x3db98196, "Rear Rim Offset", 0x7330D1E7, "Rear Rim Offset" },
 { 0xaff34718, "Wheel Width", 0xC5962FD7, "Wheel Width" },
 { 0x5b3d6626, "Front Wheel Width", 0x700A9CEA, "Front Wheel Width" },
 { 0x3e67c803, "Rear Wheel Width", 0x7656F856, "Rear Wheel Width" },
 { 0xc603838c, "Front Rim Diameter", 0x19EC8522, "Front Rim Diameter" },
 { 0x8cbb1281, "Rear Rim Diameter", 0x971D8108, "Rear Rim Diameter" },
 { 0xe6de018f, "Ride Height", 0x526DE07B, "Lift / Lower" },
 { 0x5dabd1fe, "Front Ride Height", 0xA3EF88DD, "Front Lift / Lower" },
 { 0xd2ba6a19, "Rear Ride Height", 0x4CA8AD6C, "Rear Lift / Lower" }
};
constexpr size_t N=sizeof(stance)/sizeof(*stance);
#include "CrossShopCosmeticSlots.inc"
struct Node {U key,kind,flags,aux;B option,pad[7];P children;S count,cap;U reserved;P items;S itemCount,itemCap;U tail;};
static_assert(sizeof(Node)==0x38 && offsetof(Node,children)==0x18 && offsetof(Node,items)==0x28);
P base=0;using Alloc=void*(*)(U,size_t);using SetLabel=BOOL(*)(U,const char*);using GetLabel=int(*)(U,char*,int);SetLabel setLabel=nullptr;GetLabel getLabel=nullptr;
bool read(P p,void*out,size_t n){SIZE_T got=0;return p>=0x10000&&p<=0x00007fffffffffffULL&&n&&ReadProcessMemory(GetCurrentProcess(),(void*)p,out,n,&got)&&got==n;}
template<class T>bool get(P p,T&v){return read(p,&v,sizeof(v));}
bool writeable(P p,size_t n){MEMORY_BASIC_INFORMATION m{};if(!VirtualQuery((void*)p,&m,sizeof(m))||m.State!=MEM_COMMIT||(m.Protect&PAGE_GUARD))return false;DWORD x=m.Protect&255;return p+n<=(P)m.BaseAddress+m.RegionSize&&(x==PAGE_READWRITE||x==PAGE_EXECUTE_READWRITE||x==PAGE_WRITECOPY||x==PAGE_EXECUTE_WRITECOPY);}
P alloc(size_t bytes){__try{return (P)((Alloc)(base+0x4d9c140))(8,bytes);}__except(EXCEPTION_EXECUTE_HANDLER){return 0;}}
// The native walker only checks the child pointer and u16 count at +18/+20. Header fields can contain opaque hashes.
bool node(P p,Node&n){return get(p,n)&&n.count<=512&&(!n.count||n.children);}
// Shared script f_0FF432 is the actual conversion from raw type hash to menu kind.
int kindOf(const Node& n){if(n.flags&0x10)return 2;switch(n.kind){case 0xa22dc76e:case 0xf797a3d8:return 5;case 0x2587fed1:return 4;case 0xfa84c3fc:return 3;case 0xbaee5c24:case 0x70734fa0:return 2;case 0x89ba4f9a:case 0x91b9f983:case 0xa27ff712:case 0xb9fde434:case 0xe19a81a6:case 0x370808f1:case 0x5ab69bd4:case 0x64e8976a:return 1;default:return -1;}}
bool resembles(const Node& n,U h){return n.key==h||n.aux==h||n.flags==h;}

bool children(const Node& n,std::vector<P>& data){data.resize(n.count);return !n.count||read(n.children,data.data(),size_t(n.count)*8);}
struct Tree{U type=0;std::vector<P> roots;P wheels=0;bool perf=false,mod=false,hasRims=false;unsigned wheelSignals=0,leaves=0;std::unordered_set<P> seen;std::unordered_set<U> keys;};
void walk(P p,unsigned depth,Tree&t){if(depth>16||t.seen.size()>4096||!t.seen.insert(p).second)return;Node n{};if(!node(p,n))return;t.keys.insert(n.key);if(resembles(n,wheelMenu)&&n.count)t.wheels=p;if(resembles(n,performance))t.perf=true;if(resembles(n,modRoot))t.mod=true;if(kindOf(n)==5&&!n.count&&!n.itemCount)++t.leaves;if(resembles(n,rims)||resembles(n,rimStyle)||resembles(n,rimSize)||resembles(n,wheelKits)){t.hasRims=true;++t.wheelSignals;}std::vector<P> c;if(children(n,c))for(P ch:c)walk(ch,depth+1,t);}
// Confirm the native slot leaf is a zero-child, zero-item, no remapping node. Never clone arbitrary shop entries.
bool slotLeaf(const Node&n){return kindOf(n)==5&&n.key&&!n.count&&!n.itemCount;}
bool knownSlot(U h){return h==rims||h==0xbb36e0ee||h==0xcd3c05e8||h==0x85be39be||h==0xcdad26d9||h==suspension||h==suspensionKits||h==rimSize;}
bool slotTemplate(const Node&n){return slotLeaf(n)&&((!n.aux&&knownSlot(n.key))||knownSlot(n.aux));}
bool label(U h,const char*s){if(!setLabel||!getLabel||!setLabel(h,s))return false;char got[64]{};return getLabel(h,got,sizeof(got))>0&&!strcmp(got,s);}
constexpr U joaat(const char*s){U h=0;for(;*s;++s){unsigned char c=(unsigned char)*s;if(c>='A'&&c<='Z')c+=32;h+=c;h+=h<<10;h^=h>>6;}h+=h<<3;h^=h>>11;h+=h<<15;return h;}
constexpr U heading=joaat("garage_stance_custom_menu");
bool installChildren(P p,const Node&old,const std::vector<P>& next){
 if(next.size()<=old.count||next.size()>512||!writeable(p+0x18,0x10))return false;
 P fresh=alloc(next.size()*8);if(!fresh||!writeable(fresh,next.size()*8))return false;memcpy((void*)fresh,next.data(),next.size()*8);
 Node current{};if(!node(p,current)||current.children!=old.children||current.count!=old.count)return false;
 auto* live=(Node*)p;InterlockedExchangePointer((void*volatile*)&live->children,(void*)fresh);
 // The adjacent count and capacity are a packed uint16 pair in the tree's atArray.
 S capacity=old.cap;if(capacity>=old.count&&capacity<=512)InterlockedExchange16((volatile SHORT*)&live->cap,(SHORT)next.size());
 InterlockedExchange16((volatile SHORT*)&live->count,(SHORT)next.size());return true;
}
P makeLeaf(const Node&templ,const Stance&s){if(!label(s.slot,s.title))return 0;P p=alloc(sizeof(Node));if(!p||!writeable(p,sizeof(Node)))return 0;Node n=templ;n.key=s.slot;if(n.aux)n.aux=s.slot;n.children=0;n.count=n.cap=0;n.items=0;n.itemCount=n.itemCap=0;memcpy((void*)p,&n,sizeof(n));return p;}
// Clone the game's native Wheels subgroup and a verified type-5 leaf. The raw node format is confirmed by the native walker and script mapping.
unsigned patch(Tree&t,const std::unordered_set<U>&catalog,const std::unordered_set<U>&allSlots,bool& submenu){
 (void)allSlots; Node wheelKit{},templ{};P target=0;
 for(P p:t.seen){Node n{};if(!node(p,n))continue;if(n.key==wheelKits&&n.count&&n.count<100){wheelKit=n;target=p;}if(n.key==suspensionKits&&slotLeaf(n))templ=n;}
 if(!target||!templ.key){logLine("GarageStanceMenu: no validated Wheel Kits/Suspension Kits path");return 0;}
 std::vector<P> direct;if(!children(wheelKit,direct))return 0;std::unordered_set<U> present;for(P p:direct){Node n{};if(node(p,n)){present.insert(n.key);if(n.aux)present.insert(n.aux);}}
 unsigned n=0;for(const auto&s:stance)if(catalog.count(s.slot)&&!present.count(s.slot)){P leaf=makeLeaf(templ,s);if(leaf){direct.push_back(leaf);++n;}}
 if(n&&installChildren(target,wheelKit,direct)){submenu=false;return n;}return 0;
}
// Native shop item entries are 24-byte records; use the game's own entries rather than fabricate cross-model kits.
using Entry=std::array<B,24>;
U itemKey(const Entry&e){U k=0;memcpy(&k,e.data(),4);return k;}
bool entries(const Node&n,std::vector<Entry>&v){if(n.itemCount>4096||(!n.items&&n.itemCount))return false;v.resize(n.itemCount);return !n.itemCount||read(n.items,v.data(),v.size()*24);}
bool installItems(P p,const Node&old,const std::vector<Entry>&v){if(v.size()<=old.itemCount||v.size()>4096||!writeable(p+0x28,0x10))return false;P fresh=alloc(v.size()*24);if(!fresh||!writeable(fresh,v.size()*24))return false;memcpy((void*)fresh,v.data(),v.size()*24);Node cur{};if(!node(p,cur)||cur.items!=old.items||cur.itemCount!=old.itemCount)return false;auto* live=(Node*)p;InterlockedExchangePointer((void*volatile*)&live->items,(void*)fresh);if(old.itemCap>=old.itemCount&&old.itemCap<=4096)InterlockedExchange16((volatile SHORT*)&live->itemCap,(SHORT)v.size());InterlockedExchange16((volatile SHORT*)&live->itemCount,(SHORT)v.size());return true;}
// Pilot: only a genuinely purchasable original diameter slot, not synthetic SKUs.
// The newly named category is a native Wheels child; no input hook or overlay.
unsigned nativeDiameterPilot(Tree& t,unsigned validDiameter,bool& grouped){
 if(validDiameter<30||t.keys.count(heading))return 0;
 Node wheels{};std::vector<P> wheelChildren;
 if(!node(t.wheels,wheels)||wheels.key!=wheelMenu||kindOf(wheels)!=2||wheels.itemCount||!children(wheels,wheelChildren))return 0;
 // Live audit confirms actual original groups with one child and no parallel item table.
 // Clone their exact folder header rather than the Wheel Kits category (which has opaque item records).
 Node folder{},diameter{};bool foundFolder=false,foundDiameter=false;P diameterAddr=0;
 for(P q:wheelChildren){Node n{};if(!node(q,n))continue;
  if((n.key==0x1f70789a||n.key==0x50d7e3fe)&&kindOf(n)==1&&n.count==1&&!n.itemCount&&!n.aux&&!n.option&&!foundFolder){folder=n;foundFolder=true;}
  if(n.key==rimSize&&kindOf(n)==4&&!n.count&&n.itemCount==27&&!n.aux&&n.items){diameter=n;diameterAddr=q;foundDiameter=true;}
 }
 if(!foundFolder||!foundDiameter){logLine("GarageStancePilot: original no-item group or exact diameter list missing; skipped");return 0;}
 std::vector<Entry> originalItems;if(!entries(diameter,originalItems)||originalItems.size()!=27)return 0;
 // The diameter child is copied byte-for-byte, including its existing native item table.
 // It is not converted into a different leaf type and no inventory keys are invented.
 if(!label(heading,"Stance")){logLine("GarageStancePilot: text label registration failed; skipped");return 0;}
 P leafMem=alloc(sizeof(Node)),childMem=alloc(sizeof(P)),groupMem=alloc(sizeof(Node));
 if(!leafMem||!childMem||!groupMem||!writeable(leafMem,sizeof(Node))||!writeable(childMem,sizeof(P))||!writeable(groupMem,sizeof(Node)))return 0;
 Node group=folder;group.key=heading;group.children=childMem;group.count=group.cap=1;group.items=0;group.itemCount=group.itemCap=0;
 memcpy((void*)leafMem,&diameter,sizeof(diameter));memcpy((void*)childMem,&leafMem,sizeof(leafMem));memcpy((void*)groupMem,&group,sizeof(group));
  // The original garage visibility index is keyed by item/category hash. Keep the diameter category unique.
 // Replace its original position with Stance; the same original category remains accessible as a child.
 auto position=std::find(wheelChildren.begin(),wheelChildren.end(),diameterAddr);if(position==wheelChildren.end())return 0;*position=groupMem;
 if(!writeable(t.wheels+0x18,sizeof(P)))return 0;P fresh=alloc(wheelChildren.size()*sizeof(P));if(!fresh||!writeable(fresh,wheelChildren.size()*sizeof(P)))return 0;
 memcpy((void*)fresh,wheelChildren.data(),wheelChildren.size()*sizeof(P));Node current{};if(!node(t.wheels,current)||current.children!=wheels.children||current.count!=wheels.count)return 0;
 InterlockedExchangePointer((void*volatile*)&((Node*)t.wheels)->children,(void*)fresh);
 // Verify exact new hierarchy and unmodified original SKU list after publishing.
 Node actual{},child{};P link=0;bool ok=node(groupMem,actual)&&actual.key==heading&&actual.count==1&&get(actual.children,link)&&link==leafMem&&node(link,child)&&child.key==rimSize&&child.items==diameter.items&&child.itemCount==diameter.itemCount;
 char msg[200];snprintf(msg,sizeof(msg),"GarageStancePilot: moved original diameter under unique native folder=%08X [%s] using original folder=%08X raw-kind=%08X flags=%08X and %u original rim-diameter entries; source option=%u diameter option=%u",heading,ok?"verified":"verification failed",folder.key,folder.kind,folder.flags,diameter.itemCount,folder.option,diameter.option);logLine(msg);
 grouped=ok;return ok?1:0;
}
// A real SKU now exists. Append an independent Wheels group; no original categories are moved.
unsigned nativeCamberPilot(Tree& t,bool& grouped){
 using namespace stance_products;
 if(t.keys.count(heading)||t.keys.count(targetSlot))return 0;
 Node wheels{};std::vector<P> direct;if(!node(t.wheels,wheels)||wheels.key!=wheelMenu||kindOf(wheels)!=2||wheels.itemCount||!children(wheels,direct))return 0;
 Node folder{},leaf{};for(P q:direct){Node n{};if(!node(q,n))continue;if((n.key==0x1f70789a||n.key==0x50d7e3fe)&&kindOf(n)==1&&n.count==1&&!n.itemCount&&!n.aux&&!n.option&&!folder.key)folder=n;}
 for(P p:t.seen){Node n{};if(node(p,n)&&n.key==suspensionKits&&kindOf(n)==5&&!n.count&&!n.itemCount&&!n.aux&&!n.option){leaf=n;break;}}
 if(!folder.key||!leaf.key||!label(heading,"Stance")){logLine("GarageStanceMenu: valid native folder/leaf/label unavailable; no camber addition");return 0;}
 // Type-5 siblings are flattened into a common item list by shared f_936047.
 // Give each independent slot a unique type-1 category, with exactly one type-5 child.
 auto makeFolder=[&](U key,const std::vector<P>& cs)->P {
  if(cs.empty()||cs.size()>512)return 0;
  P list=alloc(cs.size()*sizeof(P)),group=alloc(sizeof(Node));
  if(!list||!group||!writeable(list,cs.size()*sizeof(P))||!writeable(group,sizeof(Node)))return 0;
  Node n=folder;n.key=key;n.children=list;n.count=n.cap=(S)cs.size();n.items=0;n.itemCount=n.itemCap=0;
  memcpy((void*)list,cs.data(),cs.size()*sizeof(P));memcpy((void*)group,&n,sizeof(n));return group;
 };
 std::unordered_set<U> reserved=t.keys;reserved.insert(heading);
 for(const auto& entry:stance)reserved.insert(entry.slot);
 for(const auto& entry:stance)if(!reserved.insert(entry.folderKey).second)return 0;
 std::vector<P> categories;
 for(const auto& entry:stance){
  if(t.keys.count(entry.slot))continue;
  if(!label(entry.folderKey,entry.folderTitle))return 0;
  P child=makeLeaf(leaf,entry);if(!child)return 0;
  P category=makeFolder(entry.folderKey,{child});if(!category)return 0;
  categories.push_back(category);
 }
 if(categories.empty())return 0;
 P group=makeFolder(heading,categories);if(!group)return 0;direct.push_back(group);
 if(!installChildren(t.wheels,wheels,direct))return 0;
 grouped=true;logLine("GarageStanceMenu: appended independent Wheels > Stance > adjustment categories; original rim categories unchanged");return (unsigned)categories.size();
}
struct Ref{P addr,parent;std::vector<U> path;};
void refs(P p,P parent,std::vector<U> path,std::vector<Ref>& out,std::unordered_set<P>&seen){if(path.size()>16||out.size()>4096||!seen.insert(p).second)return;Node n{};if(!node(p,n)||!n.key)return;path.push_back(n.key);out.push_back({p,parent,path});std::vector<P> cs;if(children(n,cs))for(P q:cs)refs(q,p,path,out,seen);}
std::vector<Ref> refs(const Tree&t){std::vector<Ref>r;std::unordered_set<P>seen;for(P p:t.roots)refs(p,0,{},r,seen);return r;}
P findPath(const std::vector<Ref>&r,const std::vector<U>&path){for(const auto&x:r)if(x.path==path)return x.addr;return 0;}
struct MergeStats{unsigned branches=0,entries=0;};
void mergeKit(P dst,P src,MergeStats&stats,unsigned depth){if(dst==src||depth>10)return;Node a{},b{};if(!node(dst,a)||!node(src,b)||a.key!=b.key||a.kind!=b.kind||a.aux!=b.aux)return;
 std::vector<Entry> av,bv;if(entries(a,av)&&entries(b,bv)){std::unordered_set<U> seen;for(auto&e:av)seen.insert(itemKey(e));for(auto&e:bv)if(itemKey(e)&&seen.insert(itemKey(e)).second)av.push_back(e);if(installItems(dst,a,av))stats.entries+=(unsigned)(av.size()-a.itemCount);}
 std::vector<P> ac,bc;if(!children(a,ac)||!children(b,bc))return;std::unordered_map<U,P> existing;for(P q:ac){Node n{};if(node(q,n)&&n.key)existing.emplace(n.key,q);}for(P q:bc){Node n{};if(!node(q,n)||!n.key)continue;auto i=existing.find(n.key);if(i==existing.end()){existing.emplace(n.key,q);ac.push_back(q);}else mergeKit(i->second,q,stats,depth+1);}if(installChildren(dst,a,ac))stats.branches+=(unsigned)(ac.size()-a.count);
}
bool kitKey(U k){return k==wheelKits||k==suspensionKits||k==0x000c0b84;} // exact native Upholstery Material subtree
bool paintKey(U k){switch(k){case 0x45080836:case 0xd18d0714:case 0xfdb508cb:case 0x96853611:case 0x5a3d8325:case 0xa19592cc:case 0xd552ef06:case 0x5e9867f7:return true;default:return false;}}
MergeStats mergeKits(const Tree&target,const Tree&source,bool paint=false){auto dst=refs(target),src=refs(source);MergeStats stats{};unsigned found=0;for(const auto&r:src){if(r.path.empty()||!(paint?paintKey(r.path.back()):kitKey(r.path.back()))||!r.parent)continue;++found;P existing=findPath(dst,r.path);Node srcNode{};if(!node(r.addr,srcNode))continue;
 if(existing){mergeKit(existing,r.addr,stats,0);continue;}
 auto path=r.path;path.pop_back();P parent=findPath(dst,path);Node d{},s{};std::vector<P> cs;if(!parent||!node(parent,d)||!node(r.parent,s)||d.key!=s.key||d.kind!=s.kind||!children(d,cs))continue;cs.push_back(r.addr);if(installChildren(parent,d,cs))++stats.branches;
 }
 return stats;
}
// Copy only the game's own compatible slot leaves, never item lists or meshes.
// The destination path must already be a matching native group; native f_936047 still tests the model's stock.
unsigned mergeCosmeticLeaves(const Tree& target,const Tree& source){
 auto dst=refs(target),src=refs(source);
 std::unordered_set<U> allowed(std::begin(crossShopCosmeticSlots),std::end(crossShopCosmeticSlots));
 unsigned added=0;
 for(const auto& r:src){
  if(!r.parent||r.path.size()<2||findPath(dst,r.path))continue;
  bool visualParent=false;for(U key:r.path)if(key==0xbb56efe1||key==0xe7fffeee||key==0xa38d597f)visualParent=true;
  if(!visualParent)continue;
  Node leaf{},sourceParent{},targetParent{};
  if(!node(r.addr,leaf)||!slotLeaf(leaf)||!allowed.count(leaf.aux?leaf.aux:leaf.key)||!node(r.parent,sourceParent)||kindOf(sourceParent)!=1)continue;
  auto path=r.path;path.pop_back();P parent=findPath(dst,path);
  if(!parent||!node(parent,targetParent)||kindOf(targetParent)!=1||targetParent.key!=sourceParent.key)continue;
  std::vector<P> cs;if(!children(targetParent,cs))continue;
  bool exists=false;for(P q:cs){Node n{};if(node(q,n)&&n.key==leaf.key){exists=true;break;}}
  if(exists)continue;
  cs.push_back(r.addr);
  if(installChildren(parent,targetParent,cs))++added;
 }
 return added;
}
void run(){
 if(getGameVersion()!=0x6AF783D4)return;
 auto h=GetModuleHandleW(L"ViceHook.dll");if(!h)return;setLabel=(SetLabel)GetProcAddress(h,"textLabelSet");getLabel=(GetLabel)GetProcAddress(h,"textLabelGet");if(!setLabel||!getLabel){logLine("GarageStanceMenu: native text labels unavailable; skipped");return;}
 P tree=0,types=0;S nt=0;
 for(int i=0;i<100;i++){base=(P)getGameBase();if(base&&get(base+0xabb8e50,tree)&&tree&&get(tree+0x10,types)&&types&&get(tree+0x18,nt)&&nt&&nt<512)break;scriptWait(250);}
 if(!types||!nt||nt>=512)return;
 const B sig[]={0x48,0x89,0xc8,0x48,0x89,0xd1,0x48,0x89,0xc2,0xe9};B got[sizeof(sig)];if(!read(base+0x4d9c140,got,sizeof(got))||memcmp(sig,got,sizeof(got)))return;
 // Registration must complete before scanning the alias and creating a new category.
 bool pilot=false;auto reg=GetModuleHandleW(L"GarageStanceRegister.asi");using Ready=LONG(*)();auto ready=reg?(Ready)GetProcAddress(reg,"GarageStancePilotReady"):nullptr;
 if(ready)for(int i=0;i<150;i++){if(ready()){pilot=true;break;}scriptWait(100);}
 // The register plugin already verifies every raw-to-SKU mapping before publishing readiness.
 // No duplicate vehicle catalog traversal, hidden cosmetic audit or native-call observers.
 unsigned candidates=0,inserted=0,groups=0;std::unordered_set<P> patched;std::vector<Tree> garages;
 for(unsigned i=0;i<nt;i++){P t=types+40ull*i,roots=0;U key=0;S nr=0;if(!get(t,key)||!key||!get(t+8,roots)||!get(t+0x10,nr)||!nr||nr>512)continue;
  // These two types are selected by the native garage script (f_943455/f_943577 etc.). Validate their original menu structure.
  if(key!=0x497f3bbe&&key!=0x676bdeec)continue;
  Tree info;info.type=key;for(unsigned j=0;j<nr;j++){P p=0;if(get(roots+8ull*j,p)&&p){info.roots.push_back(p);walk(p,0,info);}}
  if(!info.wheels||!info.perf||!info.mod||!info.hasRims||!patched.insert(info.wheels).second)continue;
  garages.push_back(std::move(info));
 }
 // Preserve existing cross-shop kit, paint and cosmetic behavior; no diagnostics or polling after initialization.
 if(garages.size()==2){mergeKits(garages[0],garages[1]);mergeKits(garages[1],garages[0]);mergeKits(garages[0],garages[1],true);mergeKits(garages[1],garages[0],true);mergeCosmeticLeaves(garages[0],garages[1]);mergeCosmeticLeaves(garages[1],garages[0]);}
 for(auto& info:garages){++candidates;bool grouped=false;unsigned added=pilot?nativeCamberPilot(info,grouped):0;inserted+=added;groups+=grouped;}
 char msg[160];snprintf(msg,sizeof(msg),"GarageStanceMenu: %u native garage trees, %u stance rows, %u submenus",candidates,inserted,groups);logLine(msg);
}
}
BOOL WINAPI DllMain(HINSTANCE self,DWORD reason,LPVOID){if(reason==DLL_PROCESS_ATTACH){DisableThreadLibraryCalls(self);scriptRegister(self,run);}return TRUE;}









