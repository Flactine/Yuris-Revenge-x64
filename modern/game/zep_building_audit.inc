// SPDX-License-Identifier: GPL-3.0-or-later
// Opt-in offline skirmish warmup only. Never touch the simulation or force
// visibility. Watch actual placement and draw events without an object scan.
struct BuildingAudit {
    bool active{};
    int start{}, focus{-1}, since{}, previousDraw{-1}, phase{}, nextShot{}, drawKind{-1};
    Point2D home{};
    Coord target{};
    void Begin() {
        char mode[2]{};
        active = GetEnvironmentVariableA("YR_ZEP_BENCH_BUILDINGS", mode, sizeof mode) == 1 && mode[0] == '1';
        if (!active) return;
        start = Frame;
        home = TacticalMap->Get_Tactical_Position();
        YR::DebugLog::Write("bench-buildings: local=%d fog=%d visionary=%d", int(PlayerPtr->HeapID),
            int(Scen->Special.IsFogOfWar), int(PlayerPtr->IsVisionary));
    }
    void Tick() {
        if (Frame-start >= 2400) {
            TacticalMap->Set_Tactical_Position(home);
            active = false;
            return;
        }
        if (focus < 0) return;
        const int age = Frame-since;
        if (age == 1) {
            TacticalMap->Set_Tactical_Position(target);
        }
        // Tick runs before rendering. An unfocused window may skip several
        // draws, so a fixed tick alone could still capture the previous base.
        constexpr int due[] = {4, 24, 54};
        if (nextShot < 3 && age >= due[nextShot] && previousDraw > since && previousDraw < Frame &&
            drawKind == (nextShot == 2 ? 0 : 1)) {
            const int slot = due[nextShot++];
            wchar_t path[64]{};
            swprintf_s(path, L"building-%d-%03d.bmp", phase, slot);
            auto* surface = dynamic_cast<DSurface*>(VisibleSurface);
            AresScreenshot::Image image;
            const auto preferred = +[](HWND window, AresScreenshot::Image& out) {
                return YR::Display::Capture_Game_Screenshot(window, [&](const YR::Display::ScreenshotFrame& f) {
                    return AresScreenshot::CopyBGRA(out, f.pixels, f.width, f.height, f.pitch);
                });
            };
            const bool ok = surface && AresScreenshot::Capture(MainWindow, *surface, image, preferred) && image.Write(path);
            Point2D p;
            TacticalMap->Coord_To_Pixel(target, p);
            YR::DebugLog::Write("bench-building-shot: id=%d phase=%d due=%d age=%d draw=%d center=%d,%d ok=%d",
                focus, phase, slot, age, previousDraw, p.X, p.Y, int(ok));
            drawKind = -1;
        }
        if (age >= 112) focus = -1;
    }
};
static BuildingAudit buildingAudit;

void BuildingEvent(const BuildingClass& b, bool entered) {
    auto& audit = buildingAudit;
    if (!audit.active || !b.House || !b.Class || b.House->Class->IsMultiplayPassive) return;
    const auto& anim = b.Class->Anims[BSTATE_CONSTRUCTION];
    const auto& tile = Map[b.Center_Coord().As_Cell()];
    YR::DebugLog::Write("bench-building-%s: frame=%d id=%d type=%s owner=%d where=%d,%d init=%d mission=%d queued=%d state=%d ready=%d placed=%d count=%d rate=%d stage=%d art=%d mapped=%d visible=%d shroud=%d fogged=%d discovered=%d",
        entered ? "in" : "open", Frame, b.Fetch_ID(), b.Class->Name(), int(b.House->HeapID), int(tile.CellID.X), int(tile.CellID.Y),
        int(ScenarioInit), int(b.CurrentMission), int(b.MissionQueue), int(b.BState), int(b.IsReadyToCommence),
        int(b.ActuallyPlacedOnMap), int(anim.Count), b.Animation.Fetch_Rate(), b.Animation.Fetch_Stage(), int(b.Class->BuildupData!=nullptr),
        int(tile.IsMapped), int(tile.IsVisible), int(tile.Is_Shrouded()), int(b.IsFogged), int(b.IsDiscoveredByPlayer));
    if (!entered || audit.focus >= 0 || audit.phase >= 4) return;
    const bool local = b.House == PlayerPtr;
    if (local != (audit.phase % 2 == 0)) return;
    audit.focus = b.Fetch_ID();
    audit.target = b.Center_Coord();
    audit.since = Frame;
    audit.previousDraw = audit.drawKind = -1;
    audit.nextShot = 0;
    ++audit.phase;
}

void BuildingImage(const BuildingClass& b, const void* image) {
    auto& audit = buildingAudit;
    if (!audit.active || audit.focus < 0 || audit.previousDraw == Frame || audit.focus != b.Fetch_ID()) return;
    audit.previousDraw = Frame;
    const int kind = !image ? -1 : int(image == b.Class->BuildupData);
    const int visual = int(b.Visual_Character());
    audit.drawKind = !visual && kind == int(!b.ActuallyPlacedOnMap) ? kind : -1;
    YR::DebugLog::Write("bench-building-draw: frame=%d id=%d type=%s state=%d placed=%d stage=%d image=%d visual=%d",
        Frame, b.Fetch_ID(), b.Class->Name(), int(b.BState), int(b.ActuallyPlacedOnMap), b.Animation.Fetch_Stage(), kind, visual);
}
