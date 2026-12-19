// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
namespace GameExtensions::Environment {
// Project a clamped beam sample onto its axis. Interpolate depth across a
// row as well as between rows, including horizontal or upward beams.
struct BeamDepth {
    int x,y,source,target;
    double dx,dy;
    BeamDepth(int a,int b,int c,int d,int from,int to)
        : x(a),y(b),source(from),target(to),dx(double(c)-a),dy(double(d)-b) {
        const double length=dx*dx+dy*dy;
        if (length>0.) { dx/=length; dy/=length; }
    }
    int operator()(int col,int row) const {
        const double t=std::clamp((double(col)-x)*dx+(double(row)-y)*dy,0.,1.);
        return source+int(std::lround((double(target)-source)*t));
    }
};
// Inverse isometric projection for a scanline on the receiver's plane.
// Step to each tile edge directly. A wide spot still needs just one
// visibility and height classification per distinct intersected tile.
template<class Emit>
void GroundTiles(int cx,int cy,int left,int y,int width,Emit emit)
{
    constexpr int span=60*256;
    int a=60*cx+256*(left+2*y),b=60*cy+256*(2*y-left);
    auto tile=[](int v){return v>=0 ? v/span : (v+1)/span-1;};
    while (width>0) {
        const int x0=tile(a),y0=tile(b);
        const int n=(std::min)(width,(std::min)(((x0+1)*span-a+255)/256,(b-y0*span)/256+1));
        emit(x0,y0,left,n);
        left+=n;
        width-=n;
        a+=256*n;
        b-=256*n;
    }
}
// Tangents to the projected disk in normalized ellipse coordinates. The
// source may lie left, right, above or below the spot, including level rays.
template<class Paint>
void Beam(int x,int y,int cx,int cy,int rx,int ry,int top,int bottom,Paint paint)
{
    if (rx<=0 || ry<=0 || top>=bottom) return;
    const double u=(double(x)-cx)/rx, v=(double(y)-cy)/ry;
    const double norm=u*u+v*v;
    if (norm<=1.) return; // Entire beam lies inside the footprint.
    const double h=std::sqrt(norm-1.);
    struct Vertex { double x,y; };
    Vertex a{double(x),double(y)},b{cx+rx*(u-v*h)/norm,cy+ry*(v+u*h)/norm},
        c{cx+rx*(u+v*h)/norm,cy+ry*(v-u*h)/norm};
    if (b.y<a.y) std::swap(a,b);
    if (c.y<b.y) std::swap(b,c);
    if (b.y<a.y) std::swap(a,b);
    const auto intersection=[](Vertex from,Vertex to,double row) {
        return from.x+(row-from.y)*(to.x-from.x)/(to.y-from.y);
    };
    // Half-open edges. Each visible scanline uses one logical-surface span.
    const int last=(std::min)(bottom,int(std::ceil(c.y-.5)));
    for (int row=(std::max)(top,int(std::ceil(a.y-.5)));row<last;++row) {
        const double sample=row+.5;
        double l=intersection(a,c,sample);
        double r=sample<b.y ? intersection(a,b,sample) : intersection(b,c,sample);
        if (l>r) std::swap(l,r);
        const int start=int(std::ceil(l-.5)),end=int(std::ceil(r-.5));
        if (end>start) paint(start,row,end-start,12);
    }
}
}
