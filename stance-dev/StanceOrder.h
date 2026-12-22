#pragma once
#include <cstdint>
#include <vector>
#include <array>
#include <algorithm>
#include <unordered_map>
#include "CamberPresets.h"
// Sort only known stance parts within their own exact slot's existing positions;
// preserve membership, unknown items and all other slots byte-for-byte.
namespace stance_order {
using U=uint32_t;
inline bool sort(std::vector<U>& ids) {
 static const auto map=[] {std::unordered_map<U,const CamberPreset*> m; m.reserve(presetCount); for(auto& p:presets)m.emplace(p.raw,&p);return m;}();
 struct Group {std::vector<size_t> positions;std::vector<const CamberPreset*> rows;};
 std::unordered_map<U,Group> groups;
 for(size_t i=0;i<ids.size();++i){auto it=map.find(ids[i]);if(it==map.end())continue;auto&g=groups[it->second->slot];g.positions.push_back(i);g.rows.push_back(it->second);}
 bool changed=false;
 for(auto& kv:groups){
  bool camber=kv.first==0x22102152||kv.first==0xf75a745a||kv.first==0x96c92330;
  auto&g=kv.second;
  std::stable_sort(g.rows.begin(),g.rows.end(),[&](auto*a,auto*b){return camber?a->value>b->value:a->value<b->value;});
  for(size_t i=0;i<g.rows.size();++i){U raw=g.rows[i]->raw;auto& dest=ids[g.positions[i]];changed|=dest!=raw;dest=raw;}
 }
 return changed;
}
}
