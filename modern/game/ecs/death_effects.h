// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace YR::ECS {
// The nine spill positions and the number of draws are part of the native
// simulation. A blocked cell consumes its share and never triggers a reroll.
struct OreSpill {
    template<class Draw,class Place>
    static void Scatter(int amount,Draw draw,Place place) {
        constexpr int offsets[]={-1,2,7,1,4,3,0,5,6};
        for (int offset:offsets) {
            if (amount<=0) break;
            int count=draw();
            if (!count) continue;
            if (count>amount) count=amount;
            place(offset,count);
            amount-=count;
        }
    }
};

// Run after death credit. Every fallible step can synchronously destroy or
// replace the carrier, even when the original caller is a delayed explosion.
struct DeathEffects {
    template<class Runtime>
    static bool Explosion(Runtime& unit) {
        const bool intercept=unit.Intercept();
        if (!intercept && !unit.AllowExplosion()) return true;
        const bool explode=intercept || unit.Explodes();
        const bool permitted=unit.AllowWeapon();
        const bool replace=permitted && unit.SelectReplacement();
        // A replacement weapon alone cannot opt a carrier into cargo loss.
        // A suppressing warhead vetoes the weapon, not native cargo policy.
        if (explode && unit.InheritCargoLoss() && unit.AllowCargoLoss() && !unit.KillCargo()) return false;
        if (!permitted) return true;
        if (replace) {
            if (!unit.AllowReplacement()) return true;
            const bool fired=unit.FireReplacement();
            if (!unit.Resume()) return false;
            if (fired) return true;
        }
        if (!explode) return true;
        unit.FireNative();
        return unit.Resume();
    }

    template<class Runtime>
    static bool Resolve(Runtime& unit,int before) {
        if (!unit.Wreck()) return false;
        if (before>0 && (!unit.AfterKill(before) || !unit.Revenge())) return false;
        if (!unit.ReleaseChildren()) return false;
        if (unit.ForcedCargoLoss() && !unit.KillCargo()) return false;
        unit.Remains();
        if (!unit.ReleaseSlaves()) return false;
        unit.EndDrain();
        // Slot contributions must be withdrawn before ownership changes.
        unit.WithdrawSlots();
        if (!unit.ReleaseControl()) return false;
        unit.Sound();
        if (!unit.Disconnect()) return false;
        unit.StopParticles();
        if (!unit.WaterImpact()) {
            unit.Debris();
            if (!Explosion(unit)) return false;
        }
        return unit.DetonateBomb();
    }
};
}
