// SPDX-License-Identifier: GPL-3.0-or-later
// Compiled separately from present_queue_check.cpp so that only this test
// can prepare the spectator panel without loading a mod or opening a match.
#define INCLUDE_COM
#include "game/extensions/extension_ui.cpp"
#include "_rules.h"
#include "rules.h"
#include "scenario.h"
#include "unit.h"
#include "game/battle_view.h"
#include "game/battlefield_camera.h"
#include "game/gpu_radar.h"
#include "game/sidebar_scale.h"
#include "game/battle_capture.h"
#include "game/engine_scenario.h"
#include "overlay_font.h"
#include <cstdio>

#define VIEW_CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "observer line %d: %s\n", __LINE__, #expr); return false; } } while (false)

namespace {
namespace B = GameExtensions::Battle;
namespace Observer = GameExtensions::ObserverCards;
using YR::ECS::WorldLifetime;

struct Input {
    YR_BHouseV1 owner{};
    unsigned mode{};
    int result{};
    static int32_t __cdecl Edit(void* context, const YR_BEventV1*, YR_BReplyV1*) {
        auto& self = *static_cast<Input*>(context);
        self.result = B::View(self.mode, &self.owner, 0, 0, 0);
        return YR_B_PASS;
    }
    bool Send(unsigned operation, HouseClass* house) {
        mode = operation;
        owner = B::HouseKey(house);
        result = 0;
        B::Reduce(B::Event(YR_B_VIEW), 0, 1);
        return result == 1;
    }
};

// Reuse the real offscreen-raster/WM_PAINT fixture for changes which keep
// PlayerPtr, the observer flags and the selected sight slot unchanged.
Input* inFlightEdit{};
HouseClass* inFlightOwner{};
uint32_t inFlightAlly{};
unsigned inFlightMode{};
bool ApplySameOwnerChange()
{
    if (inFlightAlly) {
        inFlightOwner->Add_Starting_Allies(inFlightAlly);
        Observer::Draw();
        return true;
    }
    return inFlightEdit->Send(inFlightMode, inFlightOwner);
}

struct BandProbe {
    ObjectClass* first{};
    ObjectClass* second{};
    int visits{};
    bool change{}, rebuild{}, good{true};
    static inline BandProbe* active{};
    static void Visit(ObjectClass* object) {
        auto& self = *active;
        ++self.visits;
        self.good &= object == (self.visits == 1 ? self.first : self.second);
        if (!self.change || self.visits != 1) return;
        self.good &= ApplySameOwnerChange();
        // A completed replacement list must not let the interrupted box
        // gesture resume in the new world, even with identical entries.
        if (self.rebuild) {
            TacticalMap->SelectableCount = 0;
            self.good &= TacticalMap->Add_To_Selectables(self.first, {1, 1}) &&
                TacticalMap->Add_To_Selectables(self.second, {2, 2});
        }
    }
    void Run() {
        active = this;
        TacticalMap->Select_These(Rect(0, 0, 4, 4), Visit);
        active = nullptr;
    }
};
bool ChangeSameOwner()
{
    using namespace YR::Display;
    VIEW_CHECK(battleCapture.InputReady());
    UnitClass oldHit, laterHit;
    oldHit.IsActive = laterHit.IsActive = true;
    TacticalMap->SelectableCount = 0;
    VIEW_CHECK(TacticalMap->Add_To_Selectables(&oldHit, {1, 1}) &&
        TacticalMap->Add_To_Selectables(&laterHit, {2, 2}) &&
        TacticalMap->Selectable_Count() == 2 && TacticalMap->Selectable_Object(0) == &oldHit);
    BandProbe normal{&oldHit, &laterHit};
    normal.Run();
    VIEW_CHECK(normal.good && normal.visits == 2);
    const auto before = CurrentBattleView();
    const int slot = Observer::viewed;
    const auto* local = PlayerPtr;
    BandProbe interrupted{&oldHit, &laterHit};
    interrupted.change = true;
    interrupted.rebuild = !inFlightAlly && inFlightMode == YR_B_VIEW_RESET;
    interrupted.Run();
    VIEW_CHECK(interrupted.good && interrupted.visits == 1 && AllowVoice);
    const auto after = CurrentBattleView();
    VIEW_CHECK(Observer::viewed == slot && PlayerPtr == local);
    VIEW_CHECK(after.player == before.player && after.observer == before.observer &&
        after.fullMap == before.fullMap && after.debug == before.debug);
    VIEW_CHECK(after.world == before.world + 1 && !battleCapture.InputReady());
    if (interrupted.rebuild) {
        VIEW_CHECK(TacticalMap->Selectable_Count() == 2 && TacticalMap->Selectable_Object(1) == &laterHit);
    } else {
        VIEW_CHECK(!TacticalMap->Selectable_Count() && !TacticalMap->Selectable_Object(0) &&
            !TacticalMap->Rubber_Band_Contains_Selectable() && !TacticalMap->Get_Selectable_Object({1, 1}));
    }
    TacticalMap->Detach(&oldHit, true);
    TacticalMap->Detach(&laterHit, true);
    TacticalMap->SelectableCount = 0;
    return true;
}

// Only the terrain source and a radar image are needed. Use real native
// visibility sampling, including its command-backed and CPU branches.
struct RadarProbe final : RadarClass {
    void Set_Default_Mouse(MouseType, bool) override {}
    bool Override_Mouse_Shape(MouseType, bool) override { return false; }
    void Revert_Mouse_Shape() override {}
    void Mouse_Small(bool) override {}
    MouseType Get_Mouse_Shape() const override { return MouseType{}; }

