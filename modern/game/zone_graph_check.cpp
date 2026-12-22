// SPDX-License-Identifier: GPL-3.0-or-later
#include "zone_graph.h"
#include "subzone_routes.h"
#include <cstdio>
#include <stdexcept>
#include <random>

namespace {
using namespace YR::Navigation;
using Id=unsigned short;
void Require(bool ok) {
    if (!ok) throw std::runtime_error("unexpected component or route");
}
void Bridge() {
    Components graph;
    // Two land masses, with water under the only bridge, then a second bridge.
    std::vector<Link> base{{1,2},{2,3},{3,4},{4,5}};
    graph.Build(6,[](int i) { return i!=3; },base);
    Id labels[6]{};
    Require(graph.Publish({{2,4}},labels) && labels[1]==labels[5] && labels[3]==1);
    Require(!graph.Publish({{2,4}},labels));
    Require(graph.Publish({},labels) && labels[1]!=labels[5]);
    Require(graph.Publish({{2,4},{1,5}},labels) && labels[1]==labels[5]);
    graph.Publish({{1,5}},labels);
    Require(labels[1]==labels[5]);
    graph.Build(6,[](int) { return true; },base);
    Require(graph.Publish({},labels) && labels[1]==labels[5] && labels[3]==labels[1]);
    graph.Build(6,[](int i) { return i==3; },base);
    Require(graph.Publish({{2,4}},labels) && labels[1]==1 && labels[3]==2 && labels[0]==65535);
}
void Differential() {
    std::mt19937 random(382);
    Components graph;
    for (int trial=0;trial<200;++trial) {
        const int count=2+random()%95;
        std::vector<Link> base, bridges;
        std::vector<Id> result(count);
        std::vector<int> allowed(count);
        for (int i=1;i<count;++i) allowed[i]=int(random()%3)!=0;
        auto link=[&] { return Link{Id(random()%count),Id(random()%count)}; };
        for (int i=0;i<count;++i) base.push_back(link());
        graph.Build(count,[&](int i){return allowed[i];},base);
        for (int edit=0;edit<32;++edit) {
            if (bridges.empty() || random()%2) bridges.push_back(link());
            else bridges.erase(bridges.begin()+random()%bridges.size());
            graph.Publish(bridges,result.data());
            std::vector<Id> reference(count);
            for (int i=0;i<count;++i) reference[i]=!allowed[i];
            reference[0]=65535;
            Id next=2;
            for (Id i=1;i<count;++i) if (!reference[i]) {
                std::vector<Id> work{i};
                reference[i]=next;
                while (!work.empty()) {
                    Id v=work.back();
                    work.pop_back();
                    for (auto* edges : {&base,&bridges}) for(auto e : *edges) {
                        if (v!=e.a && v!=e.b) continue;
                        Id u=v==e.a ? e.b : e.a;
                        if (!reference[u]) { reference[u]=next; work.push_back(u); }
                    }
                }
                ++next;
            }
            Require(result==reference);
        }
    }
}
void Corridor() {
    struct Work {
        int HierSubzonePathCount[3]{4,2,1};
        Id HierSubzonePath[3][500]{{1,2,4,3},{2,7},{3}};
        int HierOnPath[3][16]{};
        int UniqueID=7;
    } work;
    Routes r;
    short from[]{1,2,3},to[]{3,7,3};
    const auto key=r.MakeKey(0,from,to);
    Require(!r.Read(key,work));
    r.Save(key,work);
    work.HierSubzonePath[0][1]=8;
    Require(r.Read(key,work) && work.HierOnPath[0][2]==7 && work.HierSubzonePath[0][1]==2);
    Require(!r.Read(r.MakeKey(1,from,to),work) && !r.Read(r.MakeKey(0,to,from),work));
    to[2]++;
    Require(!r.Read(r.MakeKey(0,from,to),work));
    r.Invalidate();
    Require(!r.Read(key,work));
    work.HierSubzonePathCount[0]=Routes::Limit;
    const auto large=r.MakeKey(0,from,to);
    r.Save(large,work);
    Require(!r.Read(large,work));
}
}
int main() {
    try {
        Bridge();
        Differential();
        Corridor();
        std::puts("PASS zone partition, bridge edits, 6400 graph comparisons and corridor invalidation");
    } catch(const std::exception& error) {
        std::puts(error.what());
        return 1;
    }
}
