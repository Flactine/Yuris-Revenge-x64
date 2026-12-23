// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "game/ares_ore.h"
#include "_map.h"
#include "map.h"
#include "cell.h"
#include "overtype.h"
#include "warhead.h"
#include "tiberium.h"

class OreProbe final : public FootClass {
public:
    OreProbe(TechnoTypeClass &type, HouseClass &house) : FootClass(&house), Type(type) {}
    HRESULT STDMETHODCALLTYPE GetClassID(CLSID*) override { return E_NOTIMPL; }
    RTTIType Fetch_RTTI() const override { return RTTI_INFANTRY; }
    int Fetch_Object_Size() const override { return sizeof(*this); }
    ObjectTypeClass const *Class_Of() const override { return &Type; }
    void Death_Announcement(TechnoClass const *) const override {}
    bool ForceCreate(Coord &, unsigned) override { return false; }
    int Get_Height_AGL() const override { return Elevation; }
    ResultType Take_Damage(int &n, int, WarheadTypeClass const *wh, TechnoClass *, bool, bool, HouseClass *) override
    {
        HitBy = wh;
        Strength -= n;
        return Strength <= 0 ? RESULT_DESTROYED : RESULT_NONE;
    }
    TechnoTypeClass &Type;
    int Elevation = 0;
    WarheadTypeClass const *HitBy = nullptr;
};

