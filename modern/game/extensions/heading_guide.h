// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "geometry.h"
#include "yrpp_b3_plans.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// DirectionalSW::BuildDragGuide / PaintDragGuide. The grid adapter supplies
// native cell planes and tactical projection. All screen coordinates are
// relative to TacticalRect, including at non-unit battlefield zoom.
namespace GameExtensions::Heading::GuideArt {
inline constexpr YR_GuideStyleV1 DefaultStyle{sizeof(YR_GuideStyleV1),
    0x7868c2dbu,0x869df8ebu,224,400,3,2.5,1.08,.075,.12,.75,.76,.65,.37};

inline bool Valid(const YR_GuideStyleV1& s)
{
    // Bound work and keep both wing polygons convex even with a third-party
    // provider. A declined or malformed style preserves the legacy guide.
    return s.struct_size==sizeof(s) && (s.rail_argb>>24) && (s.arrow_argb>>24) &&
        s.peak_alpha>=(s.arrow_argb>>24) && s.peak_alpha<=255 &&
        s.pulse_ms>=2 && s.pulse_ms<=60000 && s.phases>0 && s.phases<=64 &&
        s.pitch_cells>=.5 && s.pitch_cells<=16 && s.half_width_cells>0 && s.half_width_cells<=4 &&
        s.rail_bend>0 && s.rail_bend<1 && s.taper>0 && s.taper<=.5 &&
        s.length>0 && s.length<=1 && s.wing>0 && s.wing<=1 &&
        s.shoulder>0 && s.shoulder<1 && s.notch>0 && s.notch<1;
}
inline uint32_t Arrow(const YR_GuideStyleV1& s,unsigned elapsed,unsigned index)
{
    const unsigned cycle=s.pulse_ms*s.phases;
    const unsigned phase=(elapsed%cycle+cycle-(index%s.phases)*s.pulse_ms)%cycle;
    const unsigned base=s.arrow_argb>>24,half=s.pulse_ms/2;
    const unsigned pulse=phase>=2*half ? 0 : (std::min)(phase,2*half-phase);
    return (s.arrow_argb&0xffffffu)|((base+(s.peak_alpha-base)*pulse/half)<<24);
}

struct Point { double x,y; };
struct Polygon {
    // Intersecting a convex quad with four axis-aligned half-planes adds
    // at most four vertices. Never append a crossing twice at a vertex.
    std::array<Point,8> v;
    int n{};
    Polygon Clip(bool horizontal,double bound,bool greater) const {
        Polygon out{};
        if (n<3) return out;
        auto distance=[=](Point p) { return (horizontal?p.y:p.x)-bound; };
        auto a=v[n-1];
        auto da=distance(a);
        for (int i=0;i<n;++i) {
            const auto b=v[i];
            const auto db=distance(b);
            if ((da>0 && db<0) || (da<0 && db>0)) {
                const auto t=da/(da-db);
                out.v[out.n++]={a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t};
            }
            if (greater ? db>=0 : db<=0) out.v[out.n++]=b;
            a=b; da=db;
        }
        return out;
    }
    Polygon Slice(bool horizontal,int base,int size) const {
        return Clip(horizontal,base,true).Clip(horizontal,base+size,false);
    }
    std::pair<double,double> Range(bool horizontal) const {
        double first=horizontal?v[0].y:v[0].x,last=first;
        for (int i=1;i<n;++i) {
            const auto at=horizontal?v[i].y:v[i].x;
            first=(std::min)(at,first); last=(std::max)(at,last);
        }
        return {first,last};
    }
};

// Accumulate only covered scanline spans during the active gesture. A single
// enclosing rectangle would upload an entire viewport for a thin diagonal.
// Non-overlapping strips reuse their storage and the same upload buffer.
class Canvas {
    static constexpr int Rows=48;
    struct Span { int left,right,y; uint32_t color; };
    struct Strip {
        int left{},right{},top{},bottom{};
        std::vector<Span> spans;
    };
    std::vector<Strip> strips;
    std::vector<uint32_t> pixels;
    int width{},height{},first{},last{};
    void Add(int l,int r,int y,uint32_t ink) {
        l=(std::max)(0,l); r=(std::min)(width,r);
        if (l>=r || unsigned(y)>=unsigned(height)) return;
        const int index=y/Rows;
        auto& strip=strips[index];
        if (strip.spans.empty()) {
            strip.left=l; strip.right=r; strip.top=y; strip.bottom=y+1;
            first=(std::min)(first,index); last=(std::max)(last,index);
        } else {
            strip.left=(std::min)(strip.left,l); strip.right=(std::max)(strip.right,r);
            strip.top=(std::min)(strip.top,y); strip.bottom=(std::max)(strip.bottom,y+1);
        }
        strip.spans.push_back({l,r,y,ink});
    }
    static uint32_t Over(uint32_t src,uint32_t dst) {
        // Cliffs can fold two projected planes onto the same pixel.
        if (!dst || (src>>24)==255) return src;
        const unsigned a=(src>>24)*255,b=(dst>>24)*(255-(src>>24)),sum=a+b;
        const auto channel=[=](unsigned shift) {
            return ((((src>>shift)&255)*a+((dst>>shift)&255)*b+sum/2)/sum)<<shift;
        };
        return ((sum+127)/255<<24)|channel(16)|channel(8)|channel(0);
    }
    void Line(Point2D a,Point2D b,uint32_t color) {
        int dx=std::abs(b.X-a.X),dy=-std::abs(b.Y-a.Y),e=dx+dy;
        const int sx=a.X<b.X ? 1 : -1,sy=a.Y<b.Y ? 1 : -1;
        for (;;) {
            Add(a.X,a.X+1,a.Y,color);
            if (a==b) break;
            const int twice=e*2;
            if (twice>=dy) { e+=dy; a.X+=sx; }
            if (twice<=dx) { e+=dx; a.Y+=sy; }
        }
    }
public:
    void Begin(int w,int h) {
        for (int i=first;i<=last && i<int(strips.size());++i) strips[i].spans.clear();
        width=w; height=h;
        strips.resize((h+Rows-1)/Rows);
        first=int(strips.size()); last=-1;
    }
    bool Empty() const { return last<first; }
    void Stroke(Point2D a,Point2D b) {
        Line(a+Point2D(1,1),b+Point2D(1,1),0xff000000u);
        Line(a,b,0xff60ffe7u);
    }
    void Anchor(Point2D p) {
        const auto north=p-Point2D(0,5),east=p+Point2D(6,0);
        const auto south=p+Point2D(0,5),west=p-Point2D(6,0);
        Stroke(north,east); Stroke(east,south); Stroke(south,west); Stroke(west,north);
    }
    void Fill(const Polygon& p,uint32_t color) {
        const auto [top,bottom]=p.Range(true);
        const int end=(std::min)(height,int(std::ceil(bottom-.5)));
        for (int y=(std::max)(0,int(std::ceil(top-.5)));y<end;++y) {
            double xs[8];
            int n=0;
            auto a=p.v[p.n-1];
            for (int i=0;i<p.n;++i) {
                const auto b=p.v[i];
                if ((a.y>y+.5)!=(b.y>y+.5)) {
                    const auto x=a.x+(b.x-a.x)*(y+.5-a.y)/(b.y-a.y);
                    int j=n++;
                    while (j && x<xs[j-1]) { xs[j]=xs[j-1]; --j; }
                    xs[j]=x;
                }
                a=b;
            }
            for (int i=1;i<n;i+=2) Add(int(std::ceil(xs[i-1]-.5)),int(std::ceil(xs[i]-.5)),y,color);
        }
    }
    template<class Draw> void Paint(Draw draw) {
        for (int i=first;i<=last;++i) {
            const auto& s=strips[i];
            if (s.spans.empty()) continue;
            const int w=s.right-s.left,h=s.bottom-s.top;
            pixels.assign(size_t(w)*h,0);
            for (const auto& span:s.spans) {
                auto* row=pixels.data()+size_t(span.y-s.top)*w;
                for (int x=span.left-s.left;x<span.right-s.left;++x) row[x]=Over(span.color,row[x]);
            }
            draw(s.left,s.top,w,h,pixels.data());
        }
    }
};

template<class Grid,class Tile> bool Subdivide(const Grid& grid,const Tile& cell)
{
    if (cell.Ramp) return true;
    if (cell.IsUnderBridge) return false;
    for (int dy=-1;dy<=1;++dy) for (int dx=-1;dx<=1;++dx) {
        const auto* other=grid.Find(cell.CellID.X+dx,cell.CellID.Y+dy);
        if (other && !other->IsUnderBridge && (other->Ramp || other->Height!=cell.Height)) return true;
    }
    return false;
}
template<class Tile> int Floor(const Tile& cell,int x,int y)
{
    const int left=cell.CellID.X*CELL_LEPTON,top=cell.CellID.Y*CELL_LEPTON;
    // Get_Height uses the low eight bits. Clamp shared far edges to this plane.
    return cell.Get_Height(Point2D(std::clamp(x,left,left+CELL_LEPTON-1),std::clamp(y,top,top+CELL_LEPTON-1)));
}
template<class Grid,class Tile> int HeightAt(const Grid& grid,const Tile& cell,int x,int y,bool smooth)
{
    const int floor=Floor(cell,x,y);
    if (cell.IsUnderBridge) return floor+BRIDGE_LEPTON_HEIGHT;
    if (!smooth) return floor;
    const double fx=double(x)/CELL_LEPTON-.5,fy=double(y)/CELL_LEPTON-.5;
    const int west=int(std::floor(fx)),north=int(std::floor(fy));
    auto ease=[](double t) { return t*t*(3.-2.*t); };
    const double wx=ease(fx-west),wy=ease(fy-north);
    int lo=INT_MAX,hi=INT_MIN;
    double sum=0,total=0;
    // The four nearest cell centres agree at shared edges. Do not smooth
    // continuous ramps or blend a bridge into the ground underneath it.
    for (int dy=0;dy<2;++dy) for (int dx=0;dx<2;++dx) {
        const double weight=(dx?wx:1-wx)*(dy?wy:1-wy);
        if (!weight) continue;
        const auto* other=grid.Find(west+dx,north+dy);
        if (!other || other->IsUnderBridge) continue;
        const int edge=Floor(*other,(west+1)*CELL_LEPTON,(north+1)*CELL_LEPTON);
        lo=(std::min)(lo,edge); hi=(std::max)(hi,edge);
        sum+=weight*(other==&cell ? floor : Floor(*other,x,y)); total+=weight;
    }
    return total && hi-lo>=LEVEL_LEPTON_H/2 ? int(std::lround(sum/total)) : floor;
}

template<class Grid> void Terrain(Canvas& canvas,const Grid& grid,const Polygon& shape,uint32_t color)
{
    // One active drag only. Clip by row before looking up cells, so the
    // cost follows the two rails and wing footprints, never the map area.
    constexpr int size=CELL_LEPTON;
    const auto [y0,y1]=shape.Range(true);
    for (int y=(std::max)(0,int(std::floor(y0/size)));y<(std::min)(MAP_CELL_H,int(std::ceil(y1/size)));++y) {
        const auto row=shape.Slice(true,y*size,size);
        if (row.n<3) continue;
        const auto [x0,x1]=row.Range(false);
        for (int x=(std::max)(0,int(std::floor(x0/size)));x<(std::min)(MAP_CELL_W,int(std::ceil(x1/size)));++x) {
            const auto* cell=grid.Find(x,y);
            if (!cell || !grid.Playable(*cell)) continue;
            const bool smooth=Subdivide(grid,*cell);
            const int step=smooth ? size/4 : size;
            for (int py=y*size;py<(y+1)*size;py+=step) {
                const auto strip=smooth ? shape.Slice(true,py,step) : row;
                if (strip.n<3) continue;
                for (int px=x*size;px<(x+1)*size;px+=step) {
                    auto patch=strip.Slice(false,px,step);
                    if (patch.n<3) continue;
                    for (int i=0;i<patch.n;++i) {
                        auto& p=patch.v[i];
                        const int u=int(std::lround(p.x)),v=int(std::lround(p.y));
                        const auto pixel=grid.Project(Coord(u,v,HeightAt(grid,*cell,u,v,smooth)));
                        p={double(pixel.X),double(pixel.Y)};
                    }
                    canvas.Fill(patch,color);
                }
            }
        }
    }
}

template<class Emit> void Pattern(const Coord& start,const Coord& end,double scale,
    const YR_GuideStyleV1& style,unsigned elapsed,Emit emit)
{
    const double dx=end.X-start.X,dy=end.Y-start.Y,distance=std::hypot(dx,dy);
    if (!distance) return;
    const double repeats=distance/(CELL_LEPTON*scale*style.pitch_cells);
    const double width=style.half_width_cells*scale*CELL_LEPTON*(std::min)(1.,repeats)/distance;
    const auto point=[&](double t,double side) {
        return Point{start.X+dx*t-dy*width*side,start.Y+dy*t+dx*width*side};
    };
    const double pitch=(std::min)(1.,1./repeats),taper=(std::min)(style.taper,pitch*.5);
    for (const double edge:{-1.,1.}) {
        emit(Polygon{{point(0,edge),point(taper,edge+style.rail_bend),
            point(1,edge),point(1-taper,edge-style.rail_bend)},4},style.rail_argb);
    }
    const double length=pitch*style.length;
    for (int i=0;i<(std::max)(1,int(repeats));++i) {
        // Anchor spacing at the first cell so adding a chevron does not
        // shift existing ones. Split each chevron into two convex wings.
        const double tip=(i+.5)*pitch+length*.5;
        const auto ink=Arrow(style,elapsed,i);
        for (const double side:{-style.wing,style.wing}) {
            emit(Polygon{{point(tip,0),point(tip-length*style.shoulder,side),
                point(tip-length,side),point(tip-length*style.notch,0)},4},ink);
        }
    }
}
} // namespace GameExtensions::Heading::GuideArt
