// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/common_sync.h"
#include "game/common_combat.h"
#include "game/common_economy.h"
#include "game/common_draw.h"
#include "bsurface.h"
#include "saveload.h"
#include "game/frame_trace.h"
#include "network/compressed_events.h"
#include "network/protocol.h"
#include "game/recording_rules.h"
#include "ccfile.h"

extern bool Load_Recording_Values(CCFileClass&);
extern bool Save_Recording_Values(CCFileClass&);
extern void __fastcall Compute_Game_CRC();
extern QueueClass<EventClass, (MAX_EVENTS * 2)> MirrorList;
extern unsigned DAT_00AC51FC;
extern int DAT_00AFA26C;
namespace Game { extern unsigned char EnableMPSyncDebug; }

namespace CommonSyncChecks {
using namespace YR::Common;

static unsigned notices;
static void Display(const ObjectNotice& event) noexcept {
    const auto view = ForLocalDisplay(event);
    notices += view.stamp.frame == Frame;
}

struct Site final : BuildingClass {
    Site(BuildingTypeClass& type, HouseClass& house) : BuildingClass(&type, &house) {
        IsDown = IsDiscoveredByPlayer = true;
        IsInLimbo = false;
        CurrentMission = MISSION_GUARD;
        MissionQueue = MISSION_NONE;
    }
    ~Site() override {
        IsDown = false;
        IsInLimbo = true;
        // Building construction tracks ownership even in a headless, inactive game.
        if (!GameActive && CountedAsOwned && House) House->Tracking_Remove(this);
    }
};

static void CheckCommandLifetime(HouseClass& owner, BuildingTypeClass& type) {
    Site site(type, owner);
    const auto ref = Reference(site);
    auto submit = [&] { return QueueTogglePower(&owner, ref); };
    TargetClass empty;
    auto mission = [&] { return Queue_Mission(TargetClass(&site), MISSION_GUARD_AREA, empty, empty); };
    site.Strength = 1;
    site.IsGoingToBlow = true;
    site.CountDown = 30;
    const auto producer = type.ToBuild;
    type.ToBuild = RTTI_UNITTYPE;
    site.IsLeader = true;
    auto primary = [&] { return site.Active_Click_With(ACTION_SELF, &site, false); };
    Check(Orders::CanOrder(site) && Orders::Request(ref, MISSION_GUARD_AREA, false) == CommandResult::Queued &&
        submit() == CommandResult::Queued && mission() && primary() && OutList.Count == 3,
        "cancellable countdown accepts mission, power and primary input");
    site.DestructionSettled = true;
    Check(!Orders::CanOrder(site) && !site.Commence() && site.MissionQueue == MISSION_NONE &&
        Orders::Request(ref, MISSION_GUARD_AREA, false) == CommandResult::ConditionFailed &&
        !mission() && !primary() && !site.ClickedEvent(EventClass::IDLE) &&
        submit() == CommandResult::ConditionFailed && OutList.Count == 3,
        "settled one-hit-point site refuses new input and drops an earlier mission");
    Queue_AI();
    Check(site.IsOn && site.IsLeader && site.CurrentMission == MISSION_GUARD && site.MissionQueue == MISSION_NONE &&
        !OutList.Count && !DoList.Count, "executing delayed input rechecks settlement");
    type.ToBuild = producer;
    site.IronCurtain(5, &owner, false);
    Check(!site.IsGoingToBlow && !site.DestructionSettled && Orders::CanOrder(site) &&
        submit() == CommandResult::Queued, "cancelling delayed destruction restores eligibility");
    Queue_AI();
    Check(!site.IsOn && submit() == CommandResult::Queued && mission() &&
        Orders::Request(ref, MISSION_GUARD_AREA, false) == CommandResult::Queued,
        "restored site executes normal orders");
    site.Strength = 0;
    Check(!site.Commence() && site.MissionQueue == MISSION_NONE, "dead actor cannot commence its earlier mission");
    Queue_AI();
    Check(!site.IsOn && site.CurrentMission == MISSION_GUARD && site.MissionQueue == MISSION_NONE &&
        !DoList.Count && !OutList.Count, "death after submission blocks both event kinds");
}

static void CheckQueueIsolation(HouseClass& owner, BuildingTypeClass& type, Phase phase) {
    const int seed = Scen->UniqueID;
    TechnoRef ref;
    IStream* stream = nullptr;
    YR::Common::Engine::Transition next(phase);
    {
        Site old(type, owner);
        ref = Reference(old);
        if (phase == Phase::Loading)
            Check(old.FUN_00705D20() && SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
                SUCCEEDED(old.Save(stream, FALSE)), "save an orderable site before issuing commands");
        Check(QueueTogglePower(&owner, ref) == CommandResult::Queued &&
            DoList.Add(OutList.First()) && MirrorList.Add(OutList.First()), "pending local, received and mirrored input");
        Check(!Load_Game("COMMAND_QUEUE_MISSING_INPUT.SAV"), "reject a missing save before switching");
        Check(OutList.Count == 1 && DoList.Count == 1 && MirrorList.Count == 1 && Resolve(ref).object == &old,
            "rejected preflight preserves the running scenario and input");
        Check(next.Begin(GAME_NORMAL), "start scenario replacement");
    }
    auto verify = [&](BuildingClass& replacement) {
        next.Commit();
        Check(Reference(replacement).id == ref.id && Resolve(ref).status == LookupStatus::Expired &&
            !OutList.Count && !DoList.Count && !MirrorList.Count,
            "restart and load discard all old input before reusing IDs");
        Queue_AI();
        Check(replacement.IsOn && QueueTogglePower(&owner, Reference(replacement)) == CommandResult::Queued,
            "same-ID replacement accepts only fresh input");
        Queue_AI();
        Check(!replacement.IsOn, "fresh input executes after replacement");
    };
    if (phase == Phase::Initializing) {
        Scen->UniqueID = seed;
        Site replacement(type, owner);
        verify(replacement);
    } else {
        // Restore the original ID from an actual native building record.
        // The map and owner remain the fixture's existing objects.
        SwizzleLoadScope scope;
        auto image = std::make_unique<unsigned char[]>(sizeof(BuildingClass));
        auto *site = new (image.get()) BuildingClass(NoInitClass());
        ObjectLinks::Register(site);
        const bool restored = stream && SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) &&
            SUCCEEDED(site->Load(stream)) &&
            SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&owner), &owner)) &&
            SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&type), &type)) &&
            SUCCEEDED(Swizzler.Reset());
        Check(restored && site->House == &owner && site->Class == &type && !site->FUN_00705D20(),
            "restore a queued target without the previous session's planning token");
        if (restored) verify(*site);
        site->IsInLimbo = true;
        site->IsDown = false;
        site->CountedAsOwned = false;
        site->~BuildingClass();
        if (stream) stream->Release();
    }
}