static void OreChecks(RulesClass &rules)
{
    using namespace AresOre;
    const int savedFrame = Frame;
    const auto *savedWH = rules.C4Warhead;
    const auto savedU = rules.URepairStep;
    const auto savedHeal = rules.TiberiumHeal;
    Check(Frames(1.13333) == 1020 && Frames(0) == 1 && Frames(1e20) == INT_MAX,
        "ore heal converts minutes to positive, bounded frame periods");
    TiberiumClass ore("TST_ORE");
    InfantryTypeClass inf("TST_OI");
    UnitTypeClass veh("TST_OV");
    AircraftTypeClass air("TST_OA");
    Check(!inf.IsTiberiumProof && veh.IsTiberiumProof && air.IsTiberiumProof &&
        !rules.TiberiumDamageEnabled && !rules.TiberiumHealEnabled, "ore contact is opt-in and only infantry are vulnerable by default");
    Check(Damage(ore) == 1, "zero resource power still defaults to one damage");
    CCINIClass ini;
    ini.Put_Int(ore.Name(), "Power", 87);
    ini.Put_Int(ore.Name(), "Heal.IStep", 6);
    ini.Put_Int(ore.Name(), "Heal.Step", 4);
    ini.Put_String(ore.Name(), "Heal.Delay", "0.05");
    ini.Put_String("General", "TiberiumDamageEnabled", "yes");
    ini.Put_String("General", "TiberiumHealEnabled", "yes");
    ini.Put_String("General", "TiberiumHeal", "0.5");
    ini.Put_Int("General", "URepairStep", 3);
    rules.General(ini);
    Check(rules.TiberiumDamageEnabled && rules.TiberiumHealEnabled && rules.OreHealFrames == 450,
        "ore contact flags and global delay load through General");
    Check(TiberiumClass::Process(ini) && Damage(ore) == 8 && ore.HealFrames == 45,
        "map-level contact settings load without repeating the resource registry");
    WarheadTypeClass primary("TST_OW"), alternate("TST_OX");
    rules.C4Warhead = &primary;
    HouseTypeClass side("TST_OC");
    HouseClass owner(&side);
    Product tank(veh, owner, RTTI_UNIT), plane(air, owner, RTTI_AIRCRAFT);
    OreProbe foot(inf, owner);
    inf.MaxStrength = veh.MaxStrength = air.MaxStrength = 100;
    tank.Strength = plane.Strength = foot.Strength = 50;
    Check(HealAmount(tank, ore, 45) == 3 && HealAmount(plane, ore, 45) == 4 &&
        HealAmount(foot, ore, 45) == 6 && !HealAmount(foot, ore, 46), "resource heal selects class steps and respects the frame interval");
    OverlayTypeClass overlay("TST_OT");
    overlay.IsTiberium = true;
    ore.Overlay = &overlay;
    ore.Variety = 1;
    CellClass tile;
    tile.CellID = Cell(10, 10);
    tile.Overlay = overlay.HeapID;
    constexpr int index = 10 + MAP_CELL_W * 10;
    const int length = Map.Array.Length();
    if (length <= index) Map.Array.Resize(index + 1);
    auto *saved = length > index ? Map.Array[index] : nullptr;
    Map.Array[index] = &tile;
    foot.IsInLimbo = false;
    foot.IsActive = true;
    foot.Position = Coord(tile.CellID);
    Frame = 44;
    Tick(foot);
    Tick(foot);
    Check(foot.Strength == 42 && foot.HitBy == &primary, "entry damage uses C4 once and does not repeat while stationary");
    CCINIClass custom;
    custom.Put_String(ore.Name(), "Warhead", alternate.Name());
    custom.Put_Int(ore.Name(), "Damage", 13);
    custom.Put_String(veh.Name(), "TiberiumProof", "no");
    custom.Put_String(veh.Name(), "TiberiumHeal", "yes");
    custom.Put_Int(veh.Name(), "TiberiumTransmogrify", 75);
    veh.TechnoTypeClass::Read_INI(custom);
    ore.Read_INI(custom);
    Check(!veh.IsTiberiumProof && LeavesRemains(veh) && veh.TiberiumTransmogrify == 75,
        "vehicle contact, remains and transformation overrides load from rules");
    foot.LastOreX = 9;
    foot.Elevation = rules.HoverHeight + 1;
    Tick(foot);
    foot.Elevation = rules.HoverHeight;
    Tick(foot);
    Check(foot.Strength == 42, "descending in the same cell does not trigger an extra entry");
    foot.LastOreX = 9;
    Tick(foot);
    Check(foot.Strength == 29 && foot.HitBy == &alternate, "custom resource damage applies exactly at hover height");
    foot.LastOreX = 9;
    foot.Veterancy.Experience = 1;
    inf.VeteranAbilities[ABILITY_TIBERIUM_PROOF] = true;
    inf.VeteranAbilities[ABILITY_TIBERIUM_HEAL] = true;
    Frame = 45;
    Tick(foot);
    Check(foot.Strength == 35 && !LeavesRemains(inf), "veteran protection and healing work without enabling death remains");
    foot.Strength = 98;
    Frame = 90;
    Tick(foot);
    Check(foot.Strength == 100, "stationary ore healing is capped at maximum health");
    foot.Strength = 50;
    foot.IsOnBridge = true;
    Tick(foot);
    Check(foot.Strength == 50, "ore underneath a bridge cannot heal its occupants");
    IStream *stream = nullptr;
    LARGE_INTEGER zero{};
    bool loaded = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
        SUCCEEDED(ore.Save(stream, FALSE)) && SUCCEEDED(stream->Seek(zero, STREAM_SEEK_SET, nullptr));
    ore.ContactWarhead = nullptr;
    ore.HealFrames = 0;
    loaded = loaded && SUCCEEDED(ore.Load(stream)) &&
        SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&alternate), &alternate)) &&
        SUCCEEDED(Swizzler.Here_I_Am(reinterpret_cast<SwizzleID>(&overlay), &overlay)) &&
        SUCCEEDED(Swizzler.Reset());
    if (stream) stream->Release();
    Swizzler.Discard();
    Check(loaded && ore.ContactWarhead == &alternate && ore.Overlay == &overlay && ore.HealFrames == 45,
        "resource save round trip restores contact references and heal interval");
    ore.Detach(&alternate);
    ore.ContactDamage = 0;
    Check(!ore.ContactWarhead && !Damage(ore), "removed contact warheads and explicit zero damage are safe");
    foot.IsInLimbo = true;
    Map.Array[index] = saved;
    if (length <= index) Map.Array.Resize(length);
    rules.C4Warhead = savedWH;
    rules.URepairStep = savedU;
    rules.TiberiumDamageEnabled = rules.TiberiumHealEnabled = false;
    rules.TiberiumHeal = savedHeal;
    rules.OreHealFrames = Frames(savedHeal);
    Frame = savedFrame;
}