    bool Open() {
        const Rect cells(0, 0, 140, 108);
        auto area = cells;
        Compute_Background(cells, area, false);
        RadarSurface = DSurface::Create_Memory_Surface(140, 108);
        VIEW_CHECK(RadarSurface && BackgroundSurface && BackgroundColors);
        std::fill_n(BackgroundColors, 140 * 108, RGBClass(0, 255, 0));
        auto& capture = YR::Display::radarCapture;
        VIEW_CHECK(capture.Sample(*BackgroundSurface, BackgroundColors, 140, 108, cells, 1.0f, true));
        capture.Attach(RadarSurface);
        return true;
    }
    YR::Display::RadarMap Sample() {
        Plot_Radar_Pixel({0, 0});
        return YR::Display::radarCapture.Snapshot();
    }
};

bool SwitchByMouse()
{
    using namespace YR::Display;
    VIEW_CHECK(battleCapture.InputReady());
    const auto old = YR::Display::CurrentBattleView();
    const auto generation = YR::Common::Scenario().generation;
    auto* const local = PlayerPtr;
    Observer::state.bounds = Rect(10, 10, 130, 24);
    VIEW_CHECK(Observer::Mouse(12, 12, false));
    VIEW_CHECK(Observer::viewed == int(Map.DiplomacyHouses[0]->HeapID));
    VIEW_CHECK(PlayerPtr == local && YR::Common::Scenario().generation == generation);
    VIEW_CHECK(WorldLifetime() == old.world + 1 && YR::Display::CurrentBattleView() != old);
    VIEW_CHECK(!battleCapture.InputReady() && radarViewDirty);
    quickBar.drag = 0;
    Map.IsToBlitSidebar = Map.IsForceCompleteRedraw = Map.IsToRedrawCredits = false;
    Invalidate_Battlefield_View();
    VIEW_CHECK(quickBar.drag == -1 && !battleHud.mask);
    VIEW_CHECK(Map.IsToBlitSidebar && Map.IsForceCompleteRedraw && Map.IsToRedrawCredits);
    return true;
}
}

