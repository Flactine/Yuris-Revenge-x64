// SPDX-License-Identifier: GPL-3.0-or-later
#include "counter_capacity.h"
#include <cstdio>
int main() {
    using namespace counter_capacity;
    Entries entries;
    Writes first;
    const auto start=[&]{first.active=true;};
    const auto cancel=[&]{
        first.cancel([&](int)->auto& {return entries;},[](int,const char*,int,int){});
    };
    const auto put=[&](const char* key,YR_CounterValueV1 value){
        return write(entries,key,value,YR_CT_UNIT,&first);
    };
    // Build a real table one slot short of the production limit, once.
    for (std::uint32_t i=0;i<limit-1;++i) {
        const auto id=std::to_string(i);
        if (!put(id.c_str(),{double(i),1,0})) return 1;
    }
    start();
    if (first.count || !put("Heat",{400,73,0}) || !first.count) return 2;
    if (entries.size()!=limit || put("Mag",{1,73,0})) return 3;
    if (!put("Heat",{0,0,0})) return 4;
    cancel();
    if (first.count || entries.size()!=limit-1 || entries.contains("Heat") || entries.contains("Mag")) return 5;
    if (!put("Mag",{1,75,0}) || first.count) return 6;
    start();
    if (!put("Mag",{0,76,0}) || first.count!=1 || first.slot(0).added ||
        put("Heat",{400,76,0}) || first.count!=1) return 12;
    if (!put("Mag",{1,75,0})) return 13;
    cancel();
    if (first.count || entries.size()!=limit || entries.at("Mag").value!=1 ||
        entries.at("Mag").frame!=75 || entries.at("65534").value!=65534 || entries.contains("Heat")) return 14;
    start();
    if (!put("Mag",{0,76,0}) || put("Heat",{400,76,0})) return 7;
    for (int i=0;i<70;++i) if (!put("Mag",{2.,76,i})) return 8;
    cancel();
    if (entries.size()!=limit || entries.at("Mag").value!=1 || entries.at("Mag").frame!=75 ||
        entries.at("65534").value!=65534 || entries.contains("Heat")) return 9;
    entries.clear();
    start();
    for (const char* key:{"Mag","Heat","$D:1","$Airport","$L:Mag","$Tick"})
        if (!put(key,{1.,75,1})) return 10;
    cancel();
    if (first.count || !entries.empty()) return 11;
    std::puts("PASS 65536 slots, shot and active link rollback, existing meter retention");
}
