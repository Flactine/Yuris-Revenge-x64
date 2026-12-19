// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
namespace GameExtensions::Units::HubGeometry {
// Retry/preview inspect only this slot's bounded disk; nearest distance wins.
// No map-wide search or occupancy cache is needed for moving blockers.
template<class Legal>
constexpr bool Nearest(int radius,Legal legal,int& x,int& y) {
    if (radius<0 || radius>16) return false;
    if (legal(0,0)) { x=0; y=0; return true; }
    int best=radius*radius+1;
    bool found=false;
    for (int dx=-radius;dx<=radius;++dx) for (int dy=-radius;dy<=radius;++dy) {
        const int distance=dx*dx+dy*dy;
        if (!distance || distance>=best || distance>radius*radius || !legal(dx,dy)) continue;
        best=distance; x=dx; y=dy; found=true;
        if (!distance) return true;
    }
    return found;
}
constexpr int Progress(int64_t left,int total) {
    if (left<=0) return 40;
    if (total<=0 || left>=total) return 0;
    return int((int64_t(total)-left)*40/total);
}
constexpr bool Scatter(bool own,bool alive,bool limbo,bool mobile,bool allowed) {
    return own && alive && !limbo && mobile && allowed;
}
static_assert([] {
    int x=99,y=99;
    if (!Nearest(2,[](int a,int b){return a==1 && b==0;},x,y) || x!=1 || y) return false;
    if (Nearest(0,[](int,int){return false;},x,y)) return false;
    return Nearest(0,[](int a,int b){return !a && !b;},x,y) && !x && !y;
}());
static_assert(Progress(300,300)==0 && Progress(150,300)==20 && Progress(0,300)==40);
static_assert(Progress(-30,0)==40 && Progress(INT64_C(2147483647),1)==0);
static_assert(Scatter(true,true,false,true,true) && !Scatter(false,true,false,true,true));
static_assert(!Scatter(true,true,true,true,true) && !Scatter(true,true,false,false,true));
static_assert(!Scatter(true,false,false,true,true) && !Scatter(true,true,false,true,false));
static_assert([] {
    int calls=0,x=99,y=99;
    if (!Nearest(16,[&](int,int){++calls;return true;},x,y) || calls!=1 || x || y) return false;
    if (Nearest(1,[](int a,int b){return a==1 && b==1;},x,y)) return false;
    if (Nearest(17,[](int,int){return true;},x,y)) return false;
    return Nearest(2,[](int a,int b){return (a==2 && !b) || (a==1 && !b);},x,y) && x==1 && !y;
}());
}
