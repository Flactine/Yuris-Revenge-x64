// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "coord.h"
#include "geometry.h"
#include <climits>
#include <cstdint>

namespace YR::ECS {
// Terrain on the spread cells is resolved before their occupants are
// collected. This stage must not move into the center-only aftermath.
struct SpreadOverlay {
    enum class Ore { Leave, Replace, Chain };
    static Ore Action(int levels,bool ore,bool reactive,bool destroyOre,bool chain) {
        if (ore && levels>=0) return levels ? Ore::Replace : Ore::Leave;
        return chain && reactive && (!ore || destroyOre) ? Ore::Chain : Ore::Leave;
    }

    template<class Draw>
    static int Consume(int available,Draw draw) {
        return available>1 && draw(0,99)<5*available ? available/2 : 0;
    }

    static int Power(int power,int levels) {
        const auto product=std::int64_t(power)*levels;
        return product>INT_MAX ? INT_MAX : product>0 ? int(product) : 0;
    }
    static int ArtPower(int damage) { return damage>INT_MAX/4 ? INT_MAX : damage*4; }

    template<class Draw>
    static int Delay(bool eligible,Draw draw) {
        return eligible && draw(0,99)<80 ? draw(15,120) : 0;
    }
};

struct BlastRock {
    static double Force(int strength) { return strength>=400 ? 4. : strength*.01; }

    static Coord Offset(Coord target,const Coord& source) {
        TPoint3D<float> dir(float(source.X-target.X),float(source.Y-target.Y),float(source.Z-target.Z));
        dir=dir.Normalize()*10.f;
        target+=Coord(int(dir.X),int(dir.Y),int(dir.Z));
        return target;
    }

    // Center-only shocks need neither a neighborhood walk nor an
    // occupant lookup if there is no firer to establish the direction.
    template<class Visit>
    static void Cells(Cell origin,bool spread,bool source,Visit visit) {
        if (!spread) {
            if (source) visit(origin,true);
            return;
        }
        for (int x=origin.X-3;x<=origin.X+3;++x)
            for (int y=origin.Y-3;y<=origin.Y+3;++y)
                visit(Cell(x,y),source && x==origin.X && y==origin.Y);
    }
};

struct BridgeStrike {
    bool forced;
    int damage;

    static bool Middle(int tile,int first,int second) {
        return (tile>=first && tile<=first+3) || (tile>=second && tile<=second+3);
    }
    static bool InHeight(int z,int height) {
        return z<=BRIDGE_LEPTON_HEIGHT+LEVEL_LEPTON_H*(height+1) &&
               z>BRIDGE_LEPTON_HEIGHT+LEVEL_LEPTON_H*(height-2);
    }

    // Only elevated spans have intermediate damage frames. A failed
    // attempt can change the visual frame and must still request redraw.
    template<class Draw,class Damage,class Clear,class Redraw>
    void Apply(bool elevated,Draw draw,Damage strike,Clear clear,Redraw redraw) const {
        if (!forced && draw()>=damage) return;
        const int attempts=elevated && forced ? 4 : 1;
        for (int i=0;i<attempts;++i) {
            if (strike()) {
                clear();
                break;
            }
        }
        if (elevated) redraw();
    }
};

struct BlastAftermath {
    template<class Tile>
    static bool Wave(const Tile& tile,int z,int ground) {
        return z<ground+LEVEL_LEPTON_H*2 && !tile.IsUnderBridge && !tile.IsBridgeDeck &&
            tile.Land_Type()==LAND_WATER && !tile.IsFogged && !tile.Is_Shrouded();
    }

    template<class Runtime>
    static void Barrel(Runtime& world) {
        // Remove first: the nested explosion can revisit the same cell.
        world.RemoveBarrel();
        world.DetonateBarrel();
        for (int i=0;i<world.DebrisCount();++i) {
            if (!world.Chance(15)) continue;
            world.Debris(i);
            break;
        }
        if (world.Chance(25)) world.Smoke();
    }

    template<class Runtime>
    static int Apply(Runtime& world,bool blocked,bool hit,int strength,bool allowZero) {
        if (blocked) return 2;
        if (strength || allowZero) {
            world.Rock();
            world.Cliff();
            world.Water();
            world.Bridges();
            if (world.Explosive()) Barrel(world);
            world.Particles();
        }
        return hit ? 0 : 1;
    }
};
}
