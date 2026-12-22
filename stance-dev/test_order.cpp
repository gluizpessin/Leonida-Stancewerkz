#include <cassert>
#include <cstdio>
#include <random>
#include <set>
#include "StanceOrder.h"
int main(){
 std::mt19937 rng(20261221);
 std::vector<uint32_t> raw; for(auto& p:presets)raw.push_back(p.raw);
 std::shuffle(raw.begin(),raw.end(),rng);
 raw.insert(raw.begin()+13,0x11111111);raw.insert(raw.begin()+37,0x22222222);
 auto original=raw;
 assert(stance_order::sort(raw));assert(!stance_order::sort(raw));
 assert(raw[13]==0x11111111&&raw[37]==0x22222222);
 std::multiset<uint32_t> a(raw.begin(),raw.end()),b(original.begin(),original.end());assert(a==b);
 std::unordered_map<uint32_t,const CamberPreset*> info;for(auto& p:presets)info[p.raw]=&p;
 std::unordered_map<uint32_t,float> last;
 for(size_t i=0;i<raw.size();++i){if(!info.count(raw[i]))continue;auto*p=info[raw[i]];assert(info.at(original[i])->slot==p->slot);
 bool camber=p->slot==0x22102152||p->slot==0xf75a745a||p->slot==0x96c92330;
 float v=camber?-p->value:p->value;if(last.count(p->slot))assert(last[p->slot]<=v);last[p->slot]=v;}
 assert(last.size()==17);puts("PASS all 449 presets sorted numerically in 17 slots; same memberships, unknown entries unchanged, idempotent");
}
