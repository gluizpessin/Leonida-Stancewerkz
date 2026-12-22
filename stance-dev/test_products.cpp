#include "StanceProducts.h"
#include <cassert>
#include <cstdio>
using namespace stance_products;
int main(){Tables t;Item a{};a[0]=a[2]=templateSKU;a[10]=0x10001;a[8]=0x2220;Extra x{};x[0]=x[4]=templateSKU;x[8]=0x20002;x[6]=0x3000;Definition b{};b[0]=b[4]=templateSKU;b[5]=0x5cd712e0;b[6]=0x7a5e4819;b[12]=templateRaw;b[20]=0x10001;b[18]=0x3200;
 t.item.push_back(a);t.extra.push_back(x);t.def.push_back(b);Product p;assert(build(t,p));assert(p.def[12]==targetRaw&&p.def[4]==targetSKU&&p.def[18]==b[18]);Tables result;assert(stage(t,p,result));assert(result.def.size()==2&&*unique(result.def,templateSKU)==b&&*unique(result.item,templateSKU)==a&&*unique(result.extra,templateSKU)==x);assert(unique(result.def,targetSKU)->at(12)==targetRaw);assert(!build(result,p));assert(!stage(result,p,result));
 t.def[0][12]=0x1234;assert(!build(t,p));t.def[0]=b;t.item[0][10]=0x20002;assert(!build(t,p));t.item[0]=a;t.extra.push_back(x);assert(!build(t,p));t.extra.pop_back();t.def.insert(t.def.begin(),b);assert(!build(t,p));
 printf("PASS: exact template, deterministic SKU %08X, independent raw part %08X, sorted insertion, preserved originals, duplicate and drift rejection\n",targetSKU,targetRaw);}
