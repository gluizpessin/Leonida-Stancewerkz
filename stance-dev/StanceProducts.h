#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>
#include <cstring>
namespace stance_products {
using U=uint32_t;
template<size_t N> using Row=std::array<U,N>;
using Item=Row<16>; using Extra=Row<10>; using Definition=Row<26>;
static_assert(sizeof(Item)==64&&sizeof(Extra)==40&&sizeof(Definition)==104);
constexpr U templateSKU=0x75f70e21, templateRaw=0x07ebdfb6, targetRaw=0x08d6215a,targetSlot=0x22102152;
constexpr U joaat(const char* s){U h=0;while(*s){h+=(unsigned char)*s++;h+=h<<10;h^=h>>6;}h+=h<<3;h^=h>>11;h+=h<<15;return h;}
constexpr U targetSKU=joaat("anythinggoes_stance_cam_08d6215a_v1");
static_assert(targetSKU!=templateSKU&&targetSKU!=targetRaw&&targetSKU!=0&&targetSKU!=0xffffffff);
template<class T> bool sorted(const std::vector<T>& v){for(size_t i=1;i<v.size();++i)if(v[i-1][0]>v[i][0])return false;return true;}
template<class T> const T* unique(const std::vector<T>& v,U key){auto i=std::lower_bound(v.begin(),v.end(),key,[](const T&r,U k){return r[0]<k;});if(i==v.end()||(*i)[0]!=key)return nullptr;auto n=i+1;if(n!=v.end()&&(*n)[0]==key)return nullptr;return &*i;}
template<class T> bool contains(const std::vector<T>& v,U key){auto i=std::lower_bound(v.begin(),v.end(),key,[](const T&r,U k){return r[0]<k;});return i!=v.end()&&(*i)[0]==key;}
template<class T> bool add(std::vector<T>& v,const T& r){if(v.size()>=65535||contains(v,r[0]))return false;auto i=std::lower_bound(v.begin(),v.end(),r[0],[](const T&a,U k){return a[0]<k;});v.insert(i,r);return true;}
struct Tables{std::vector<Item> item;std::vector<Extra> extra;std::vector<Definition> def;};
struct Product{Item item{};Extra extra{};Definition def{};};
// Rewrite only the verified scalar fields. Never search-and-replace arbitrary words in pointers.
inline bool build(const Tables& source,Product& p){
 if(!sorted(source.item)||!sorted(source.extra)||!sorted(source.def)||contains(source.item,targetSKU)||contains(source.extra,targetSKU)||contains(source.def,targetSKU))return false;
 auto*a=unique(source.item,templateSKU);auto*x=unique(source.extra,templateSKU);auto*b=unique(source.def,templateSKU);
 if(!a||!x||!b||(*a)[2]!=templateSKU||(*x)[4]!=templateSKU||(*b)[4]!=templateSKU||(*b)[5]!=0x5cd712e0||(*b)[6]!=0x7a5e4819||(*b)[12]!=templateRaw)return false;
 // Exact original diameter profile from two startup audits. Reject a changed template or undocumented fields, even if the SKU matches.
 if((*a)[1]||(*a)[3]||(*a)[4]||(*a)[5]||(*a)[6]||(*a)[7]||(*a)[10]!=0x00010001||(*a)[11]||(*a)[12]||(*a)[13]||(*a)[14]||(*a)[15])return false;
 if((*x)[1]||(*x)[5]||(*x)[8]!=0x00020002||(*x)[9])return false;
 if((*b)[1]||(*b)[7]||(*b)[8]||(*b)[9]||(*b)[13]||(*b)[14]||(*b)[15]||(*b)[16]||(*b)[17]||(*b)[20]!=0x00010001||(*b)[21]||(*b)[22]||(*b)[23]||(*b)[24]||(*b)[25])return false;
 p.item=*a;p.extra=*x;p.def=*b;
 p.item[0]=p.item[2]=p.extra[0]=p.extra[4]=p.def[0]=p.def[4]=targetSKU;p.def[12]=targetRaw;
 return true;
}
inline bool stage(const Tables& source,const Product& product,Tables& out){
 if(product.item[0]!=targetSKU||product.item[2]!=targetSKU||product.extra[0]!=targetSKU||product.extra[4]!=targetSKU||product.def[0]!=targetSKU||product.def[4]!=targetSKU||product.def[12]!=targetRaw)return false;
 Tables copy=source;if(!add(copy.item,product.item)||!add(copy.extra,product.extra)||!add(copy.def,product.def))return false;
 if(!sorted(copy.item)||!sorted(copy.extra)||!sorted(copy.def)||copy.item.size()!=source.item.size()+1||copy.extra.size()!=source.extra.size()+1||copy.def.size()!=source.def.size()+1)return false;
 out=std::move(copy);return true;
}
}
