// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "counter_policy.h"
#include "protocol_grid.h"
#include <algorithm>
#include <cstdlib>
#include <map>
#include <set>
#include <vector>

namespace protocol_tree {
using Box=protocol_grid::Cell;
constexpr int pitch=148, stride=184, width=126, height=106;
struct Node {
    int x{},y{},layer{},group{},members{},limit{},minimum{},count{},children{};
    int incoming=-1;
};
struct Wire {
    // On shared routes, -1 denotes the junction end of a stem.
    int from,to,level;
    Box line;
    int bus=-1;
};
struct Bus {
    std::vector<int> parents;
    int parentLeft,parentRight,childLeft,childRight;
};
struct Layout {
    int w{},h{};
    std::vector<Node> nodes;
    std::vector<Wire> wires;
    std::vector<Bus> buses;
    std::map<int,std::vector<int>> rows;
    // One index per horizontal or short vertical run. A long vertical run
    // is stored once, even if it spans thousands of empty ranks.
    std::map<int,std::vector<int>> bands,lanes;
    Box viewport(int x,int y,int widthPx,int heightPx,bool opening) const {
        if (opening && !rows.empty()) {
            const auto& roots=rows.begin()->second;
            int cx=(nodes[roots.front()].x+nodes[roots.back()].x)/2;
            // At sparse hand-placed roots, never open on a blank gap.
            if (nodes[roots.back()].x-nodes[roots.front()].x>widthPx-width)
                cx=nodes[roots[roots.size()/2]].x;
            x=cx-widthPx/2;
            y=rows.begin()->first*stride;
        }
        return {std::clamp(x,0,(std::max)(0,w-widthPx)),
            std::clamp(y,0,(std::max)(0,h-heightPx)),widthPx,heightPx};
    }
    int hit(int x,int y) const {
        if (x<0 || y<0 || x>=w || y>=h) return -1;
        auto row=rows.find(y/stride);
        if (row==rows.end()) return -1;
        const auto& ids=row->second;
        auto i=std::lower_bound(ids.begin(),ids.end(),x-width/2+1,
            [&](int id,int left){return nodes[id].x<left;});
        if (i==ids.end()) return -1;
        const auto& v=nodes[*i];
        return x>=v.x-width/2 && y>=v.y-height/2 && y<v.y+height/2?*i:-1;
    }
    void line(int a,int b,int level,int x,int y,int xx,int yy,int bus=-1) {
        const int i=int(wires.size());
        Box segment{(std::min)(x,xx),(std::min)(y,yy),std::abs(xx-x)+2,std::abs(yy-y)+2};
        wires.push_back({a,b,level,segment,bus});
        if (segment.h>stride) lanes[x].push_back(i);
        else bands[segment.y/stride].push_back(i);
    }
    // Clip a shared rail to the actual fan of the hovered card. No traversal
    // of its siblings or allocation in the draw path.
    int highlight(const Wire& wire,int hover,Box& r) const {
        if (hover<0 || hover>=int(nodes.size())) return 0;
        if (wire.bus<0) return wire.to==hover?-1:wire.from==hover?1:0;
        const auto& bus=buses[wire.bus];
        const auto& card=nodes[hover];
        const bool incoming=card.incoming==wire.bus;
        if (incoming) {
            if (wire.to>=0 && wire.to!=hover) return 0;
        } else {
            if (wire.from>=0 ? wire.from!=hover :
                !std::binary_search(bus.parents.begin(),bus.parents.end(),hover)) return 0;
        }
        if (wire.from<0 && wire.to<0) {
            r.x=(std::min)(card.x,incoming?bus.parentLeft:bus.childLeft);
            r.w=(std::max)(card.x,incoming?bus.parentRight:bus.childRight)-r.x+2;
        }
        return incoming?-1:1;
    }
    void routeRow(const YR_ProtocolTreeV1& tree,int rank,const std::vector<int>& row) {
        using Parents=std::vector<std::pair<int,int>>;
        std::map<Parents,std::vector<int>> groups;
        for (int b:row) {
            const auto& v=nodes[b];
            const auto& d=tree.nodes[b];
            Parents parents;
            for (int j=0;j<d.count;++j) {
                auto e=tree.edges[d.first+j];
                const auto& u=nodes[e.index];
                if (u.layer+1==rank) {
                    parents.emplace_back(e.index,e.level);
                    continue;
                }
                // Longer edges use the outer gutter, outside adjacent rails.
                const int x=u.x+v.x<w ? 3+(b%3)*2 : w-9+(b%3)*2;
                const int y1=u.y+stride/2-18,y2=v.y-stride/2+11;
                auto run=[&](int ax,int ay,int bx,int by){line(e.index,b,e.level,ax,ay,bx,by);};
                run(u.x,u.y+height/2,u.x,y1);
                run(u.x,y1,x,y1);
                run(x,y1,x,y2);
                run(x,y2,v.x,y2);
                run(v.x,y2,v.x,v.y-height/2);
            }
            if (parents.empty()) continue;
            std::sort(parents.begin(),parents.end());
            groups[std::move(parents)].push_back(b);
        }
        // Children arrive in x order. Sort spans by left edge so disjoint
        // routes can reuse the center lane and only overlaps need an offset.
        struct Span {
            const Parents* sources;
            const std::vector<int>* targets;
            int left,right,bus;
        };
        std::vector<Span> spans;
        spans.reserve(groups.size());
        for (const auto& [sources,targets]:groups) {
            int id=int(buses.size());
            int x=nodes[sources.front().first].x;
            auto& bus=buses.emplace_back(Bus{{},x,x,nodes[targets.front()].x,nodes[targets.back()].x});
            bus.parents.reserve(sources.size());
            for (auto source:sources) {
                const int a=source.first;
                bus.parents.push_back(a);
                bus.parentLeft=(std::min)(bus.parentLeft,nodes[a].x);
                bus.parentRight=(std::max)(bus.parentRight,nodes[a].x);
            }
            spans.push_back({&sources,&targets,(std::min)(bus.parentLeft,bus.childLeft),
                (std::max)(bus.parentRight,bus.childRight),id});
        }
        std::stable_sort(spans.begin(),spans.end(),[](const Span& a,const Span& b){return a.left<b.left;});
        constexpr int offsets[]={0,-6,6,-12,12};
        int ends[5]={};
        for (const auto& s:spans) {
            int lane=0;
            for (int k=0;k<5;++k) {
                if (ends[k]+5<s.left) {lane=k;break;}
                if (ends[k]<ends[lane]) lane=k;
            }
            ends[lane]=(std::max)(ends[lane],s.right);
            const int rail=rank*stride-4+offsets[lane];
            if (s.left!=s.right) line(-1,-1,1,s.left,rail,s.right,rail,s.bus);
            auto junction=[&](int a,int b,int x) {
                if (s.left<x && x<s.right) line(a,b,1,x-2,rail-2,x+2,rail+2,s.bus);
            };
            for (auto [a,level]:*s.sources) {
                int x=nodes[a].x;
                line(a,-1,level,x,nodes[a].y+height/2,x,rail,s.bus);
                junction(a,-1,x);
            }
            for (int b:*s.targets) {
                nodes[b].incoming=s.bus;
                int x=nodes[b].x;
                line(-1,b,1,x,rail,x,nodes[b].y-height/2,s.bus);
                junction(-1,b,x);
            }
        }
    }
    // Called once per catalog. Kahn ordering needs all declared edges, even
    // offscreen parents. Preserve offer indices throughout, including ties.
    bool build(const YR_ProtocolTreeV1& tree,int n) {
        *this={};
        if (!tree.nodes || n<1 || n>4096 || tree.edge_count<0 || tree.edge_count>65536 ||
            (tree.edge_count && !tree.edges)) return false;
        nodes.resize(n);
        std::vector<int> degree(n),queue;
        std::map<int,int> members;
        std::vector<std::vector<int>> next(n);
        int offset=0;
        for (int i=0;i<n;++i) {
            const auto& d=tree.nodes[i];
            if (d.first!=offset || d.count<0 || d.count>tree.edge_count-offset ||
                d.group<0 || (d.group && d.limit<1) ||
                d.minimum<0 || d.minimum>d.count || (d.count && !d.minimum)) return false;
            degree[i]=d.count;
            if (!d.count) queue.push_back(i);
            auto& v=nodes[i];
            v.group=d.group;v.limit=d.limit;v.minimum=d.minimum;v.count=d.count;
            if (d.group) ++members[d.group];
            for (int j=0;j<d.count;++j) {
                auto p=tree.edges[offset++];
                if (p.index<0 || p.index>=n || p.level<1) return false;
                next[p.index].push_back(i);
                ++nodes[p.index].children;
            }
        }
        if (offset!=tree.edge_count) return false;
        int columns=1;
        for (size_t k=0;k<queue.size();++k) {
            int i=queue[k];
            auto& v=nodes[i];
            auto& d=tree.nodes[i];
            if (d.column>=0 && d.column<=4095 && d.layer>=v.layer && d.layer<=4095) {
                v.layer=d.layer;
                columns=(std::max)(columns,d.column+1);
            }
            if (v.group) v.members=members[v.group];
            auto& row=rows[v.layer];
            row.push_back(i);
            columns=(std::max)(columns,int(row.size()));
            for (int child:next[i]) {
                nodes[child].layer=(std::max)(nodes[child].layer,v.layer+1);
                if (!--degree[child]) queue.push_back(child);
            }
        }
        if (int(queue.size())!=n) return false;
        std::vector<int> center(n);
        for (auto& [rank,row]:rows) {
            std::sort(row.begin(),row.end());
            std::set<int> taken;
            for (int i:row) {
                auto& v=nodes[i];
                auto& d=tree.nodes[i];
                v.y=rank*stride+stride/2;
                if (d.layer==rank && d.column>=0 && d.column<=4095 && taken.insert(d.column).second)
                    v.x=d.column*pitch+pitch/2;
                center[i]=v.x;
                if (!v.x) {
                    int64_t sum=0;
                    for (int j=0;j<d.count;++j) sum+=nodes[tree.edges[d.first+j].index].x;
                    center[i]=d.count?int(sum/d.count):columns*pitch/2;
                }
            }
            std::stable_sort(row.begin(),row.end(),[&](int a,int b){return center[a]<center[b];});
            // Reserve hand-placed cells before allocating the remaining
            // entries. Half-pitch centering only on entirely automatic rows.
            const bool automatic=taken.empty();
            int x=automatic?(columns-int(row.size()))*pitch/2:0;
            for (int i:row) {
                if (nodes[i].x) continue;
                while (taken.count(x/pitch)) x+=pitch;
                nodes[i].x=x+pitch/2;
                x+=pitch;
            }
            std::sort(row.begin(),row.end(),[&](int a,int b){return nodes[a].x<nodes[b].x;});
        }
        w=columns*pitch;h=(rows.rbegin()->first+1)*stride;
        for (const auto& [rank,row]:rows) if (rank) routeRow(tree,rank,row);
        return true;
    }
    // Rebuild just the visible list when panning or resizing. Never walk
    // the catalog in the frame loop or issue state queries for hidden cards.
    void visible(Box view,std::vector<int>& cards,std::vector<int>& lines) const {
        cards.clear();lines.clear();
        auto visit=[&](const auto& map,int lo,int hi,auto fn) {
            for (auto it=map.lower_bound(lo);it!=map.end() && it->first<=hi;++it)
                fn(it->second);
        };
        visit(rows,view.y/stride,(view.y+view.h)/stride,[&](const auto& ids) {
            auto i=std::lower_bound(ids.begin(),ids.end(),view.x-width/2,
                [&](int id,int x){return nodes[id].x<x;});
            for (;i!=ids.end() && nodes[*i].x<view.x+view.w+width/2;++i) {
                auto y=nodes[*i].y;
                if (y+stride/2>view.y && y-stride/2<view.y+view.h) cards.push_back(*i);
            }
        });
        auto collect=[&](const auto& ids) {
            for (int i:ids) {
                auto r=wires[i].line;
                if (r.x+r.w>view.x && r.y+r.h>view.y && r.x<view.x+view.w && r.y<view.y+view.h)
                    lines.push_back(i);
            }
        };
        visit(bands,view.y/stride-1,(view.y+view.h)/stride,collect);
        visit(lanes,view.x-1,view.x+view.w,collect);
    }
};
}
