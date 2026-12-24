// SPDX-License-Identifier: GPL-3.0-or-later
#include "water_art.h"
#include "terrain_layers.h"
using namespace GameExtensions;
int main() {
    using WaterArt::Slot;
    static_assert(Slot(0,1,1,5)==0 && Slot(2,0,4,1)==0 && Slot(3,1,4,3)==3);
    constexpr int expected[]={8,1,2,7,0,3,6,5,4};
    for (int i=0;i<9;++i) if (Slot(i%3,i/3,3,3)!=expected[i]) return 1;
    using Graph=Environment::WaterLinks;
    Graph graph;
    int rebuilds=0;
    bool gap=false;
    int east=3;
    auto build=[&] {
        ++rebuilds;
        graph.Join(2,Graph::Deck(11));
        graph.Join(east,Graph::Deck(12));
        if (!gap) graph.Join(Graph::Deck(11),Graph::Deck(12));
    };
    if (!graph.Route(2,3,build) || !graph.Route(3,2,build) || rebuilds!=1) return 2;
    gap=true;
    graph.Invalidate();
    if (graph.Route(2,2,build) || graph.Route(0,3,build) || rebuilds!=1) return 3;
    if (graph.Route(2,3,build) || rebuilds!=2) return 4;
    east=7;
    gap=false;
    graph.Invalidate();
    if (graph.Route(2,3,build) || !graph.Route(2,7,build) || rebuilds!=3) return 5;
    graph.Reset();
    gap=true;
    if (graph.Route(2,7,build) || rebuilds!=4) return 6;
}
