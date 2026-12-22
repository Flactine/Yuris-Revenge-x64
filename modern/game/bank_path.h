// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>

namespace YR::BankPath {
// Flat local crossing only. Costs are time in units of 1/256 of a
// full-speed orthogonal step. A zero step cost means no static edge.
constexpr int Span=32, Radius=56, Width=2*Radius+1, Center=Radius*Width+Radius;
constexpr int Limit=Radius*256, MaxNodes=1536;
constexpr int DX[]{0,1,1,1,0,-1,-1,-1};
constexpr int DY[]{-1,-1,0,1,1,1,0,-1};
constexpr int Distance(int dx, int dy) {
    const int x=dx<0 ? -dx : dx, y=dy<0 ? -dy : dy;
    return (std::max)(x,y)*256+(std::min)(x,y)*106;
}
inline int Step(float speed) {
    if (!(speed>0)) return 0;
    if (speed>=1) return 256;
    if (speed<1.f/Radius) return Limit+1;
    return int(256.f/speed+0.5f);
}
constexpr int Travel(int step, int dir) {
    return dir&1 ? (step*362+128)/256 : step;
}
struct Route {
    std::array<unsigned char,Radius> moves{};
    int length{}, cost{}, expanded{};
    bool operator==(const Route&) const = default;
};

// One owner per search. Heap positions support decrease-key. An octile
// lower bound is consistent since every accepted edge costs >= geometric
// length. A route under Limit cannot leave the square, even on a diagonal.
class Work {
    struct Node {
        std::uint32_t stamp;
        // f and g never exceed Limit. Use the spare space for the
        // direction-independent base terrain cost for this search.
        short g, f, pos, base;
        unsigned char dir;
    };
    static_assert(Limit+1<32767 && Width*Width<32767 && sizeof(Node)<=16);
    Node nodes[Width*Width]{};
    short heap[Width*Width]{};
    std::uint32_t stamp{};
    int count{};
    bool Before(int a,int b) const {
        const auto& l=nodes[a];
        const auto& r=nodes[b];
        if (l.f!=r.f) return l.f<r.f;
        return l.g!=r.g ? l.g>r.g : a<b;
    }
    void Place(int pos,int id) {
        heap[pos]=short(id);
        nodes[id].pos=short(pos);
    }
    void Push(int pos,int id) {
        while (pos && Before(id,heap[(pos-1)/2])) {
            Place(pos,heap[(pos-1)/2]);
            pos=(pos-1)/2;
        }
        Place(pos,id);
    }
    int Pop() {
        const int first=heap[0], last=heap[--count];
        nodes[first].pos=-1;
        if (count) {
            int i=0;
            while (2*i+1<count) {
                int child=2*i+1;
                if (child+1<count && Before(heap[child+1],heap[child])) ++child;
                if (!Before(heap[child],last)) break;
                Place(i,heap[child]);
                i=child;
            }
            Place(i,last);
        }
        return first;
    }
public:
    template<bool Memoize=true,class Cost>
    Route Find(int dx,int dy,Cost step) {
        Route result;
        if ((!dx && !dy) || dx < -Span || dx>Span || dy < -Span || dy>Span || Distance(dx,dy)>Span*256) return result;
        if (++stamp==0) {
            for (auto& node:nodes) node.stamp=0;
            ++stamp;
        }
        count=1;
        nodes[Center]={stamp,0,short(Distance(dx,dy)),0,0,0};
        heap[0]=Center;
        const int goal=Center+dy*Width+dx;
        while (count && result.expanded<MaxNodes) {
            const int here=Pop(), g=nodes[here].g;
            if (here==goal) {
                result.cost=g;
                for (int i=here;i!=Center;) {
                    const int d=nodes[i].dir;
                    result.moves[result.length++]=static_cast<unsigned char>(d);
                    i-=DY[d]*Width+DX[d];
                }
                std::reverse(result.moves.begin(),result.moves.begin()+result.length);
                return result;
            }
            ++result.expanded;
            const int x=here%Width-Radius, y=here/Width-Radius;
            for (int d=0;d<8;++d) {
                const int nx=x+DX[d], ny=y+DY[d];
                const int lower=Distance(dx-nx,dy-ny);
                if (g+256+lower>Limit) continue;
                const int id=Center+ny*Width+nx;
                auto& n=nodes[id];
                const bool seen=n.stamp==stamp;
                if (seen && (n.pos==-1 || n.g<=g+256)) continue;
                const int base=Memoize && seen ? n.base : step(nx,ny);
                if (base<256 || base>Limit) {
                    if constexpr (Memoize) n={stamp,0,0,-1,0,0};
                    continue;
                }
                const int next=g+Travel(base,d);
                if (next+lower>Limit || (seen && n.g<=next)) {
                    // The same tile might still fit from a cheaper direction.
                    if (Memoize && !seen) n={stamp,Limit+1,0,-2,short(base),0};
                    continue;
                }
                const int pos=seen && n.pos>=0 ? n.pos : count++;
                n={stamp,short(next),short(next+lower),short(pos),short(base),static_cast<unsigned char>(d)};
                Push(pos,id);
            }
        }
        return result; // Caller falls back to native search, not unreachable.
    }
};
}
