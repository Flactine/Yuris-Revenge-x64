// SPDX-License-Identifier: GPL-3.0-or-later
// Run with check_type_selection.ps1 after building the x64 game.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "_rules.h"
#include "_map.h"
#include "globals.h"
#include "event.h"
#include "queue.h"
#include "planning.h"
#include "keyboard.h"
#include "command.h"
#include "index.h"
#include "_command.h"
#include "mainloop.h"
#include "game/type_select.h"
#include <vector>
#include "house.h"
#include "houstype.h"
#include "rules.h"
#include "scenario.h"
#include "session.h"
#include "tactical.h"
#include "techno.h"
#include "unittype.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

using NameList = DynamicVectorClass<char const *>;
NameList * FUN_00732D10();
void __fastcall FUN_00732950();
void __fastcall FUN_00732280(bool clear);
bool IsTypeSelecting();
extern KeyboardClass* Keyboard;
extern bool UserInputLocked;
void __fastcall Modern_Type_Select_Visible(char const * name, char const * deploys_into, char const * undeploys_into);
extern bool DAT_00B0FE64;
extern bool AllowVoice;
extern QueueClass<EventClass, MAX_EVENTS * 2> MirrorList;
bool __fastcall Planning_Can_Add();
void __fastcall Planning_Remove_Node(PlanningNodeClass*);
int __fastcall Planning_Count(int);
void __fastcall Planning_Update();
extern bool DAT_00AC4CB0;
extern int DAT_00AC4C90;
int __fastcall Add_Compressed_Events(void*, int, int, int, int, int*);
int __fastcall Extract_Compressed_Events(void*, int);
bool __fastcall Planning_Add_Order(TechnoClass*, EventClass*);
int __fastcall Planning_Event_Result(PlanningTokenClass*, EventClass const&);

namespace {

struct SelectionUnit final : TechnoClass {
    SelectionUnit(UnitTypeClass const &type, HouseClass &owner) : TechnoClass(&owner), type_(&type)
    {
        House = &owner;
        IsInLimbo = false;
        IsActive = true;
    }
    HRESULT STDMETHODCALLTYPE GetClassID(CLSID *) override { return E_NOTIMPL; }
    RTTIType Fetch_RTTI() const override { return RTTI_UNIT; }
    int Fetch_Object_Size() const override { return sizeof(*this); }
    ObjectTypeClass const * Class_Of() const override { return type_; }
    void Death_Announcement(TechnoClass const *) const override {}
    bool ForceCreate(Coord &, unsigned) override { return false; }

    UnitTypeClass const *type_;
};

void Require(bool condition, char const *message)
{
    if (condition) return;
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(EXIT_FAILURE);
}

bool Select_Type()
{
    __try {
        FUN_00732950();
        return true;
    } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        std::fputs("FAIL: the production type-selection command accessed an invalid address\n", stderr);
        return false;
    }
}

} // namespace