static void CheckRecordingProtocol() {
    namespace Replay = YR::Recording;
    struct Recording final : CCFileClass {
        std::array<unsigned char, 2048> data{};
        int length{};
        bool closed{}, shortWrite{};
        int Write(const void* src, int size) override {
            if (unsigned(size) > data.size()) return 0;
            length = size - int(shortWrite);
            std::memcpy(data.data(), src, length);
            return length;
        }
        int Read(void* dst, int size) override {
            const int n = size < length ? size : length;
            std::memcpy(dst, data.data(), n);
            return n;
        }
        void Close() override { closed = true; }
    } file;
    const int seed = Seed;
    Check(Save_Recording_Values(file) && file.length > 12, "save a versioned recording header");
    const int length = file.length;
    const auto original = file.data;
    Seed ^= 1;
    auto rejected = [&] {
        file.closed = false;
        return !Load_Recording_Values(file) && file.closed && Seed == (seed ^ 1) &&
            !Replay::Preparing() && !Replay::Playing();
    };
    for (int version : {NetworkProtocol::Version - 1, NetworkProtocol::Version + 1}) {
        std::memcpy(file.data.data() + 4, &version, sizeof(version));
        Check(rejected(), "a different event protocol cannot change playback settings");
    }
    for (int offset : {8, 12, 16, 20, 24, 28, 32, 36}) {
        // No simulation extension in this fixture. Each word of the empty
        // rule stamp and the mode must match before settings are installed.
        file.data = original;
        file.data[offset] ^= 1;
        Check(rejected(), "bad recording size, rule stamp or game mode refused");
    }
    file.data = original;
    file.data[0] ^= 1;
    Check(rejected(), "unversioned recording refused before playback");
    file.data = original;
    file.length = length - 1;
    Check(rejected(), "truncated recording header leaves the seed unchanged");
    file.length = length;
    Check(Load_Recording_Values(file) && Seed == seed && Replay::Preparing() &&
        Replay::FinishPlayback({}) && Replay::Accept({}), "recording header round trips after rejection");
    Replay::BeginCapture();
    Check(Replay::Capturing() && !Replay::Accept({}), "new recording clears old playback state");
    Replay::Reset();
    Check(!Replay::Capturing() && !Replay::FinishPlayback({}), "no unnegotiated playback");
    constexpr Replay::Summary rules{1, 3, PH_NO_MANUAL_MOVE, 0xabcdef0123456789ull};
    constexpr auto stamp = Replay::Encode(rules);
    auto unknown = stamp;
    unknown.features |= 1u << 10;
    Check(!Replay::PreparePlayback(stamp, false) && !Replay::PreparePlayback(Replay::Encode({}), true) &&
        !Replay::PreparePlayback(unknown, true), "reject missing, unexpected or incompatible policy");
    auto different = rules;
    different.digest ^= 1ull << 50;
    Check(Replay::PreparePlayback(stamp, true) && !Replay::Accept(rules) &&
        !Replay::FinishPlayback(different) && !Replay::Preparing() && !Replay::Accept(rules),
        "map override changes the high digest word and cancels pending playback");
    Check(Replay::PreparePlayback(stamp, true) && Replay::FinishPlayback(rules) &&
        Replay::Accept(rules) && !Replay::Accept(different), "verified playback accepts only matching rules");
    constexpr Replay::Summary waypoints{1, 3, PH_BUILDING_WAYPOINTS, 0x123456789abcdef0ull};
    Check(Replay::PreparePlayback(Replay::Encode(waypoints), 1) &&
        Replay::FinishPlayback(waypoints) && Replay::Accept(waypoints),
        "building waypoint policy needs no optional extension capability");
    Replay::Reset();
    Seed = seed;
    file.closed = false;
    file.shortWrite = true;
    Check(!Save_Recording_Values(file) && file.closed, "short header write disables recording");
}

