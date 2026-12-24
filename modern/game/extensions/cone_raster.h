// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "cone_geometry.h"
#include "dsurface.h"

namespace GameExtensions::Environment {
// One span per projected beam row. The footprint additionally splits at
// visibility boundaries. Keep the map cache outside the rasterizer so
// neither the software path nor deferred replay needs to query the scene.
template<class Visible>
inline void RasterCone(Surface& surface,const Rect& viewport,const Rect& clip,
    Point2D a,Point2D bottom,int source,int plane,int cone,const RGBClass& color,
    int groundX,int groundY,bool depth,Visible visible)
{
    const auto draw=[&](int x,int y,int width,int alpha) {
        Rect row=Intersect(Rect(x,y,width,1),clip);
        if (row.Width>0 && row.Height>0) surface.Fill_Rect_Trans(row,color,alpha);
    };
    const int radius=int(std::clamp<int64_t>(int64_t(cone)*30/256,4,120));
    const int height=(std::max)(1,radius/2);

    auto illuminate=[&](int x,int y,int width) {
        // A native raster command evaluates every covered pixel against the
        // current scene depth, including in DX11 command order. It does not
        // write depth or require a CPU readback of the terrain and sprites.
        if (depth) {
            if (width>0) surface.DrawRGBMultiplyingLine(viewport,
                Point2D(x-viewport.X,y-viewport.Y),
                Point2D(x+width-viewport.X,y-viewport.Y),
                color,.28f,plane,plane);
        } else draw(x,y,width,28);
    };
    const BeamDepth z(a.X,a.Y,bottom.X,bottom.Y,source,plane);
    Beam(a.X,a.Y,bottom.X,bottom.Y,radius,height,clip.Y,clip.Y+clip.Height,
        [&](int x,int y,int width,int opacity) {
            if (!depth) { draw(x,y,width,opacity); return; }
            const int left=(std::max)(x,clip.X),right=(std::min)(x+width,clip.X+clip.Width);
            if (left>=right) return;
            surface.DrawRGBMultiplyingLine(viewport,
                Point2D(left-viewport.X,y-viewport.Y),
                Point2D(right-viewport.X,y-viewport.Y),
                color,opacity*.01f,z(left,y),z(right,y));
        });
    const int first=(std::max)(-height,clip.Y-bottom.Y);
    const int last=(std::min)(height,clip.Y+clip.Height-1-bottom.Y);
    for (int y=first;y<=last;++y) {
        int r=int(radius*std::sqrt(1.-double(y*y)/(height*height)));
        const int left=(std::max)(-r,clip.X-bottom.X);
        const int right=(std::min)(r+1,clip.X+clip.Width-bottom.X);
        int start=left;
        GroundTiles(groundX,groundY,left,y,right-left,[&](int x,int cy,int pos,int n) {
            if (visible(x,cy)) return;
            if (start<pos) illuminate(bottom.X+start,bottom.Y+y,pos-start);
            start=pos+n;
        });
        if (start<right) illuminate(bottom.X+start,bottom.Y+y,right-start);
    }
}
}