bool Check_Observer_View(bool (*exercise)(bool (*)()))
{
    RulesClass rules;
    Rule = &rules;
    static ScenarioClass scenario;
    Scen = &scenario;
    YR::Common::Engine::Transition start(YR::Common::Phase::Loading);
    VIEW_CHECK(start.Begin(0));
    start.Commit();
    Map.MapClass::One_Time();
    Tactical tactical;
    // The observer HUD can now draw without a battlefield surface. Install
    // the same glyphs as the sidebar fixture while exercising the real panel.
    YR::Check::OverlayFont font;
    BitText text;
    struct RestoreText {
        BitFont* font = BitFont::Instance;
        BitText* text = BitText::Instance;
        ~RestoreText() { BitFont::Instance = font; BitText::Instance = text; }
    } restoreText;
    BitFont::Instance = &font;
    BitText::Instance = &text;
    HouseTypeClass nation("VIEWER");
    HouseClass local(&nation), first(&nation), second(&nation);
    PlayerPtr = DAT_00AC1198 = &local;
    Session.MultiplayerObserver = true;
    Map.DiplomacyNumHouses = 2;
    Map.DiplomacyHouses[0] = &first;
    Map.DiplomacyHouses[1] = &second;
    Observer::state.revision = GameExtensions::ServiceRevision();
    Observer::state.enabled = Observer::state.allies = Observer::trackSight = true;
    struct Reset {
        ~Reset() {
            Observer::Configure(nullptr);
            Map.DiplomacyNumHouses = 0;
            Map.DiplomacyHouses[0] = Map.DiplomacyHouses[1] = nullptr;
            Session.MultiplayerObserver = false;
            PlayerPtr = DAT_00AC1198 = nullptr;
        }
    } reset;
    VIEW_CHECK(Observer::Watching() && exercise(SwitchByMouse));
    using namespace YR::Display;
    VIEW_CHECK(battleCapture.InputReady());
    VIEW_CHECK(Pick_Grid_Control(-1, -1, false, false, true));
    VIEW_CHECK(!Pick_Grid_Control(-1, -1, false, false, true));
    VIEW_CHECK(Observer::Capture(&first) && Observer::sharedTiles);
    Observer::sharedTiles[0].Change(first.Spy_Mask(), false);
    auto radar = std::make_unique<RadarProbe>();
    VIEW_CHECK(radar->Open());
    const auto previous = radar->Sample();
    VIEW_CHECK(previous.Valid(140, 108) && previous.Resolve(0) == 0x07e0);
    const auto firstWorld = WorldLifetime();
    Input edit;
    B::Connecting(true);
    const auto ticket = B::Service()->subscribe(YR_B_VIEW, 0, 93, Input::Edit, &edit);
    B::Connecting(false);
    VIEW_CHECK(ticket);
    struct Remove { uint64_t ticket; ~Remove() { B::Service()->unsubscribe(ticket); } } remove{ticket};
    VIEW_CHECK(edit.Send(YR_B_VIEW_OWNER, &second));
    VIEW_CHECK(Observer::viewed == int(second.HeapID) && Observer::participants == second.Allied_House_Mask());
    VIEW_CHECK(WorldLifetime() == firstWorld + 1);
    const auto hidden = radar->Sample();
    VIEW_CHECK(hidden.dots != previous.dots && hidden.Resolve(0) == 0 && previous.Resolve(0) == 0x07e0);
    inFlightEdit = &edit;
    inFlightOwner = &second;
    inFlightMode = YR_B_VIEW_COVER;
    VIEW_CHECK(exercise(ChangeSameOwner));
    VIEW_CHECK(Observer::Shade(0, 0) == 2 && battleCapture.InputReady());
    inFlightMode = YR_B_VIEW_RESET;
    VIEW_CHECK(exercise(ChangeSameOwner));
    VIEW_CHECK(Observer::localOwner == -1 && battleCapture.InputReady());
    const auto current = WorldLifetime();
    VIEW_CHECK(edit.Send(YR_B_VIEW_OWNER, &second) && edit.Send(YR_B_VIEW_REFRESH, &second));
    // The UI still shows the first player's card. The extension deliberately
    // chose a different sight owner. No HUD surface is needed for this check.
    Observer::Draw();
    VIEW_CHECK(Observer::participants == second.Allied_House_Mask() && WorldLifetime() == current);
    inFlightAlly = first.Spy_Mask();
    VIEW_CHECK(exercise(ChangeSameOwner));
    inFlightAlly = 0;
    inFlightEdit = nullptr;
    inFlightOwner = nullptr;
    VIEW_CHECK(Observer::participants == second.Allied_House_Mask() && WorldLifetime() == current + 1);
    VIEW_CHECK(radar->Sample().Resolve(0) == 0x07e0 && hidden.Resolve(0) == 0);
    VIEW_CHECK(radarCapture.Restore(true) && radar->RadarSurface->Get_Pixel({0, 0}) == 0x07e0);
    Observer::Draw();
    VIEW_CHECK(WorldLifetime() == current + 1);
    const auto shared = WorldLifetime();
    VIEW_CHECK(edit.Send(YR_B_VIEW_COVER, &second) && WorldLifetime() == shared + 1);
    VIEW_CHECK(edit.Send(YR_B_VIEW_COVER, &second) && WorldLifetime() == shared + 1);
    radar->Plot_Radar_Pixel({0, 0});
    VIEW_CHECK(radar->RadarSurface->Get_Pixel({0, 0}) == 0);
    VIEW_CHECK(!edit.Send(YR_B_VIEW_REVEAL, &first) && WorldLifetime() == shared + 1);
    VIEW_CHECK(edit.Send(YR_B_VIEW_ADD, &second) && WorldLifetime() == shared + 2);
    VIEW_CHECK(edit.Send(YR_B_VIEW_ADD, &second) && WorldLifetime() == shared + 2);
    VIEW_CHECK(edit.Send(YR_B_VIEW_REMOVE, &second) && WorldLifetime() == shared + 2);
    VIEW_CHECK(Observer::Shade(0, 0) == 0 && Observer::Shade(1, 1) == 2);
    VIEW_CHECK(edit.Send(YR_B_VIEW_REMOVE, &second) && WorldLifetime() == shared + 3);
    VIEW_CHECK(edit.Send(YR_B_VIEW_REVEAL, &second) && WorldLifetime() == shared + 4);
    VIEW_CHECK(Observer::Shade(1, 1) == 0);
    VIEW_CHECK(edit.Send(YR_B_VIEW_RESET, &second) && WorldLifetime() == shared + 5);
    VIEW_CHECK(edit.Send(YR_B_VIEW_RESET, &second) && WorldLifetime() == shared + 5);
    VIEW_CHECK(Observer::Shade(1, 1) == 2 && Observer::Shade(0, 0) == 0);
    std::puts("PASS local cover, reveal, wrong owner, overlapping sight and reset.");
    VIEW_CHECK(edit.Send(YR_B_VIEW_OWNER, nullptr));
    VIEW_CHECK(Observer::viewed == -1 && !Observer::participants && WorldLifetime() == shared + 6);
    radar->Plot_Radar_Pixel({0, 0});
    VIEW_CHECK(radar->RadarSurface->Get_Pixel({0, 0}) == 0x07e0);
    std::puts("PASS observer radar pixel, retained snapshots, CPU replay, grid release and sidebar refresh.");
    std::puts("PASS observer click, extension-selected owner, stable refresh, alliance change and full view.");
    std::puts("PASS same-owner cover, reset and alliance changes retire the in-flight raster, paint and old tactical hits.");
    std::puts("PASS box selection visits both normal hits and stops after observer retirement, including an immediate rebuilt list.");
    return true;
}
