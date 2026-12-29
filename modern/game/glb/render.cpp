// SPDX-License-Identifier: GPL-3.0-or-later
#include "render.h"
#include <algorithm>
#include <cmath>
#include <functional>

namespace YR::Glb {
namespace {
#include "lighting.inc"
struct Point { float x, y, z; Triple n; UV uv; };
unsigned texelIndex(const Texels& map,float u,float v)
{
    auto address=[](float x,unsigned size,unsigned mode) {
        if (mode==1) x=std::clamp(x,0.f,1.f);
        else if (mode==2) x=1-std::abs(2*(x*.5f-std::floor(x*.5f))-1);
        else x-=std::floor(x);
        return std::min(size-1,unsigned(x*size));
    };
    return address(u,map.width,map.wrap&3)+map.width*address(v,map.height,map.wrap>>2);
}
unsigned char texel(const Texels& map,float u,float v,unsigned char fallback,unsigned* rgb=nullptr)
{
    if (map.pixels.empty()) return fallback;
    const auto i=texelIndex(map,u,v);
    if (rgb && !map.rgb.empty()) *rgb=map.rgb[i];
    return map.pixels[i];
}
using Tangent=std::array<float,4>;
Triple direction(unsigned code)
{
    return {float(code&1023)-511,float((code>>10)&1023)-511,float((code>>20)&1023)-511};
}
float dot(const float* row, const Triple& v);
Triple cross(const Triple& a,const Triple& b)
{
    return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
}
bool unitLength(Triple& n,float threshold)
{
    const float d=dot(n.data(),n);
    if (!(d>threshold)) return false;
    const float inv=1/std::sqrt(d);
    n={n[0]*inv,n[1]*inv,n[2]*inv};
    return true;
}
Sample sample(const Batch& b, const Point& a, const Point& second, const Point& third,
              float u, float v, float z, const Tangent* frames, const unsigned* ids)
{
    auto blend=[&](float x,float y,float w) { return x+(y-x)*u+(w-x)*v; };
    float x=blend(a.n[0],second.n[0],third.n[0]);
    float y=blend(a.n[1],second.n[1],third.n[1]);
    float depth=blend(a.n[2],second.n[2],third.n[2]);
    float s=blend(a.uv[0],second.uv[0],third.uv[0]);
    float t=blend(a.uv[1],second.uv[1],third.uv[1]);
    if (frames) {
        auto component=[&](int k) {
            return blend(frames[ids[0]][k],frames[ids[1]][k],frames[ids[2]][k]);
        };
        Triple n{x,y,depth};
        const auto code=b.normal.rgb[texelIndex(b.normal,s,t)];
        const float sign=component(3);
        if (code && std::abs(sign)>.5f && unitLength(n,1.e-12f)) {
            Triple axis{component(0),component(1),component(2)};
            const float proj=dot(n.data(),axis);
            for (int k=0;k<3;++k) axis[k]-=n[k]*proj;
            if (unitLength(axis,1.e-10f)) {
                const auto bitangent=cross(n,axis);
                const auto local=direction(code);
                auto mapped=[&](int k) {
                    return axis[k]*local[0]+bitangent[k]*(sign<0 ? -local[1] : local[1])+n[k]*local[2];
                };
                x=mapped(0); y=mapped(1); depth=mapped(2);
            }
        }
    }
    const float scale=1/std::max(1.e-10f,std::abs(x)+std::abs(y)+std::abs(depth));
    x*=scale; y*=scale;
    if (depth<0) {
        const float ox=x;
        x=(1-std::abs(y))*(x>=0 ? 1 : -1);
        y=(1-std::abs(ox))*(y>=0 ? 1 : -1);
    }
    auto encode=[](float f) { return static_cast<unsigned char>(std::clamp(f*127+127.5f,0.f,254.f)); };
    auto rgb=b.rgb;
    const auto base=texel(b.diffuse,s,t,b.tint,&rgb);
    const auto lamp=b.emissive.width ? b.emissive.rgb[texelIndex(b.emissive,s,t)] : b.emission;
    return {z,base,texel(b.metalRough,s,t,b.surface),encode(x),encode(y),rgb,lamp};
}

float dot(const float* row, const Triple& v)
{
    return row[0]*v[0]+row[1]*v[1]+row[2]*v[2];
}

} // namespace

// Orthographic projection. The closer sample has the greater view-space Z.
// A layer keeps four coverage/depth samples per pixel until all parts meet.
Layer ProjectBounds(const Part& part, const Matrix& m)
{
    for (float f : m) if (!(std::abs(f) < 4096.f)) return {};
    auto row = [&](int i) { return m.data()+4*i; };
    auto project = [&](int i, const Triple& p) { return dot(row(i), p)+row(i)[3]; };
    float left=128, right=-128, top=128, bottom=-128;
    for (int n=0; n<8; ++n) {
        Triple p{};
        for (int k=0; k<3; ++k) p[k]=(n&(1<<k)) ? part.hi[k] : part.lo[k];
        const float x=project(0,p), y=-project(1,p);
        left=std::min(left,x); right=std::max(right,x);
        top=std::min(top,y); bottom=std::max(bottom,y);
    }
    Layer image;
    image.x=std::max(-128,int(std::floor(left)));
    image.y=std::max(-128,int(std::floor(top)));
    image.w=std::min(128,int(std::ceil(right)))-image.x;
    image.h=std::min(128,int(std::ceil(bottom)))-image.y;
    if (image.w<=0 || image.h<=0) return {};
    return image;
}

namespace {
Layer raster(const Part& part, const Matrix& m, DeviceView gpu)
{
    auto image=ProjectBounds(part,m);
    if (!image.w) return {};
    auto row = [&](int i) { return m.data()+4*i; };
    auto project = [&](int i, const Triple& p) { return dot(row(i), p)+row(i)[3]; };
    const int width=image.w*2, height=image.h*2;
    image.ramps=part.ramps;
    image.emissive=part.emitters!=0;
    image.samples.resize(size_t(width)*height);
    if (gpu.device && gpu.context && RasterDX(gpu,part,m,image)) {
        image.gpu=true;
        return image;
    }
    // Retain normal and material so lighting changes reuse the same projection.
    std::vector<Point> points;
    std::vector<Tangent> frames;
    const float sign=dot(row(2),cross({m[0],m[1],m[2]},{m[4],m[5],m[6]}))<0 ? -1.f : 1.f;
    size_t work=32000000;
    for (auto& batch:part.batches) {
        points.resize(batch.vertices.size());
        const bool mapped=!batch.tangents.empty();
        if (mapped) frames.resize(points.size());
        for (size_t i=0;i<points.size();++i) {
            const auto& v=batch.vertices[i];
            if (mapped) {
                const unsigned code=batch.tangents[i];
                const auto axis=direction(code);
                frames[i]=code ? Tangent{dot(row(0),axis),dot(row(1),axis),dot(row(2),axis),
                                         code&0x80000000u ? -sign : sign} : Tangent{};
            }
            points[i]={2*(project(0,v.p)-image.x)-.5f, 2*(-project(1,v.p)-image.y)-.5f,
                       project(2,v.p),{dot(row(0),v.n),dot(row(1),v.n),dot(row(2),v.n)},v.uv};
        }
        for (size_t i=0; i<batch.indices.size(); i+=3) {
            const auto& a=points[batch.indices[i]];
            const auto& b=points[batch.indices[i+1]];
            const auto& c=points[batch.indices[i+2]];
            int x0=std::max(0,int(std::ceil(std::min({a.x,b.x,c.x}))));
            int x1=std::min(width-1,int(std::floor(std::max({a.x,b.x,c.x}))));
            if (x0>x1) continue;
            int y0=std::max(0,int(std::ceil(std::min({a.y,b.y,c.y}))));
            int y1=std::min(height-1,int(std::floor(std::max({a.y,b.y,c.y}))));
            if (y0>y1) continue;
            const float bx=b.x-a.x, by=b.y-a.y, cx=c.x-a.x, cy=c.y-a.y;
            const float det=bx*cy-by*cx;
            if (std::abs(det)<1.e-7f) continue;
            const size_t area=size_t(x1-x0+1)*(y1-y0+1);
            if (area>work) return {};
            work-=area;
            const float inv=1.f/det;
            for (int y=y0;y<=y1;++y) {
                auto* line=image.samples.data()+width*y;
                for (int x=x0;x<=x1;++x) {
                    const float u=((x-a.x)*cy-(y-a.y)*cx)*inv;
                    const float v=((y-a.y)*bx-(x-a.x)*by)*inv;
                    if (u<-.00001f || v<-.00001f || u+v>1.00001f) continue;
                    const float z=a.z+u*(b.z-a.z)+v*(c.z-a.z);
                    if (z<=line[x].depth) continue;
                    line[x]=sample(batch,a,b,c,u,v,z,mapped ? frames.data() : nullptr,batch.indices.data()+i);
                }
            }
        }
    }
    return image;
}

}

size_t PoseHash(const Matrix& m)
{
    size_t h=0;
    for (float f:m) h=(h^std::hash<float>{}(f))*1099511628211ull;
    return h;
}

const Layer& Cache::Project(const Part& part, const Matrix& m, DeviceView gpu)
{
    static const Layer hidden{};
    for (const auto f:m) if (!std::isfinite(f)) return hidden;
    const auto hash=PoseHash(m);
    auto range=index.equal_range(hash);
    for (auto i=range.first;i!=range.second;++i) {
        if (i->second->part==&part && i->second->view==m) {
            recent.splice(recent.begin(),recent,i->second);
            return recent.front().layer;
        }
    }
    auto layer=raster(part,m,gpu);
    layer.generation=++serial;
    const size_t cost=layer.Cost();
    while (!recent.empty() && (recent.size()>=64 || bytes+cost>4*1024*1024)) {
        auto last=std::prev(recent.end());
        auto candidates=index.equal_range(PoseHash(last->view));
        for (auto i=candidates.first;i!=candidates.second;++i)
            if (i->second==last) { index.erase(i); break; }
        bytes-=last->layer.Cost();
        recent.pop_back();
    }
    recent.push_front({&part,m,std::move(layer)});
    index.emplace(hash,recent.begin());
    bytes+=cost;
    return recent.front().layer;
}

Lighting Sun(float dx,float dy)
{
    // Opposite the world-space cast, transformed into the game's isometric
    // camera. Keep some frontal fill as the sun passes behind the vehicle.
    auto unit=[](float x,float y,float z) {
        const float f=1/std::sqrt(x*x+y*y+z*z);
        return std::array<float,4>{x*f,y*f,z*f,0};
    };
    auto l=unit(-dx,dy+.8660254f,1.25f-1.7320508f*dy);
    return {l,unit(l[0],l[1],l[2]+1)};
}

void Composite(const std::array<const Layer*,3>& layers, Bitmap& image, Bitmap* shadow, float dx, float dy)
{
    int l=128,t=128,r=-128,b=-128;
    image.emissive=false;
    for (auto p:layers) if (p && p->w && p->h) {
        image.emissive|=p->emissive;
        l=std::min(l,p->x); t=std::min(t,p->y);
        r=std::max(r,p->x+p->w); b=std::max(b,p->y+p->h);
    }
    image.w=image.h=0;
    if (shadow) shadow->w=shadow->h=0;
    if (r<=l || b<=t) return;
    image.x=l; image.y=t; image.w=r-l; image.h=b-t;
    image.pixels.resize(image.w*image.h);
    const unsigned words=image.emissive ? 2 : 1;
    image.rgb.resize(image.pixels.size()*words);
    if (shadow) {
        shadow->x=l-32; shadow->y=t-32;
        shadow->w=image.w+64; shadow->h=image.h+64;
        shadow->pixels.assign(shadow->w*shadow->h,0);
    }
    const auto [light,halfway]=Sun(dx,dy);
    const Ramps* ramps=nullptr;
    for (auto p:layers) if (p && p->ramps) { ramps=p->ramps.get(); break; }
    for (int y=t;y<b;++y) for (int x=l;x<r;++x) {
        Sample q[4]{};
        for (auto p:layers) {
            if (!p || unsigned(x-p->x)>=unsigned(p->w) || unsigned(y-p->y)>=unsigned(p->h)) continue;
            auto* at=p->samples.data()+4*(y-p->y)*p->w+2*(x-p->x);
            for (int i=0;i<4;++i) {
                const auto& s=at[(i&1)+(i>>1)*2*p->w];
                if (s.depth>q[i].depth) q[i]=s;
            }
        }
        unsigned sum[3]{}, ordinary=0;
        if (ramps) for (auto& v:q) if (v.color) {
            const int shade=glbShade(v.nx,v.ny,v.surface,light[0],light[1],light[2],
                                     halfway[0],halfway[1],halfway[2]);
            v.color=(*ramps)[v.color][shade];
            if (v.color<16 || v.color>31) {
                for (int k=0;k<3;++k) {
                    const auto c=(v.rgb>>(8*k))&255u;
                    sum[k]+=std::min(255u,(c*(368+27*shade)+400)/800+std::max(0,shade-22)*4);
                }
                ++ordinary;
            }
        }
        // Pick a covered material by majority. Never average unrelated palette
        // indices: that would leak the owner's color into ordinary metal.
        int count=0, best=0;
        unsigned lamp[3]{},gain=0;
        unsigned char color=0;
        for (auto& v:q) if (v.color) {
            ++count;
            if (v.emission&0xffffffu) {
                gain=std::max(gain,v.emission>>24);
                for (int k=0;k<3;++k) lamp[k]+=(v.emission>>(8*k))&255u;
            }
            int match=0;
            for (const auto& n:q) match+=n.color==v.color;
            if (match>best) { best=match; color=v.color; }
            if (shadow) {
                // Recover height from the 60 degree isometric view. Project
                // visible surfaces onto the ground, independent of team color.
                const auto i=&v-q;
                const float u=x+.25f+.5f*(i&1), w=y+.25f+.5f*(i>>1);
                const float height=std::max(0.f,.5f*v.depth-.8660254f*w);
                int sx=int(std::floor(u+dx*height))-shadow->x;
                int sy=int(std::floor(w+(dy+.8660254f)*height))-shadow->y;
                if (unsigned(sx)<unsigned(shadow->w) && unsigned(sy)<unsigned(shadow->h))
                    shadow->pixels[sy*shadow->w+sx]=1;
            }
        }
        const auto pixel=(y-t)*image.w+x-l;
        image.pixels[pixel]=count>=2 ? color : 0;
        unsigned packed=unsigned(color)<<24;
        if (ordinary) for (int k=0;k<3;++k)
            packed|=((sum[k]+ordinary/2)/ordinary)<<(8*k);
        image.rgb[pixel*words]=count>=2 ? packed : 0;
        if (image.emissive) {
            // Divide by all four samples: partial lens coverage reduces light energy.
            unsigned e=gain<<24;
            for (int k=0;k<3;++k) e|=((lamp[k]+2)/4)<<(8*k);
            image.rgb[pixel*words+1]=count>=2 ? e : 0;
        }
    }
    if (shadow) {
        // Projecting the camera-visible samples leaves hairline cracks on
        // steep faces. Close only gaps bordered on both sides. The second
        // bit marks additions so they never grow back into the source mask.
        const int pitch=shadow->w;
        for (int y=1;y<shadow->h-1;++y) {
            auto* row=shadow->pixels.data()+pitch*y;
            for (int x=1;x<pitch-1;++x) {
                if (!row[x] && ((row[x-1]&row[x+1]&1) || (row[x-pitch]&row[x+pitch]&1)))
                    row[x]=2;
            }
        }
    }
}

Picture& ModelArt::Resolve(const std::array<const Layer*,3>& layers, int minutes, float dx, float dy)
{
    std::array<size_t,3> ids{};
    size_t hash=0;
    for (size_t i=0;i<layers.size();++i) {
        if (layers[i]) ids[i]=layers[i]->generation;
        hash=(hash^ids[i])*1099511628211ull;
    }
    auto& entry=pictures[(hash^(hash>>32))%pictures.size()];
    if (minutes!=entry.minutes || ids!=entry.generation || dx!=entry.dx || dy!=entry.dy) {
        Composite(layers,entry.image,minutes<0 ? nullptr : &entry.shadow,dx,dy);
        entry.minutes=minutes; entry.dx=dx; entry.dy=dy;
        entry.generation=ids;
    }
    return entry;
}
} // namespace YR::Glb