static void CheckPowerReuse(HouseClass& owner, BuildingTypeClass& type) {
    const int seed = Scen->UniqueID;
    TechnoRef old;
    EventClass off, on;
    unsigned stamp = 0;
    {
        Site before(type, owner);
        old = Reference(before);
        off = EventClass(owner.HeapID, EventClass::POWEROFF, TargetClass(&before));
        on = EventClass(owner.HeapID, EventClass::POWERON, TargetClass(&before));
        Check(QueueTogglePower(&owner, old) == CommandResult::Queued && OutList.Count == 1,
            "queue a switch before same-game ID reuse");
        if (OutList.Count) stamp = OutList.First().Data.Power.Stamp;
        Check(stamp && stamp == off.Data.Power.Stamp && stamp == on.Data.Power.Stamp,
            "all three power events bind the same building lifetime");
    }
    // Force the allocator back in the same tick without changing the scenario,
    // owner or type. This must not require scanning or editing any queued event.
    Scen->UniqueID = seed;
    Site after(type, owner);
    const auto fresh = Reference(after);
    Check(old.generation == fresh.generation && old.id == fresh.id && !Resolve(old).object &&
        after.IsOn && OutList.Count == 1, "reuse only the building ID with the old command pending");
    Queue_AI();
    Check(after.IsOn && !OutList.Count && !DoList.Count, "stale toggle cannot switch a same-ID replacement");
    off.Execute();
    Check(after.IsOn, "stale shutdown cannot switch a same-ID replacement");
    EventClass invalid(owner.HeapID, EventClass::POWEROFF, TargetClass(&after));
    invalid.Data.Power.Stamp = 0;
    invalid.Execute();
    Check(after.IsOn, "an unstamped power command is not a wildcard");
    Check(QueueTogglePower(&owner, fresh) == CommandResult::Queued && OutList.Count == 1 &&
        OutList.First().Data.Power.Stamp != stamp, "fresh command binds the replacement");
    Queue_AI();
    Check(!after.IsOn, "replacement accepts a fresh switch");
    on.Execute();
    Check(!after.IsOn, "stale power-on cannot switch a same-ID replacement");
    EventClass(owner.HeapID, EventClass::POWERON, TargetClass(&after)).Execute();
    Check(after.IsOn, "fresh explicit power-on still executes");
}

