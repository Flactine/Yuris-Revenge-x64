// SPDX-License-Identifier: GPL-3.0-or-later
// The view tilts by -60 degrees. Recover the model's world height from
// view Y and Z, remove the height from screen Y and cast along the sun.
// These rows transform model coordinates directly to ground bitmap X,Y.
void Ground::Add(int slot,const Part& part,const Matrix& pose,float dx,float dy)
{
    auto& m=projection[slot];
    for (int i=0;i<4;++i) {
        const float h=.8660254f*pose[i+4]+.5f*pose[i+8];
        m[i]=pose[i]+dx*h;
        m[i+4]=-pose[i+4]+(dy+.8660254f)*h;
    }
    for (int axis=0;axis<2;++axis) {
        const auto* row=m.data()+axis*4;
        float lo=row[3], hi=lo;
        for (int k=0;k<3;++k) {
            const float a=row[k]*part.lo[k], b=row[k]*part.hi[k];
            lo+=std::min(a,b);
            hi+=std::max(a,b);
        }
        lower[axis]=std::min(lower[axis],int(std::floor(std::clamp(lo,-160.f,160.f))));
        upper[axis]=std::max(upper[axis],int(std::ceil(std::clamp(hi,-160.f,160.f))));
    }
}

void Ground::Bounds(Bitmap& out) const
{
    out.x=lower[0]; out.y=lower[1];
    out.w=std::max(0,upper[0]-out.x);
    out.h=std::max(0,upper[1]-out.y);
    out.pixels.resize(out.w*out.h);
}

namespace {
// Quantize before the coverage test just like the dedicated DX11 pass.
// The top-left rule gives adjacent triangles one shared edge owner.
struct GroundPoint { int x,y; };
static long long edge(GroundPoint a,GroundPoint b,GroundPoint p)
{
    return (long long)(b.x-a.x)*(p.y-a.y)-(long long)(b.y-a.y)*(p.x-a.x);
}
static int bias(GroundPoint a,GroundPoint b)
{
    return b.y<a.y || (a.y==b.y && b.x>a.x) ? 0 : -1;
}
static void GroundMask(const std::array<const Layer*,3>& layers,Bitmap& out,float dx,float dy)
{
    Ground ground;
    for (int i=0;i<3;++i)
        if (layers[i] && layers[i]->caster)
            ground.Add(i,*layers[i]->caster,layers[i]->pose,dx,dy);
    ground.Bounds(out);
    if (!out.w || !out.h) return;
    std::fill(out.pixels.begin(),out.pixels.end(),0);
    std::vector<GroundPoint> points;
    size_t budget=32000000;
    for (int i=0;i<3;++i) {
        if (!layers[i] || !layers[i]->caster) continue;
        const auto& m=ground.projection[i];
        for (const auto& batch:layers[i]->caster->batches) {
            points.resize(batch.vertices.size());
            for (size_t j=0;j<points.size();++j) {
                const auto& p=batch.vertices[j].p;
                points[j]={int(std::nearbyint((dot(m.data(),p)+m[3])*32))-32*out.x,
                    int(std::nearbyint((dot(m.data()+4,p)+m[7])*32))-32*out.y};
            }
            for (size_t k=0;k<batch.indices.size();k+=3) {
                auto a=points[batch.indices[k]], b=points[batch.indices[k+1]], c=points[batch.indices[k+2]];
                const auto area=edge(a,b,c);
                if (!area) continue;
                if (area<0) std::swap(b,c);
                const int l=std::max(0,(std::min({a.x,b.x,c.x})+7)/16);
                const int t=std::max(0,(std::min({a.y,b.y,c.y})+7)/16);
                const int r=std::min(out.w*2,(std::max({a.x,b.x,c.x})+8)/16);
                const int bot=std::min(out.h*2,(std::max({a.y,b.y,c.y})+8)/16);
                if (l>=r || t>=bot) continue;
                const size_t work=size_t(r-l)*(bot-t);
                if (work>budget) { out.w=out.h=0; return; }
                budget-=work;
                const int ab=bias(a,b),bc=bias(b,c),ca=bias(c,a);
                for (int y=t;y<bot;++y) {
                    auto* row=out.pixels.data()+(y/2)*out.w;
                    for (int x=l;x<r;++x) {
                        const GroundPoint p{x*16+8,y*16+8};
                        if (!row[x/2] && edge(a,b,p)+ab>=0 && edge(b,c,p)+bc>=0 && edge(c,a,p)+ca>=0)
                            row[x/2]=1;
                    }
                }
            }
        }
    }
}
}