int main()
{
    RulesClass rules;
    Rule = &rules;
    ScenarioClass scenario;
    Scen = &scenario;
    Session.Type = GAME_NORMAL;
    AllowVoice = false;

    HouseTypeClass playerType("SELECT_PLAYER"), enemyType("SELECT_ENEMY");
    HouseClass player(&playerType), enemy(&enemyType);
    PlayerPtr = &player;
    player.IsPlayerControl = true;
    enemy.IsPlayerControl = false;

    UnitTypeClass same("TYPE_TEST_A"), different("TYPE_TEST_B");
    same.IsSelectable = different.IsSelectable = true;
    same.IsSelectableCombatant = different.IsSelectableCombatant = true;
    Tactical tactical;
    SelectionUnit seed(same, player), visible(same, player), offscreen(same, player);
    SelectionUnit other(different, player), hostile(same, enemy), disabled(same, player);
    disabled.Deactivated = true;
    Require(tactical.Add_To_Selectables(&seed, Point2D(10, 10))
            && tactical.Add_To_Selectables(&visible, Point2D(40, 10))
            && tactical.Add_To_Selectables(&other, Point2D(70, 10))
            && tactical.Add_To_Selectables(&hostile, Point2D(100, 10))
            && tactical.Add_To_Selectables(&disabled, Point2D(130, 10)), "register the visible units");
    EventClass placeholder;
    placeholder.ID = -1;
    placeholder.IsExecuted = false;
    placeholder.Execute();
    placeholder.Type = EventClass::LAST_EVENT;
    placeholder.Execute();
    Require(!placeholder.IsExecuted && !CurrentObject.Count(), "empty and unknown commands ignore invalid senders");
    Require(seed.Select(), "select the seed through the game selection API");
    {
        const std::unique_ptr<NameList> names(FUN_00732D10());
        Require(reinterpret_cast<std::uintptr_t>(names.get()) > UINT32_MAX,
                "the game builds the name list above the 32-bit address boundary");
        Require(names->Count() == 1 && std::strcmp((*names)[0], "TYPE_TEST_A") == 0, "collect the seed's name");
    }
    std::puts("PASS: the production name list is allocated above 4 GiB");

    DAT_00B0FE64 = true;
    if (!Select_Type()) return EXIT_FAILURE;
    Require(seed.IsSelected && visible.IsSelected && !offscreen.IsSelected && !DAT_00B0FE64
              && CurrentObject.Count() == 2, "first selection resets the scope and adds only a visible match");
    Require(!other.IsSelected && !hostile.IsSelected && !disabled.IsSelected, "reject unrelated or unavailable objects");

    using YR::Input::ProcessTypeSelect;
    auto& hold = YR::Input::typeSelect;
    KeyboardClass keyboard;
    auto* savedKeyboard = Keyboard;
    Keyboard = &keyboard;
    struct TestBinding final : CommandClass {
        char const* Get_Unique_Name() const override { return "TypeSelect"; }
        wchar_t const* Get_Category() const override { return L"Selection"; }
        wchar_t const* Get_Description() const override { return L""; }
        bool ExtraTriggerCondition(int) const override { return true; }
        void Execute(int key) const override { YR::Input::ProcessTypeSelect(key); }
    } binding;
    HotkeyCommands.Add_Index(KN_X, &binding);
    KeyNumType press = KN_X;
    Keyboard_Process(press);
    Require(IsTypeSelecting(), "custom binding starts type selection");
    KeyNumType otherRelease = KeyNumType(KN_T | KN_RLSE_BIT);
    Keyboard_Process(otherRelease);
    Require(IsTypeSelecting(), "unrelated release leaves custom binding held");
    KeyNumType modified = KeyNumType(KN_X | KN_CTRL_BIT | KN_RLSE_BIT);
    Keyboard_Process(modified);
    Require(!IsTypeSelecting() && !offscreen.IsSelected, "unmatched Ctrl release cancels without a tap");
    ProcessTypeSelect(KN_X);
    modified = KeyNumType(KN_X | KN_ALT_BIT | KN_RLSE_BIT);
    Keyboard_Process(modified);
    Require(!IsTypeSelecting() && !offscreen.IsSelected, "unmatched Alt release cancels without a tap");
    ProcessTypeSelect(KN_X);
    const bool savedLock = UserInputLocked;
    UserInputLocked = true;
    KeyNumType lockedRelease = KeyNumType(KN_X | KN_RLSE_BIT);
    Keyboard_Process(lockedRelease);
    UserInputLocked = savedLock;
    Require(!IsTypeSelecting() && !offscreen.IsSelected, "locked release cancels without a tap");
    ProcessTypeSelect(KN_T);
    hold.Sample(false, false);
    hold.Sample(false, false);
    Require(IsTypeSelecting(), "allow two idle samples for a delayed release");
    hold.Sample(false, true);
    hold.Sample(false, false);
    hold.Sample(false, false);
    Require(IsTypeSelecting(), "held key restarts the recovery interval");
    hold.Sample(false, false);
    ProcessTypeSelect(KN_T | KN_RLSE_BIT);
    Require(!IsTypeSelecting() && !offscreen.IsSelected, "late release after recovery cannot trigger a selection");
    hold.Press(KN_T, 100);
    hold.Press(KN_T, 599);
    Require(!hold.Release(KN_T, 601) && !IsTypeSelecting(), "key repeat cannot turn a hold into a tap");
    hold.Press(KN_X, UINT32_MAX - 249);
    Require(hold.Release(KN_X, 250), "inclusive 500 ms tap survives timer rollover");
    ProcessTypeSelect(KN_X);
    keyboard.Clear();
    Require(!IsTypeSelecting(), "clearing the active keyboard disarms type selection");
    press = KN_X;
    Keyboard_Process(press);
    Require(keyboard.Put(KN_X | KN_RLSE_BIT), "queue normal release");
    for (int i = 0; i < 5; ++i) hold.Sample(keyboard.Has_Queued_Input(), false);
    Require(IsTypeSelecting() && keyboard.Has_Queued_Input(), "queued release stays available for the tap");
    auto normalRelease = keyboard.Get();
    struct RedrawProbe : MapClass {
        static unsigned char Count() { return Map.*(&RedrawProbe::Redraws); }
    };
    const auto redraws = RedrawProbe::Count();
    Keyboard_Process(normalRelease);
    Require(RedrawProbe::Count() == redraws, "type selection does not request full tactical redraws");
    HotkeyCommands.Remove_Index(KN_X);
    Keyboard = savedKeyboard;
    Require(!IsTypeSelecting(), "normal release exits type selection");
    std::puts("PASS: type-select tap, repeat, remapping, modifiers, queue and lost key-up recovery");
    Require(offscreen.IsSelected && DAT_00B0FE64 && CurrentObject.Count() == 3,
            "the same-type hotkey expands to the map after exhausting visible matches");
    Require(!other.IsSelected && !hostile.IsSelected && !disabled.IsSelected, "map expansion still filters candidates");
    if (!Select_Type()) return EXIT_FAILURE;
    Require(DAT_00B0FE64 && CurrentObject.Count() == 3, "another press keeps the same expanded selection");

    while (CurrentObject.Count()) CurrentObject[0]->Unselect();
    Require(seed.Select(), "reset to the seed");
    FUN_00732280(false);
    Require(seed.IsSelected && visible.IsSelected && other.IsSelected && !offscreen.IsSelected
              && !DAT_00B0FE64, "combatant selection still accepts its scalar predicate context");
    while (CurrentObject.Count()) CurrentObject[0]->Unselect();
    Require(seed.Select() && visible.Select(), "select the visible matches");
    DAT_00B0FE64 = false;
    Modern_Type_Select_Visible("TYPE_TEST_A", nullptr, nullptr);
    Require(seed.IsSelected && visible.IsSelected && !offscreen.IsSelected
              && !other.IsSelected && !hostile.IsSelected && !disabled.IsSelected
              && !DAT_00B0FE64 && CurrentObject.Count() == 2,
            "visible-only type selection keeps the same-screen scope after every visible match is selected");
    while (CurrentObject.Count()) CurrentObject[0]->Unselect();
    Require(other.Select(), "select a different type");
    Modern_Type_Select_Visible("TYPE_TEST_A", nullptr, nullptr);
    Require(other.IsSelected && seed.IsSelected && visible.IsSelected && !offscreen.IsSelected
              && CurrentObject.Count() == 3,
            "the double-click type selection adds without clearing the current selection");
    while (CurrentObject.Count()) CurrentObject[0]->Unselect();
    {
        std::vector<std::unique_ptr<SelectionUnit>> group;
        for (int i = 0; i < 1100; ++i) {
            group.push_back(std::make_unique<SelectionUnit>(same, player));
            Require(tactical.Add_To_Selectables(group.back().get(), {10, 21}), "register dense unit group");
        }
        tactical.Select_These(Rect(8, 20, 6, 4), nullptr);
        Require(CurrentObject.Count() == 1100, "rubber band selects the entire group beyond 500 and 1024");
        PlanningNodeClass::PlanningModeActive = true;
        Require(Planning_Can_Add(), "more than 128 planners");
        PlanningNodeClass::PlanningModeActive = false;
        while (CurrentObject.Count()) CurrentObject[CurrentObject.Count() - 1]->Unselect();
    }

    // Exercise both event rings across wrap, growth and reset.
    auto burst = [](auto& queue) {
        queue.Init();
        EventClass e;
        for (unsigned i = 0; i < 1200; ++i) {
            e.Frame = i;
            Require(queue.Add(e, i + 100), "enqueue entire group");
            if (i < 37) queue.Next();
        }
        e.Frame = 36;
        Require(queue.Add_Head(e) && queue.First().Frame == 36, "insert before wrapped batch");
        queue.Next();
        for (unsigned i = 37; i < 1200; ++i) {
            Require(queue.Count && queue.First().Frame == i && queue.Timing(0) == i + 100, "preserve order and timing");
            queue.Next();
        }
        queue.Init();
        Require(!queue.Count && queue.Add(e) && queue.Next() == 0, "queue reset");
    };
    burst(OutList);
    burst(MirrorList);

    // A compressed run only sends Whom for subsequent orders. Check both ends.
    Session.FrameSendRate = 1;
    auto roundTrip = [](char planning, bool follow, bool same, bool differentLeader = false, bool cached = false) {
        OutList.Init();
        DoList.Init();
        EventClass first;
        first.Type = EventClass::MEGAMISSION;
        first.Data.MegaMission = {};
        first.Data.MegaMission.Whom = {101, RTTI_UNIT};
        first.Data.MegaMission.Mission = MISSION_MOVE;
        first.Data.MegaMission.Slot = -1; // sender owns this byte
        EventClass second = first;
        second.Data.MegaMission.Whom = {102, RTTI_UNIT};
        second.Data.MegaMission.IsPlanningEvent = planning;
        if (follow) second.Data.MegaMission.Follow = {103, RTTI_UNIT};
        if (differentLeader) first.Data.MegaMission.Follow = {104, RTTI_UNIT};
        if (planning == 6) {
            // The list cache keys on Whom alone, independently of planning and ownership.
            first.Data.MegaMission.Whom = {201, RTTI_UNIT};
            second.Data.MegaMission.Whom = {202, RTTI_UNIT};
            first.Data.MegaMission.IsPlanningEvent = 6;
            first.Data.MegaMission.Mission = second.Data.MegaMission.Mission = MISSION_GUARD;
            first.Data.MegaMission.Follow = {104, RTTI_NONE};
            second.Data.MegaMission.Follow = {103, RTTI_NONE};
        }
        if (same) {
            first.Data.MegaMission.IsPlanningEvent = planning;
            first.Data.MegaMission.Follow = second.Data.MegaMission.Follow;
        }
        Require(OutList.Add(first) && OutList.Add(second), "enqueue pair of orders");
        unsigned char packet[256] = {};
        EventClass header;
        header.Type = EventClass::FRAMESYNC;
        header.ID = 0;
        header.Frame = 1;
        header.Data.FrameInfo = {};
        constexpr int prefix = offsetof(EventClass, Data) + sizeof(header.Data.FrameInfo);
        std::memcpy(packet, &header, prefix);
        int added = 0;
        int size = Add_Compressed_Events(packet, sizeof(packet), 1, prefix, 2, &added);
        Require(added == 2 && DoList.Count == 2 && packet[prefix + 1] == (cached ? 0 : same ? 2 : 1),
                "only merge orders with matching planning and follow state");
        DoList.Init();
        Require(Extract_Compressed_Events(packet, size) == 2, "decode both orders with valid cache slots");
        Require(DoList[0].Data.MegaMission.IsPlanningEvent == first.Data.MegaMission.IsPlanningEvent &&
                DoList[1].Data.MegaMission.IsPlanningEvent == planning &&
                DoList[0].Data.MegaMission.Follow == first.Data.MegaMission.Follow &&
                DoList[1].Data.MegaMission.Follow == second.Data.MegaMission.Follow &&
                DoList[0].Data.MegaMission.Whom == first.Data.MegaMission.Whom &&
                DoList[1].Data.MegaMission.Whom == second.Data.MegaMission.Whom, "preserve order state on peer");
        if (planning == 6)
            Require(DoList[0].Data.MegaMission.Follow.ID == (same ? 103 : 104) &&
                    DoList[1].Data.MegaMission.Follow.ID == 103, "preserve original owners of shared orders");
        DoList.Init();
    };
    roundTrip(1, false, false);
    roundTrip(2, false, false);
    roundTrip(0, true, false);
    roundTrip(0, true, false, true);
    roundTrip(1, true, true);
    roundTrip(6, false, false);
    roundTrip(6, false, true);
    roundTrip(6, false, true, false, true);

    EventClass move;
    move.Type = EventClass::MEGAMISSION;
    move.ID = enemy.HeapID;
    move.Data.MegaMission.Mission = MISSION_MOVE;
    TargetTracker.Add_Index(visible.Fetch_ID(), &visible);
    move.Data.MegaMission.Target = TargetClass(&visible);
    auto& active = PlanningTokenClass::Technos;
    auto checkRoutes = [&](int count) {
        Require(active.Count() == count && Planning_Count(enemy.HeapID) == count,
            "active route owners and house count agree after editing");
    };
    checkRoutes(0);
    move.Frame = 80;
    Require(Planning_Add_Order(&hostile, &move), "start a one-waypoint route");
    checkRoutes(1);
    hostile.PlanningToken->Remove_Node_At(-1);
    hostile.PlanningToken->Remove_Node_At(1);
    Require(hostile.PlanningToken->Node_Count() == 1, "ignore stale waypoint indices");
    Planning_Remove_Node(hostile.PlanningToken->Node_At(0));
    checkRoutes(0);
    Require(Planning_Add_Order(&hostile, &move), "reuse emptied route");
    move.Frame++;
    Require(Planning_Add_Order(&hostile, &move), "append waypoint");
    hostile.PlanningToken->Remove_Node_At(1);
    checkRoutes(1);
    TargetTracker.Remove_Index(visible.Fetch_ID());
    DAT_00AC4CB0 = true; // Suppress cursor hover in this headless run.
    DAT_00AC4C90 = -1;
    Planning_Update();
    DAT_00AC4CB0 = false;
    Require(!hostile.PlanningToken->Node_Count(), "remove order for vanished target");
    checkRoutes(0);
    delete hostile.PlanningToken;
    checkRoutes(0);
    TargetTracker.Add_Index(visible.Fetch_ID(), &visible);
    SelectionUnit partner(same, enemy);
    move.Frame++;
    Require(Planning_Add_Order(&hostile, &move) && Planning_Add_Order(&partner, &move),
        "share a waypoint across two routes");
    auto* shared = hostile.PlanningToken->Node_At(0);
    Require(shared == partner.PlanningToken->Node_At(0), "waypoint is shared");
    checkRoutes(2);
    Planning_Remove_Node(shared);
    checkRoutes(0);
    delete hostile.PlanningToken;
    delete partner.PlanningToken;
    std::puts("PASS: manual, shared and invalidated final waypoints retire route owners");

    for (unsigned i = 0; i < 64; ++i) {
        move.Frame = 100 + i;
        if (i == 15) Require(Planning_Event_Result(seed.PlanningToken, move) == -1, "no early node warning");
        Require(Planning_Add_Order(&seed, &move), "record order after sixteenth waypoint");
    }
    Require(seed.PlanningToken && seed.PlanningToken->Node_Count() == 64 &&
        seed.PlanningToken->Event_At(63).Frame == 163, "retain the tail of a long plan");
    delete seed.PlanningToken;
    TargetTracker.Remove_Index(visible.Fetch_ID());
    Require(!seed.PlanningToken, "release long plan");
    PlayerPtr = nullptr;
    std::puts("PASS: production type selection stays local, expands on repeat, adds without clearing, and leaves combatant selection working");
}
