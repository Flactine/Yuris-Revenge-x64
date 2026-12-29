// SPDX-License-Identifier: GPL-3.0-or-later
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "protocol_tree.h"
#include <cassert>
#include <cstdio>

int main() {
    using namespace protocol_tree;
    // Two branches, exclusive siblings, any/all merges, level requirement,
    // and a final two-of-three choice. Original IDs are registration indices.
    YR_ProtocolNodeV1 defs[]={
        {3,0,0,1,0,0,0},
        {1,1,0,1,0,1,1},
        {5,1,0,1,1,1,1},
        {0,2,1,1,2,1,1},
        {2,2,1,1,3,1,1},
        {4,2,0,1,4,1,1},
        {6,2,0,1,5,1,1},
        {1,3,0,1,6,2,1},
        {5,3,0,1,8,2,2},
        {0,4,0,1,10,1,1},
        {2,4,0,1,11,1,1},
        {4,4,0,1,12,1,1},
        {6,4,0,1,13,1,1},
        {1,5,0,1,14,2,2},
        {5,5,0,1,16,2,1},
        {0,6,2,2,18,2,2},
        {3,6,2,2,20,2,2},
        {6,6,2,2,22,2,2},
        {3,7,0,1,24,3,2},
    };
    const YR_ProtocolEdgeV1 edges[]={
        {0,1},{0,1},{1,1},{1,1},{2,1},{2,1},{3,1},
        {4,1},{5,1},{6,1},{7,1},{7,1},{8,1},{8,1},
        {9,2},{10,1},{11,1},{12,1},{13,1},{14,1},{13,1},
        {14,1},{14,1},{13,1},{15,1},{16,1},{17,1}
    };
    YR_ProtocolTreeV1 catalog{};
    catalog.nodes=defs;catalog.edges=edges;catalog.edge_count=int(std::size(edges));
    Layout graph;
    assert(graph.build(catalog,19));
    assert(graph.nodes[18].minimum==2 && graph.nodes[15].members==3);
    assert(graph.nodes[3].limit==1 && graph.nodes[3].members==2);
    assert(graph.nodes[7].minimum==1 && graph.nodes[8].minimum==2);
    // Six dependencies, one shared rail even with reversed parent order.
    const int bus=graph.nodes[16].incoming;
    assert(bus>=0 && graph.nodes[15].incoming==bus && graph.nodes[17].incoming==bus);
    int rails=0,stems=0;
    for (const auto& wire:graph.wires) {
        if (wire.bus!=bus) continue;
        auto r=wire.line;
        assert(graph.highlight(wire,18,r)==0);
        if (wire.from<0 && wire.to<0) {
            ++rails;
            assert(graph.highlight(wire,16,r)==-1);
            assert(r.x==graph.nodes[13].x && r.x+r.w==graph.nodes[14].x+2);
            assert(graph.highlight(wire,13,r)==1);
            assert(r.x==graph.nodes[15].x && r.x+r.w==graph.nodes[17].x+2);
        } else {
            if (r.w==2) ++stems;
            assert(graph.highlight(wire,16,r)==(wire.to<0 || wire.to==16?-1:0));
            assert(graph.highlight(wire,13,r)==(wire.from<0 || wire.from==13?1:0));
        }
    }
    assert(rails==1 && stems==5);
    std::vector<int> visible,lines;
    for (auto [w,h]:{std::pair{320,200},{640,480},{800,600},{1024,768},
                     {1280,720},{1920,1080},{2560,1440},{3840,2160}}) {
        int vw=std::min(w-12,1540)-12,vh=std::min(h-12,1100)-72;
        auto first=graph.viewport(0,0,vw,vh,true);
        graph.visible(first,visible,lines);
        assert(!visible.empty() && visible[0]==0);
        for (int i=0;i<19;++i) {
            auto& p=graph.nodes[i];
            auto v=graph.viewport(p.x-vw/2,p.y-vh/2,vw,vh,false);
            graph.visible(v,visible,lines);
            assert(std::find(visible.begin(),visible.end(),i)!=visible.end());
            assert(p.x-width/2>=v.x && p.x+width/2<=v.x+v.w);
            assert(p.y-height/2>=v.y && p.y+height/2<=v.y+v.h);
            assert(graph.hit(p.x,p.y)==i && graph.hit(p.x+width/2,p.y)==-1);
            assert(graph.hit(p.x-width/2,p.y-height/2)==i);
            assert(graph.hit(p.x,p.y+height/2)==-1);
            for (int j=0;j<int(graph.wires.size());++j) {
                auto& r=graph.wires[j].line;
                const bool shown=r.x+r.w>v.x && r.y+r.h>v.y && r.x<v.x+v.w && r.y<v.y+v.h;
                assert(shown==(std::find(lines.begin(),lines.end(),j)!=lines.end()));
            }
        }
        std::printf("%d x %d: 19/19\n",w,h);
    }
    for (auto& d:defs) d.layer=d.column=-1;
    defs[2].layer=defs[1].layer=1;defs[2].column=defs[1].column=1;
    defs[4].layer=0;defs[4].column=0;
    defs[18].layer=11;defs[18].column=2;
    assert(graph.build(catalog,19));
    assert(graph.nodes[1].x!=graph.nodes[2].x && graph.nodes[4].layer==2);
    assert(graph.nodes[18].layer==11);
    for (const auto& wire:graph.wires) {
        if (wire.bus<0) {
            assert(graph.nodes[wire.from].layer<graph.nodes[wire.to].layer);
            auto part=wire.line;
            assert(graph.highlight(wire,18,part)==-1);
        }
        auto r=wire.line;
        for (const auto& p:graph.nodes) {
            assert(r.x>=p.x+width/2 || r.x+r.w<=p.x-width/2 ||
                   r.y>=p.y+height/2 || r.y+r.h<=p.y-height/2+2);
        }
    }
    // Same parents but different levels: the overlapping rails must be separate.
    YR_ProtocolNodeV1 split[]={{0,0,0,1,0,0,0},{3,0,0,1,0,0,0},
        {1,1,0,1,0,2,2},{2,1,0,1,2,2,2}};
    YR_ProtocolEdgeV1 levels[]={{0,1},{1,1},{0,2},{1,1}};
    catalog.nodes=split;catalog.edges=levels;catalog.edge_count=4;
    assert(graph.build(catalog,4));
    assert(graph.nodes[2].incoming!=graph.nodes[3].incoming);
    std::set<int> tracks;
    for (const auto& wire:graph.wires) {
        if (wire.from<0 && wire.to<0) tracks.insert(wire.line.y);
        if (wire.level==2) {
            auto part=wire.line;
            assert(!graph.highlight(wire,2,part) && graph.highlight(wire,3,part)==-1);
        }
    }
    assert(tracks.size()==2);
    std::vector<YR_ProtocolNodeV1> big(4096,{-1,-1,0,1,0,0,0});
    catalog.nodes=big.data();catalog.edges=nullptr;catalog.edge_count=0;
    assert(graph.build(catalog,4096));
    graph.visible(graph.viewport(graph.w,0,640,480,false),visible,lines);
    assert(visible.size()<6 && visible.back()==4095 && lines.empty());
    YR_ProtocolNodeV1 cycle[]={{-1,-1,0,1,0,1,1},{-1,-1,0,1,1,1,1}};
    YR_ProtocolEdgeV1 links[]={{1,1},{0,1}};
    catalog.nodes=cycle;catalog.edges=links;catalog.edge_count=2;
    assert(!graph.build(catalog,2));
    links[1].index=-1;
    assert(!graph.build(catalog,2));
    catalog.edge_count=1;
    assert(!graph.build(catalog,2));
}
