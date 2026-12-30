// SPDX-License-Identifier: GPL-3.0-or-later
#include "persistence/stream_fixture.h"
#include "game/ecs/wave_turn.h"
#include "persiststream.h"
#include "warhead.h"

namespace YR::Tests {
struct WaveTurns {
    static void Run(void (*check)(bool,const char*), HouseClass& owner)
    {
        const int before=Waves.Count(), pending=ObjectsToDelete.Count();
        const int length=Map.Array.Length();
        const int row=MAP_CELL_H;
        if (length<row+4) Map.Array.Resize(row+4);
        CellClass cells[4];
        CellClass* old[4]{};
        for (int i=0;i<4;++i) {
            if (row+i<length) old[i]=Map.Array[row+i];
            auto& tile=cells[i];
            tile.CellID=Cell(i,1);
            tile.IsUnderBridge=false;
            tile.Height=tile.Ramp=0;
            tile.Overlay=OVERLAY_NONE;
            tile.OccupierPtr=nullptr;
            Map.Array[row+i]=&tile;
        }
        struct Victim final : UnitClass {
            int sum{};
            UnitClass* replace{};
            WaveClass* dispose{};
            WaveClass* recur{};
            ResultType Take_Damage(int& damage,int,WarheadTypeClass const*,TechnoClass*,bool,bool,HouseClass*) override {
                sum+=damage;
                damage=0;
                if (replace) {
                    const auto id=replace->Fetch_ID();
                    Next=nullptr;
                    TargetTracker.Remove_Index(id);
                    TargetTracker.Add_Index(id,replace);
                    replace=nullptr;
                }
                if (recur) {
                    auto* wave=recur;
                    recur=nullptr;
                    wave->AI();
                }
                if (dispose) { delete dispose; dispose=nullptr; }
                return RESULT_NONE;
            }
            ~Victim() override {
                Next=nullptr;
                IsDown=false;
                IsInLimbo=true;
                Class=nullptr;
                House=nullptr;
            }
        };
        UnitTypeClass type("E11_WV");
        WarheadTypeClass warhead("E11_SONIC");
        WeaponTypeClass gun("E11_WAVE");
        gun.WarheadPtr=&warhead;
        gun.AmbientDamage=17;
        Victim firer,first,reused,tail;
        for (auto* actor: {&firer,&first,&reused,&tail}) {
            actor->Class=&type;
            actor->House=&owner;
            actor->Strength=100;
            actor->IsActive=actor->IsDown=true;
            actor->IsInLimbo=false;
            actor->Position=Coord(384,384,0);
        }
        auto setup=[&](WaveClass& wave) {
            wave.Type=WAVE_LASER;
            wave.WaveShape.Count=6;
            wave.Source=&firer;
            wave.Target=&cells[3];
            wave.WeaponSlot=1;
            wave.FiringWeapon=&gun;
            wave.StartCoord=cells[0].CellID.As_Coord();
            wave.EndCoord=cells[3].CellID.As_Coord();
            wave.WaveStartLeftCoord=wave.WaveStartRightCoord=wave.StartCoord;
            wave.WaveEndLeftCoord=wave.WaveEndRightCoord=wave.EndCoord;
            wave.WaveProgress=1.;
            wave.FadeProgress=0.;
            wave.LaserEC=100;
            wave.Wave_Recalc_Affected_Cells();
        };
        {
            WaveClass beam;
            {
                CellClass temporary;
                temporary.CellID=Cell(2,1);
                beam.Target=&temporary;
                Detach_This_From_All(&temporary,true);
                check(beam.Target==&temporary,"E11 a surviving ground cell keeps its wave after wall removal");
            }
            check(!beam.Target,"E11 a retired cell cannot remain a wave target");
        }
        StreamFixture image;
        {
            WaveClass wave;
            gun.AmbientDamage=0;
            setup(wave);
            check(!wave.AffectedCells.Count() && !wave.AffectedCells.Length(),
                "E11 purely visual wave builds no damage path and allocates no cell storage");
            wave.Position=wave.StartCoord;
            Logic.Submit(&wave);
            const auto idle=SampleEffectSync();
            --wave.LaserEC;
            check(idle==SampleEffectSync(),"E12 pure wave fade is outside the live CRC");
            ++wave.LaserEC;
            gun.AmbientDamage=17;
            wave.Wave_Recalc_Affected_Cells();
            const auto ordered=[&](const WaveClass& obj,int start) {
                if (obj.AffectedCells.Count()!=4-start) return false;
                for (int i=start;i<4;++i) if (obj.AffectedCells[i-start]!=cells[i].CellID) return false;
                return true;
            };
            check(ordered(wave,1),"E11 active wave samples the original path without its muzzle");
            const auto combat=SampleEffectSync();
            if (wave.AffectedCells.Count()>1) {
                const auto saved=wave.AffectedCells[1];
                wave.AffectedCells[1]=cells[0].CellID;
                check(combat!=SampleEffectSync(),"E12 live CRC sees a different intermediate damage cell");
                wave.AffectedCells[1]=saved;
            }
            --wave.LaserEC;
            check(combat!=SampleEffectSync(),"E12 live CRC sees the last damage pulse approaching");
            ++wave.LaserEC;
            Logic.Remove(&wave);
            wave.IsWaveActive=false;
            bool both=true;
            for (auto facing: {FACING_N,FACING_S}) {
                wave.Direction=facing;
                wave.Wave_Recalc_Affected_Cells();
                both &= ordered(wave,0);
            }
            check(both,"E11 fading wave merges the center and either edge in first-encounter order");
            wave.IsWaveActive=true;
            wave.Wave_Recalc_Affected_Cells();
            auto* storage=&wave.AffectedCells[0];
            wave.Wave_Recalc_Affected_Cells();
            check(storage==&wave.AffectedCells[0] && ordered(wave,1),"E11 moving geometry reuses the wave's cell allocation");
            cells[1].OccupierPtr=&firer;
            firer.Next=&first;
            first.Next=&reused;
            reused.Next=&tail;
            first.replace=&reused;
            first.recur=&wave;
            wave.AI();
            check(!firer.sum && first.sum==17 && !reused.sum && tail.sum==17 && wave.LaserEC==94,
                "E11 wave skips its owner and recycled victim, preserves later hits and rejects nested delivery");
            firer.Next=nullptr;
            reused.Next=nullptr;
            cells[1].OccupierPtr=nullptr;
            cells[2].OccupierPtr=&reused;
            wave.AI();
            check(reused.sum==17 && first.sum==17 && tail.sum==17 && wave.LaserEC==88,
                "E11 static beam resolves a moved occupant from the current grid each turn");
            cells[2].OccupierPtr=nullptr;
            check(SUCCEEDED(wave.Save(&image,FALSE)),"E11 save a charged wave with an ordered coordinate path");
            StreamFixture broken;
            broken.shortWriteOn=1;
            check(FAILED(wave.Save(&broken,FALSE)) && broken.writes==1,"E11 wave tail never masks a failed native image write");
        }
        {
            WaveClass restored;
            SwizzleLoadScope scope;
            check(SUCCEEDED(image.Seek({},STREAM_SEEK_SET,nullptr)) && SUCCEEDED(restored.Load(&image)),
                "E11 restore wave shape and bounded cell coordinates");
            Swizzler.Announce(reinterpret_cast<SwizzleID>(&firer),&firer,RTTI_UNIT);
            Swizzler.Announce(reinterpret_cast<SwizzleID>(&cells[3]),&cells[3],RTTI_CELL);
            Swizzler.Announce(reinterpret_cast<SwizzleID>(&gun),&gun,RTTI_WEAPONTYPE);
            check(SUCCEEDED(Swizzler.Reset()) && restored.FiringWeapon==&gun && restored.Source==&firer &&
                restored.Target==&cells[3] && restored.WaveShape.Vertices==&restored.ActiveWave.StartMiddle &&
                restored.AffectedCells.Count()==3 && restored.AffectedCells[2]==Cell(3,1) &&
                restored.LaserEC==88,"E11 restored wave retains its source, ground target, phase and path without tile pointers");
            CellClass replacement;
            replacement.CellID=cells[1].CellID;
            replacement.Overlay=OVERLAY_NONE;
            replacement.OccupierPtr=&tail;
            Map.Array[row+1]=&replacement;
            restored.AI();
            check(tail.sum==34 && restored.LaserEC==82,"E11 wave hits the replacement tile, never a saved tile address");
            replacement.OccupierPtr=nullptr;
            Map.Array[row+1]=&cells[1];
        }
        {
            WaveClass partial;
            SwizzleLoadScope scope;
            STATSTG info{};
            image.Stat(&info,STATFLAG_NONAME);
            --info.cbSize.QuadPart;
            check(SUCCEEDED(image.SetSize(info.cbSize)) && SUCCEEDED(image.Seek({},STREAM_SEEK_SET,nullptr)) &&
                FAILED(partial.Load(&image)) && !partial.AffectedCells.Count(),
                "E11 truncated wave path is rejected without publishing partial coordinates");
        }
        {
            auto* wave=new WaveClass;
            setup(*wave);
            cells[1].OccupierPtr=&first;
            cells[2].OccupierPtr=&tail;
            first.dispose=wave;
            wave->AI();
            check(first.sum==34 && tail.sum==34 && !first.dispose,
                "E11 wave retirement in a damage callback stops the current and later cells");
            cells[1].OccupierPtr=cells[2].OccupierPtr=nullptr;
        }
        for (int i=0;i<4;++i) Map.Array[row+i]=old[i];
        Map.Array.Resize(length);
        check(Waves.Count()==before && ObjectsToDelete.Count()==pending,
            "E11 wave restoration and immediate retirement return to the original registries");
    }
};
}
