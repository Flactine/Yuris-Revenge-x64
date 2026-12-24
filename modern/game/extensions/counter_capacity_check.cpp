// SPDX-License-Identifier: GPL-3.0-or-later
#include "counter_capacity.h"
#include <cstdio>
int main() {
    using namespace counter_capacity;
    Entries entries;
    const std::string* first=nullptr;
    // Build a real table one slot short of the production limit, once.
    for (std::uint32_t i=0;i<limit-1;++i) {
        const auto id=std::to_string(i);
        if (!write(entries,id.c_str(),{double(i),1,0},false,first)) return 1;
    }
    if (first || !write(entries,"Heat",{400,73,0},true,first) || !first) return 2;
    if (entries.size()!=limit || write(entries,"Mag",{1,73,0},true,first)) return 3;
    if (!write(entries,"Heat",{0,0,0},true,first)) return 4;
    rollback(entries,first);
    if (first || entries.size()!=limit-1 || entries.contains("Heat") || entries.contains("Mag")) return 5;
    if (!write(entries,"Mag",{1,75,0},false,first) || first) return 6;
    if (!write(entries,"Mag",{0,76,0},true,first) || first ||
        write(entries,"Heat",{400,76,0},true,first)) return 7;
    if (!write(entries,"Mag",{1,75,0},true,first)) return 8;
    rollback(entries,first);
    if (entries.size()!=limit || entries.at("Mag").value!=1 || entries.at("Mag").frame!=75 ||
        entries.at("65534").value!=65534 || entries.contains("Heat")) return 9;
    std::puts("PASS 65536 slots, refused pair, first insert rollback and existing meter retention");
}
