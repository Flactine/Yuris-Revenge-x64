// SPDX-License-Identifier: GPL-3.0-or-later
#include "hover.h"
#include "parasite.h"
#include "teleport.h"
#include "tube.h"
#include "tunnel.h"
#include "game/extensions/slave_mining_policy.h"

static_assert(!GameExtensions::Counters::OwnsSlaveMining(0,true,false));
static_assert(!GameExtensions::Counters::OwnsSlaveMining(6,true,false));
static_assert(!GameExtensions::Counters::OwnsSlaveMining(4,false,false));
static_assert(GameExtensions::Counters::OwnsSlaveMining(1,true,false));
static_assert(GameExtensions::Counters::OwnsSlaveMining(4,true,false));
static_assert(GameExtensions::Counters::OwnsSlaveMining(5,true,false));
static_assert(GameExtensions::Counters::OwnsSlaveMining(0,false,true));
static_assert(GameExtensions::Counters::OwnsSlaveMining(5,false,true));

struct NativeSaveStateCheck {
    // Use the game's actual COM streams, including the derived Load constructors.
    template<class T, class Change>
    static bool RoundTrip(T& item, Change change)
    {
        IStream* stream = nullptr;
        if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream))) return false;
        const bool saved = SUCCEEDED(item.Save(stream, FALSE));
        change();
        const bool loaded = saved && SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) &&
            SUCCEEDED(item.Load(stream)) && SUCCEEDED(Swizzler.Reset());
        Swizzler.Discard();
        stream->Release();
        return loaded;
    }

    static void Run(void (*check)(bool, const char*))
    {
        const int oldFrame = Frame;
        const int oldID = Scen->UniqueID;
        Frame = 100;
        CheckObjects(check);
        Frame = oldFrame;
        Scen->UniqueID = oldID;
    }

    // Reuse the sparse map from AreaChecks.
    static void Playfield(void (*check)(bool, const char*), TechnoClass& seen, TechnoClass& pending)
    {
        const Rect oldPlay = Map.PlayRect, oldLocal = Map.LocalRect;
        const Coord oldSeen = seen.Position, oldPending = pending.Position;
        const bool previousSeen = seen.IsInPlayfield, previousPending = pending.IsInPlayfield;
        Map.PlayRect = Rect(0, 0, 32, 32);
        const Rect area(2, 2, 24, 20);
        seen.Position = pending.Position = Coord(Cell(0, 0));
        seen.IsInPlayfield = true;
        pending.IsInPlayfield = false;
        Map.Apply_Local_Dimensions(area, true);
        check(seen.IsInPlayfield && !pending.IsInPlayfield,
            "load preserves a departed unit without admitting off-map reinforcements");
        Map.MapClass::Set_Local_Dimensions(area);
        check(!seen.IsInPlayfield && !pending.IsInPlayfield,
            "ordinary mission boundary changes still clear out-of-area flags");

        CellClass inside;
        inside.CellID = Cell(20, 20);
        const int index = 20 * MAP_CELL_H + 20;
        auto* previous = Map.Array[index];
        Map.Array[index] = &inside;
        pending.Position = Coord(inside.CellID);
        Map.Apply_Local_Dimensions(area, true);
        check(!seen.IsInPlayfield && pending.IsInPlayfield,
            "load admits a unit already inside the restored boundary");
        Map.Array[index] = previous;
        seen.Position = oldSeen;
        pending.Position = oldPending;
        seen.IsInPlayfield = previousSeen;
        pending.IsInPlayfield = previousPending;
        Map.PlayRect = oldPlay;
        Map.LocalRect = oldLocal;
    }

    static void CheckObjects(void (*check)(bool, const char*))
    {
        BulletClass bullet;
        const Coord target(256, 512, 0);
        bullet.Fuse.Arm_Fuse(Coord(0, 0, 0), target, 8, 42);
        SpawnManagerClass carrier;
        carrier.UpdateTimer = 10;
        carrier.SpawnTimer = 26;
        SlaveManagerClass slaves;
        slaves.RespawnTimer = 10;
        {
            InfantryClass worker;
            SlaveManagerClass manager;
            auto* node = new SlaveManagerClass::SlaveControl;
            node->Slave = &worker;
            node->State = 4;
            manager.SlaveNodes.Add(node);
            manager.Owner = &worker;
            manager.RegenRate = 17;
            worker.SlaveManager = &manager;
            worker.SlaveOwner = &worker;
            const bool active = GameActive;
            GameActive = false;
            manager.SetOwner(&worker);
            check(manager.Owner == &worker && worker.SlaveManager == &manager && node->Slave == &worker,
                "slave manager self handoff preserves its worker");
            manager.Killed(nullptr, nullptr);
            check(!manager.Owner && !node->Slave && !worker.SlaveOwner && node->State == 6 &&
                node->RespawnTimer.Value() == 17,
                "slave manager teardown detaches workers before callbacks");
            manager.Killed(nullptr, nullptr);
            check(!node->Slave && node->State == 6 && node->RespawnTimer.Value() == 17,
                "repeated slave manager teardown does not retire a worker twice");
            manager.SetOwner(&worker);
            check(manager.Owner == &worker && worker.SlaveManager == &manager,
                "released slave manager can reattach without deleting itself");
            manager.Killed(nullptr, nullptr);
            worker.SlaveManager = nullptr;
            GameActive = active;
        }
        ParasiteClass parasite(nullptr);
        parasite.SuppressionTimer = 32;
        parasite.DamageDeliveryTimer = 11;
        TeleportLocomotionClass teleport;
        teleport.Timer = 24;
        TunnelLocomotionClass tunnel;
        tunnel.DigTimer = 20;
        HoverLocomotionClass hover;
        hover.Facing.Set(DirType(DIR_E));
        Frame += 5;
        check(RoundTrip(bullet, [&] { bullet.Fuse.Timer = 0; }) &&
            bullet.Fuse.Timer() == 37 && bullet.Fuse.Fuse_Checkup(target) == FUSE_WAIT,
            "save round trip preserves projectile lifetime and arming delay");
        check(RoundTrip(carrier, [&] { carrier.UpdateTimer = 0; carrier.SpawnTimer = 0; }) &&
            carrier.UpdateTimer() == 5 && carrier.SpawnTimer() == 21,
            "save round trip preserves carrier update and spawn delays");
        check(RoundTrip(slaves, [&] { slaves.RespawnTimer = 0; }) && slaves.RespawnTimer() == 5,
            "save round trip preserves slave manager gate");
        check(RoundTrip(parasite, [&] { parasite.SuppressionTimer = 0; parasite.DamageDeliveryTimer = 0; }) &&
            parasite.SuppressionTimer() == 27 && parasite.DamageDeliveryTimer() == 6,
            "save round trip preserves parasite suppression and damage delays");
        check(RoundTrip(teleport, [&] { teleport.Timer = 0; }) &&
            teleport.Timer() == 19 && !teleport.Is_Piggybacking(),
            "save round trip preserves teleport delay without a piggyback");
        check(RoundTrip(tunnel, [&] { tunnel.DigTimer = 0; }) &&
            tunnel.DigTimer.Time_Spent() == 5 && tunnel.DigTimer.Progress() == 0.25,
            "save round trip preserves tunnel progress and duration");
        check(RoundTrip(hover, [&] { hover.Facing.Set(DirType(DIR_N)); }) &&
            hover.Facing.Current() == DirType(DIR_E),
            "save round trip preserves hover facing");

        SuperClass super;
        super.Create_ID();
        const int superID = super.ID;
        check(RoundTrip(super, [&] { super.ID = -1; }) && super.ID == superID && superID > 0,
            "save round trip preserves superweapon ID");
        // The tube destructor looks up its entrance even on an otherwise empty test map.
        const bool empty = Map.Array.Length() == 0;
        if (empty) Map.Array.Resize(1);
        auto* previous = empty ? nullptr : Map.Array[0];
        CellClass entrance;
        Map.Array[0] = &entrance;
        {
            TubeClass tube(Cell(0, 0));
            const int tubeID = tube.ID;
            check(RoundTrip(static_cast<AbstractClass&>(tube), [&] { tube.ID = -1; }) &&
                tube.ID == tubeID && tubeID > 0, "save round trip preserves tube ID");
        }
        Map.Array[0] = previous;
        if (empty) Map.Array.Clear();
        Frame += 3;
        check(bullet.Fuse.Fuse_Checkup(target) == FUSE_EXPLODE_CLOSE && carrier.UpdateTimer() == 2,
            "save round trip resumes timers on the original frame");
        carrier.UpdateTimer.Stop();
        check(RoundTrip(carrier, [&] { carrier.UpdateTimer = 1; }) &&
            !carrier.UpdateTimer.Is_Active() && carrier.UpdateTimer() == 2,
            "save round trip keeps a stopped carrier timer paused");
    }
};