static void CheckFailedSwitch(HouseClass& owner, BuildingTypeClass& type) {
    Site site(type, owner);
    const auto ref = Reference(site);
    Check(QueueTogglePower(&owner, ref) == CommandResult::Queued, "submit before an interrupted load");
    {
        Engine::Transition load(Phase::Loading);
        Check(load.Begin(GAME_NORMAL) && !OutList.Count, "accepted load discards old input before restoration");
        EventClass partial(owner.HeapID, EventClass::TOGGLE_POWER, TargetClass(&site));
        Check(DoList.Add(partial), "simulate an event arriving during a failed restore");
    }
    Check(Scenario().phase == Phase::Idle && !DoList.Count, "failure retires partial commands before retry");
    Engine::Transition retry(Phase::Initializing);
    Check(retry.Begin(GAME_NORMAL), "restart after interrupted load");
    retry.Commit();
    Queue_AI();
    Check(site.IsOn && Resolve(ref).status == LookupStatus::Expired, "retry never executes a partial event");
}

static void CheckTechnoCRC(HouseClass& owner, BuildingTypeClass& type) {
    HouseClass rival(owner.Class);
    Site site(type, owner);
    const auto random = Scen->RandomNumber;
    const auto sample = [&] {
        Scen->RandomNumber = random;
        Compute_Game_CRC();
        return DAT_00AC51FC;
    };
    const auto base = sample();
    const auto perturb = [&](auto& field, auto other, const char* label) {
        const auto prior = field;
        field = other;
        Check(field != prior && sample() != base, label);
        field = prior;
        Check(sample() == base, "restoring one field restores the live CRC");
    };
    site.House = &rival;
    Check(site.House == &rival && sample() != base, "live CRC detects owner alone");
    site.House = &owner;
    Check(sample() == base, "restoring the owner restores the live CRC");
    perturb(site.CurrentMission, MISSION_GUARD_AREA, "live CRC detects current mission alone");
    perturb(site.MissionQueue, MISSION_GUARD_AREA, "live CRC detects queued mission alone");
    perturb(site.SuspendedMission, MISSION_MOVE, "live CRC detects suspended mission alone");
    perturb(site.EMPLockRemaining, 7, "live CRC detects EMP alone");
    perturb(site.IsInLimbo, true, "live CRC detects limbo alone");
    perturb(site.IsActive, false, "live CRC detects activity alone");
    perturb(site.IsGoingToBlow, true, "live CRC detects a cancellable countdown alone");
    site.IsGoingToBlow = true;
    site.CountDown = 30;
    const auto countdown = sample();
    site.CountDown = 29;
    Check(sample() != countdown, "live CRC detects the remaining delay of an armed site");
    site.IsGoingToBlow = false;
    site.IsSelected = !site.IsSelected;
    Check(sample() == base, "local selection leaves live CRC unchanged");
    const auto ref = Reference(site);
    Check(TargetTracker.Remove_Index(ref.id) && TargetTracker.Add_Index(ref.id, &site) &&
        !Resolve(ref).object && sample() != base, "live CRC detects a changed building command sequence");
    site.IsSelected = !site.IsSelected;
    Scen->RandomNumber = random;
}

static void CheckTie(BuildingTypeClass& type) {
    HouseTypeClass country("SYNC_AI");
    HouseClass ai(&country);
    Site first(type, ai), second(type, ai);
    const int delay = Rule->TogglePowerDelay, iq = Rule->IQTogglePower;
    Rule->TogglePowerDelay = Rule->IQTogglePower = 0;
    ai.IQ = 2;
    ai.AuxiliaryPower = type.Drain;
    // Reverse creation order. Equal costs and priorities use the house list.
    ai.Buildings.Add(&second);
    ai.Buildings.Add(&first);
    ai.RecalcPower = true;
    ai.Update_Power_AI();
    Check(!second.IsOn && first.IsOn, "equal power candidates follow house registration order");
    ai.Buildings.Delete(&first);
    ai.Buildings.Delete(&second);
    Rule->TogglePowerDelay = delay;
    Rule->IQTogglePower = iq;
}

struct ReplayFrame {
    int frame;
    unsigned draw, crc;
    std::uint64_t random;
    int firstHealth, secondHealth, credits, buildings, pending, nextId;
    bool firstOn, secondOn;
    bool operator==(const ReplayFrame&) const = default;
};

static auto Replay(HouseClass& owner, BuildingTypeClass& type, bool observe) {
    Engine::Transition start(Phase::Initializing);
    Check(start.Begin(GAME_NORMAL), "replay starts a new command stream");
    start.Commit();
    constexpr unsigned seed = 151021967;
    Scen->RandomNumber = Random2Class(seed);
    Frame = 101;
    notices = 0;
    if (observe) Check(ObserveObjects(20, Display), "observe command replay");
    std::array<ReplayFrame, 128> rows{};
    const int credits = owner.Credits;
    const int buildings = owner.CurBuildings;
    owner.Credits = 1000;
    std::FILE* output = nullptr;
    const auto* path = _wgetenv(observe ? L"YR_SYNC_OBSERVED_TRACE" : L"YR_SYNC_BASE_TRACE");
    if (path && *path) Check(!_wfopen_s(&output, path, L"wb"), "open sync frame trace");
    GameTrace::FrameWriter writer(output);
    {
        Site site(type, owner), peer(type, owner);
        site.Strength = peer.Strength = 100;
        peer.Position.X += CELL_LEPTON_W;
        const auto ref = Reference(site);
        const auto other = Reference(peer);
        auto submit = [&] { return QueueTogglePower(&owner, ref); };
        Check(submit() == CommandResult::Queued && OutList.Count == 1 && site.IsOn &&
            OutList.First().ID == owner.HeapID && OutList.First().Frame == Frame &&
            OutList.First().Type == EventClass::TOGGLE_POWER && OutList.First().Data.Power.Stamp == 1,
            "first building gets a reproducible command stamp without local mutation");
        if (OutList.Count) {
            // Loop the original packet through the receiver with a one-tick delay.
            auto& event = OutList.First();
            event.Frame = Frame + 1;
            event.IsExecuted = false;
            std::array<std::uint8_t, sizeof(EventClass)> packet{};
            EventPacket::Store_Header(packet.data(), event);
            OutList.Next();
            std::vector<NetworkEvents::Decoded> decoded;
            Check(!NetworkEvents::Decode_Uncompressed(std::span(packet).first(packet.size() - 1), decoded) &&
                decoded.empty() && !DoList.Count, "truncated power event cannot reach execution");
            Check(NetworkEvents::Decode_Uncompressed(packet, decoded) && decoded.size() == 1 &&
                decoded.front().event.Data.Power.Stamp == 1 &&
                NetworkEvents::Enqueue(decoded, DoList) == 1, "receive the delayed power event");
        }
        bool valid = true, written = true, expected = true;
        // Compare each simulated tick, including the production CRC and its
        // RNG advance. The optional trace uses the normal F2 object/house schema.
        auto writeSite = [&](const BuildingClass& b) {
            return writer.Object({b.Fetch_ID(), RTTI_BUILDING, b.House->Fetch_ID(), b.Position.X,
                b.Position.Y, b.Position.Z, b.Strength, unsigned(b.IsOn) | (unsigned(b.IsPoweredOn) << 1)});
        };
        for (auto& row : rows) {
            const int tick = Frame - 101;
            const auto draw = Scen->RandomNumber();
            const auto state = Scen->RandomNumber.Diagnostic_State_Hash();
            if (tick == 1) expected = false;
            if (Frame == 103) {
                Check(submit() == CommandResult::Queued && submit() == CommandResult::Queued &&
                    OutList.Count == 2 && !site.IsOn, "two clicks queue without changing power");
            }
            if (tick % 8 == 3) {
                valid &= submit() == CommandResult::Queued;
                valid &= QueueTogglePower(&owner, other) == CommandResult::Queued;
                expected = !expected;
            } else if (tick % 8 == 4) {
                Combat::HealthChange change{};
                valid &= Combat::SetHealth(other, peer.Strength - 1, change) == CommandResult::Executed &&
                    change.Delta() == -1;
            } else if (tick % 8 == 5) {
                valid &= Economy::Refund(owner, 7).actual == 7;
            }
            if (observe) {
                unsigned short pixels[16]{};
                BSurface target(4, 4, 2, pixels);
                LocalCanvas canvas(&target, Rect(1, 1, 2, 2));
                valid &= canvas.Fill(Rect(-1, -1, 4, 4), 37) && pixels[5] == 37 && pixels[10] == 37 &&
                    !pixels[0] && !pixels[11] && !pixels[15];
                valid &= !canvas.Image(nullptr, nullptr, 0, Point2D(0, 0)) &&
                    !canvas.Text(nullptr, Point2D(0, 0), 0, TextPrintType(0)) &&
                    submit() == CommandResult::WrongPhase;
            }
            Queue_AI();
            valid &= Resolve(ref).object == &site && Resolve(other).object == &peer &&
                !OutList.Count && DoList.Count == (tick == 0) && site.IsOn == expected &&
                peer.IsOn == (!tick || !expected) && state == Scen->RandomNumber.Diagnostic_State_Hash();
            Compute_Game_CRC();
            const auto after = Scen->RandomNumber.Diagnostic_State_Hash();
            row = {Frame, unsigned(draw), DAT_00AC51FC, after, site.Strength, peer.Strength,
                owner.Credits, owner.CurBuildings, DoList.Count, int(Scen->UniqueID), site.IsOn, peer.IsOn};
            if (output) written &= writer.Begin({Frame, ScenarioCRC, after, 2, 1, 0, seed}) &&
                writeSite(site) && writeSite(peer) &&
                writer.House({owner.Fetch_ID(), owner.Credits, owner.HarvestedCredits,
                    int(owner.BuildStructure), owner.CurBuildings, unsigned(owner.IsDefeated)}) && writer.End();
            valid &= after == Scen->RandomNumber.Diagnostic_State_Hash();
            ++Frame;
        }
        Check(valid && peer.Strength == 84 && owner.Credits == 1112,
            "128 ticks preserve FIFO, alternating power, health, credits and isolated drawing");
        Check(written, "write complete replay with two sites and a house");
        Check(submit() == CommandResult::Queued, "submit before destruction");
    }
    Check(owner.CurBuildings == buildings, "replay releases both owned sites");
    Queue_AI();
    if (output) Check(!std::fclose(output), "finish sync frame trace");
    Check(!DoList.Count && !OutList.Count, "destroyed target command retires safely");
    if (observe) Check(StopObservingObjects(20, Display), "stop command observer");
    Check(notices == (observe ? 4u : 0u), "listener receives creation and removal only");
    owner.Credits = credits;
    return rows;
}
}

#ifdef YR_COMMON_SYNC_PERF
#include "common_sync_perf.inc"
#endif

#include "common_presentation_check.inc"

extern void Reset_Frame_CRC_History(CDTimerClass<FrameTimerClass>&, unsigned (&)[256]);

static void CheckCommonSync(HouseClass& owner) {
    {
        const int saved = Frame;
        unsigned ring[256]{};
        CDTimerClass<FrameTimerClass> delay;
        Frame = 0;
        Reset_Frame_CRC_History(delay, ring);
        Check(delay == 256, "new match skips one CRC history window");
        Frame = 90000;
        ring[0] = ring[255] = 1;
        Reset_Frame_CRC_History(delay, ring);
        Check(delay == 256 && !ring[0] && !ring[255], "late load clears CRC history and restarts the same window");
        Frame += 255;
        Check(delay == 1, "CRC stays gated until the history fills");
        ++Frame;
        Check(delay == 0, "CRC resumes exactly 256 frames after loading");
        Frame = saved;
    }
    using namespace YR::Common;
    using namespace CommonSyncChecks;
    if (OutList.Count || DoList.Count) {
        Check(false, "sync fixture requires empty queues");
        return;
    }
    auto* player = PlayerPtr;
    const auto mode = Session.Type;
    const bool observer = Session.MultiplayerObserver, play = Session.Play, record = Session.Record;
    const bool allowed = Rule->TogglePowerAllowed, human = owner.IsHuman;
    const auto random = Scen->RandomNumber;
    const int frame = Frame;
    PlayerPtr = &owner;
    owner.IsHuman = true;
    Session.Type = GAME_NORMAL;
    Session.MultiplayerObserver = Session.Play = Session.Record = false;
    Rule->TogglePowerAllowed = true;
    YR::Common::Engine::Transition start(Phase::Initializing);
    start.Begin(GAME_NORMAL);
    Check(QueueTogglePower(&owner, {}) == CommandResult::WrongPhase, "no commands before running");
    start.Commit();
    BuildingTypeClass type("SYNC_SITE");
    type.MaxStrength = 100;
    type.Drain = 10;
    CheckTie(type);
    CheckCommonPresentation(owner, type);
    CheckCommandLifetime(owner, type);
    CheckQueueIsolation(owner, type, Phase::Initializing);
    CheckQueueIsolation(owner, type, Phase::Loading);
    CheckFailedSwitch(owner, type);
    CheckPowerReuse(owner, type);
    CheckRecordingProtocol();
    {
        HouseClass rival(owner.Class);
        Site site(type, owner);
        const auto ref = Reference(site);
        auto submit = [&] { return QueueTogglePower(&owner, ref); };
        Session.MultiplayerObserver = true;
        Check(submit() == CommandResult::ConditionFailed, "observer refused");
        Session.MultiplayerObserver = false;
        auto stale = ref;
        ++stale.registration;
        Check(QueueTogglePower(&owner, stale) == CommandResult::InvalidReference &&
            QueueTogglePower(&rival, ref) == CommandResult::ConditionFailed && !OutList.Count,
            "expired registration and foreign sender refused");
        for (int i = 0; i < MAX_EVENTS; ++i) OutList.Add(EventClass(owner.HeapID, EventClass::EMPTY));
        Check(submit() == CommandResult::Queued && OutList.Count == MAX_EVENTS + 1 && site.IsOn,
            "growing the local burst queue preserves the pending toggle without executing it");
        Queue_AI();
        Check(!OutList.Count && !DoList.Count && !site.IsOn, "the queued toggle executes once after growth");
        site.IsOn = true;
        OutList.Init();
        Check(submit() == CommandResult::Queued, "queue before discard");
        OutList.Init();
        Check(submit() == CommandResult::Queued && submit() == CommandResult::Queued, "double click after reset");
        Queue_AI();
        Check(site.IsOn && !DoList.Count && !OutList.Count, "two toggles restore power after reset");
        Check(submit() == CommandResult::Queued, "queue before ownership loss");
        site.House = &rival;
        Queue_AI();
        site.House = &owner;
        Check(site.IsOn && !DoList.Count && !OutList.Count, "execution rechecks sender ownership");
        // Fill the real ring once. Already executed records free all slots
        // during Clean_DoList, after the failed transfer on this tick.
        EventClass done(owner.HeapID, EventClass::EMPTY);
        done.IsExecuted = true;
        for (int i = 0; i < MAX_EVENTS * 128; ++i) DoList.Add(done, 0);
        Check(submit() == CommandResult::Queued, "accept with offline execution ring at capacity");
        Queue_AI();
        Check(OutList.Count == 1 && !DoList.Count && site.IsOn, "full execution ring retains pending input");
        ++Frame;
        Queue_AI();
        Check(!OutList.Count && !DoList.Count && !site.IsOn, "retained command executes next offline tick");
    }
    const int id = Scen->UniqueID;
    const auto crc = DAT_00AC51FC;
    const auto priorRandom = DAT_00AFA26C;
    const auto debug = Game::EnableMPSyncDebug;
    Game::EnableMPSyncDebug = 0;
    CheckTechnoCRC(owner, type);
    Scen->UniqueID = id;
    const auto baseline = Replay(owner, type, false);
    Scen->UniqueID = id; // all first-pass objects have been destroyed
    Check(baseline == Replay(owner, type, true), "128 live CRCs, simulation state and RNG match with observers");
    Game::EnableMPSyncDebug = debug;
    DAT_00AC51FC = crc;
    DAT_00AFA26C = priorRandom;
#ifdef YR_COMMON_SYNC_PERF
    CommonSyncChecks::Benchmark(type, owner);
#endif
    YR::Common::Engine::Retire();
    Scen->RandomNumber = random;
    Frame = frame;
    Rule->TogglePowerAllowed = allowed;
    owner.IsHuman = human;
    PlayerPtr = player;
    Session.MultiplayerObserver = observer;
    Session.Play = play;
    Session.Record = record;
    Session.Type = mode;
}
