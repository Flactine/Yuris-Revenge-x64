// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/ai_conditions.h"
#include "game/extensions/team_raid.h"
#include "aitrig.h"
#include "infatype.h"
#include "airctype.h"
#include "side.h"
#include "unittype.h"

// Optional data check: read the actual WoD registries and raw AITriggerTypes
// columns with native parsers. The fixture supplies only the referenced types.
static void CheckWoDRaids(const std::filesystem::path& directory) {
    using namespace GameExtensions;
    auto read = [&](CCINIClass& ini, const char* name) {
        std::ifstream source(directory / name, std::ios::binary);
        if (!source) return false;
        std::string text{std::istreambuf_iterator<char>(source), std::istreambuf_iterator<char>()};
        BufferStraw stream(text.data(), int(text.size()));
        return ini.Load(stream, false) != 0;
    };
    CCINIClass rules, ai, options;
    if (!read(ai, "aimd.ini") || !ai.Is_Present("AITriggerTypes", "WODRAIDGAM")) return;
    Verify(read(rules, "rulesmd.ini") && read(rules, "ruleslist.ini") && read(rules, "rulesmod.ini") &&
               read(options, "INI/Game Options/SmartAI.ini"),
           "WoD raid rules and SmartAI map overlay");
    auto* original = RuleINI;
    RuleINI = &rules;
    Verify(TeamRaid::Configure(&options, false, 0) == 3, "WoD enables assisted capture raids");
    ScriptTypeClass script("WODRAIDSC");
    Verify(script.Read_INI(ai) && script.MissionCount == 5, "WoD transport script parses");
    // Use native category registration, without loading graphics, weapons
    // or creating the actual task forces in this optional data check.
    auto registry = [&]<class T>(const char* section) {
        std::vector<std::unique_ptr<T>> types;
        if (auto* s = rules.Find_Section(section))
            for (auto* e = s->EntryList.First(); e && e->Is_Valid(); e = e->Next())
                if (e->Value && *e->Value) types.push_back(std::make_unique<T>(e->Value));
        return types;
    };
    auto infantry = registry.operator()<InfantryTypeClass>("InfantryTypes");
    auto vehicles = registry.operator()<UnitTypeClass>("VehicleTypes");
    auto aircraft = registry.operator()<AircraftTypeClass>("AircraftTypes");
    auto buildings = registry.operator()<BuildingTypeClass>("BuildingTypes");
    auto supers = registry.operator()<SuperWeaponTypeClass>("SuperWeaponTypes");
    HouseTypeClass country("Russians");
    auto soviet = std::make_unique<HouseClass>(&country);
    soviet->IsHuman = soviet->IsPlayerControl = false;
    std::vector<std::unique_ptr<AITriggerTypeClass>> triggers;
    auto* rows = ai.Find_Section("AITriggerTypes");
    bool parsed = rows != nullptr;
    if (rows)
        for (auto* e = rows->EntryList.First(); e && e->Is_Valid(); e = e->Next()) {
            auto& t = triggers.emplace_back(std::make_unique<AITriggerTypeClass>(e->Entry));
            parsed &= t->Read_INI(ai);
        }
    Verify(parsed && !triggers.empty(), "WoD AITriggerTypes native parser");
    AIConditions::Configure(&options, nullptr);
    unsigned named = 0, levels = 0, bad = 0, raids = 0;
    for (const auto& t : triggers) {
        const auto& g = t->Condition_Binding();
        if (g.root > 0) {
            ++named;
            if (!strncmp(t->Name(), "WODRAIDG", 8) && g.minimum == 5) ++raids;
        } else if (g.root == -2)
            ++levels;
        else if (++bad <= 8)
            std::printf("unbound WoD trigger %s root=%d\n", t->Name(), g.root);
    }
    NativeSave::PolicyBlock program;
    AIConditions::Capture(program);
    std::printf("WoD triggers=%zu named=%u levels=%u bad=%u nodes=%zu edges=%zu\n", triggers.size(), named, levels,
                bad, program.nodes.size(), program.edges.size());
    Verify(!bad && named && levels && raids == 7 && AIConditions::Matches(program),
           "WoD named conditions and global technology levels including seven raids");
    Verify(TechRoutes::Matches(*soviet, TechRoutes::Key("Electric")) !=
               TechRoutes::Matches(*soviet, TechRoutes::Key("Industry")),
           "WoD Russian AI selects exactly one valid route");
    AIConditions::Clear();
    TeamRaid::Clear();
    RuleINI = original;
}

static void CheckConditionTree() {
    using namespace GameExtensions;
    namespace Gate = GameExtensions::AIConditions;
    CCINIClass rules, map;
    auto* prior = RuleINI;
    RuleINI = &rules;
    const auto rng = Scen->RandomNumber;
    const auto mode = Session.Type;
    Session.Type = GAME_SKIRMISH;
    BuildingTypeClass primary("P5PRIMARY"), forbidden("P5OTHER"), variant("P5WATER");
    SuperWeaponTypeClass power("P5POWER");
    power.RechargeTime = 100;
    SideClass side("Civilian");
    HouseTypeClass self("P5SELF"), opponent("P5OTHERHOUSE"), civilian("P5CIV");
    self.Side = opponent.Side = SIDE_NONE;
    civilian.Side = SideClass::From_Name("Civilian");
    auto ai = std::make_unique<HouseClass>(&self);
    auto foe = std::make_unique<HouseClass>(&opponent);
    auto neutral = std::make_unique<HouseClass>(&civilian);
    neutral->Power = 200;
    neutral->Drain = 40;
    ai->IsHuman = ai->IsPlayerControl = false;
    ai->Control.TechLevel = 6;
    ai->Power = 10;
    ai->Drain = 15;
    foe->Power = 150;
    foe->Drain = 120;
    auto& sw = *foe->SuperWeapon[power.HeapID];
    sw.IsPresent = true;
    sw.IsReady = false;
    sw.Control = 25;
    AITriggerTypeClass main("P5MAIN"), native("P5LEVEL");
    rules.Put_String("AITriggerTypes", native.Name(),
                     "Native,<none>,<all>,7,-1,<none>,00,30,10,60,1,0,1,0,<none>,1,1,1");
    Verify(native.Read_INI(rules), "native AI trigger raw column parsed");
    rules.Put_String("AI", "AITrigger.RespectTechLevel", "yes");
    rules.Put_String(native.Name(), "RespectTechLevel", "no");
    rules.Put_String("AITechRoutes", "a", "Electric");
    rules.Put_String("AITechRoutes", "b", "Industry");
    rules.Put_String("Electric", "Buildings", primary.Name());
    rules.Put_String("Industry", "Buildings", forbidden.Name());
    rules.Put_String(primary.Name(), "PlaceBuilding.Extra", "yes");
    rules.Put_String(primary.Name(), "PlaceBuilding.OnWater", variant.Name());
    rules.Put_String(variant.Name(), "PlaceBuilding.Extra", "yes");
    rules.Put_String(variant.Name(), "PlaceBuilding.OnLand", primary.Name());
    rules.Put_String(self.Name(), "AI.TechRoutes", "Electric,Industry");
    rules.Put_String(self.Name(), "AI.TechRouteChances", "100.000000%,0%");
    rules.Put_String("Conditions", "1", "MAIN");
    rules.Put_String("P5MAIN", "Conditions", "Main");
    rules.Put_String("mAiN", "Type", "All");
    rules.Put_String("mAiN", "Subtype", "Either,NotRich,Low,Power,Route,NoYard,Percent");
    auto node = [&](const char* id, const char* kind, const char* value = nullptr) {
        rules.Put_String("Subtype", id, id);
        rules.Put_String(id, "Type", kind);
        if (value) rules.Put_String(id, "Value", value);
    };
    node("Either", "Any");
    rules.Put_String("Either", "Subtype", "Rich,Low");
    node("NotRich", "Not");
    rules.Put_String("NotRich", "Subtype", "Rich");
    node("Rich", "Money", "2147483648");
    node("Low", "LowPower", "true");
    node("Power", "PowerSurplus", "30");
    rules.Put_String("Power", "House", "Enemy");
    rules.Put_String("Power", "Operator", "==");
    node("Route", "TechRoute");
    rules.Put_String("Route", "Route", "ELECTRIC");
    node("NoYard", "Count", "0");
    rules.Put_String("NoYard", "Object", primary.Name());
    rules.Put_String("NoYard", "Operator", "==");
    node("Percent", "SuperWeapon", "75");
    rules.Put_String("Percent", "House", "Enemy");
    rules.Put_String("Percent", "Object", power.Name());
    const auto digest = Gate::Configure(&map, nullptr);
    auto evaluate = [&] { return Gate::Evaluate(main.Condition_Binding(), *ai, foe.get()); };
    auto fallback = [&] { return Gate::Evaluate(native.Condition_Binding(), *ai, foe.get()); };
    Verify(fallback() == 0, "global tech floor applies even with local no");
    ai->Control.TechLevel = 7;
    Verify(fallback() == -1, "tech-only success still invokes native condition");
    Verify(TechRoutes::Matches(*ai, TechRoutes::Key("Electric")) && TechRoutes::Allows(*ai, primary) &&
               !TechRoutes::Allows(*ai, forbidden) && !ai->Can_Build(&forbidden, false, false),
           "selected AI route enforces the construction whitelist");
    Verify(TechRoutes::Allows(*ai, variant), "route inherits placement alternatives even with a cycle");
    ai->Base.House = ai.get();
    ai->Base.Nodes.Add(BaseNodeClass(forbidden.HeapID, CELL_NONE));
    Verify(ai->Base.Next_Buildable() == nullptr, "route skips forbidden preexisting construction node");
    ai->Base.Nodes.Clear();
    Verify(evaluate() == 1, "mixed nested AI conditions and enemy charge threshold");
    Verify(Gate::Evaluate(main.Condition_Binding(), *ai, nullptr) == 0, "enemy leaf requires an opponent");
    sw.Control = 26;
    Verify(evaluate() == 0, "recharge changes invalidate result between calls");
    sw.IsReady = true;
    Verify(evaluate() == 1, "charged superweapon reads as one hundred percent");
    sw.IsPresent = false;
    Verify(evaluate() == 0, "absent superweapon cannot satisfy progress");
    sw.IsPresent = true;
    ai->Power = 30;
    Verify(evaluate() == 0, "low power re-evaluated without a frame boundary");
    ai->Power = 10;
    ai->IsHuman = true;
    Verify(TechRoutes::Allows(*ai, forbidden) && !TechRoutes::Matches(*ai, 1),
           "human house bypasses AI route restrictions");
    ai->IsHuman = false;
    NativeSave::PolicyBlock saved;
    Gate::Capture(saved);
    const auto next = Scen->RandomNumber;
    auto expected = next;
    map.Put_String(self.Name(), "AI.TechRouteChances", "0,100");
    Gate::Clear();
    Verify(Gate::Matches(saved) && Gate::Configure(&map, &saved) == digest && evaluate() == 1 &&
               expected() == Scen->RandomNumber(),
           "restore preserves graph and selected route without rolling again");
    Verify(Gate::Configure(&map, nullptr) != digest && evaluate() == 0 && TechRoutes::Allows(*ai, forbidden),
           "fresh scenario honors map route chance overrides");
    map.Put_String(self.Name(), "AI.TechRouteChances", "1,98.999999");
    auto untouched = Scen->RandomNumber;
    Gate::Configure(&map, nullptr);
    Verify(TechRoutes::Allows(*ai, primary) && TechRoutes::Allows(*ai, forbidden) &&
               Scen->RandomNumber() == untouched(),
           "invalid chance total leaves route disabled without RNG");
    map.Put_String("AI", "AITrigger.RespectTechLevel", "no");
    map.Put_String("P5LEVEL", "TechLevel.Min", "8");
    map.Put_String("P5LEVEL", "TechLevel.Max", "9");
    map.Put_String("mAiN", "Subtype", "Either");
    map.Put_String("Either", "Subtype", "Low,Either");
    Gate::Configure(&map, nullptr);
    Verify(fallback() == 0 && main.Condition_Binding().root == -1 && evaluate() == 0,
           "invalid recursive Any cannot pass through an earlier true branch");
    ai->Control.TechLevel = 9;
    Verify(fallback() == -1, "local tech ceiling inclusive");
    ai->Control.TechLevel = 10;
    Verify(fallback() == 0, "local tech ceiling enforced");
    map.Put_String("Either", "Subtype", "NoYard");
    map.Put_String("NoYard", "Value", "0.5");
    Gate::Configure(&map, nullptr);
    Verify(main.Condition_Binding().root == -1, "fractional unit count rejected");
    map.Put_String("mAiN", "Subtype", "Power");
    map.Put_String("Power", "House", "Neutral");
    map.Put_String("Power", "Value", "160");
    Gate::Configure(&map, nullptr);
    Verify(evaluate() == 1, "neutral condition resolves the civilian house independently of enemy");
    neutral->Drain = 41;
    Verify(evaluate() == 0, "neutral power changes are read live");
    map.Put_String("P5MAIN", "Conditions", "<none>");
    Gate::Configure(&map, nullptr);
    Verify(evaluate() == -1, "map removes named condition and restores native primary");
    RuleINI = prior;
    Gate::Configure(nullptr, nullptr);
    Session.Type = mode;
    Scen->RandomNumber = rng;
}

static void CheckAIConditions(HouseClass& player) {
    namespace Gate = GameExtensions::AIConditions;
    const auto oldLevel = player.Control.TechLevel;
    auto* original = RuleINI;
    CCINIClass rules, map, empty;
    RuleINI = &rules;
    UnitTypeClass carrier("P5CARR");
    InfantryTypeClass engineer("P5EN");
    AITriggerTypeClass raid("P5RAID");
    rules.Put_String("AITriggerTypes", raid.Name(),
                     "Assault,<none>,<all>,5,-1,<none>,00,30,10,60,1,0,1,0,<none>,1,1,1");
    Verify(raid.Read_INI(rules), "raid trigger parses raw level");
    rules.Put_String("AI", "AITrigger.RespectTechLevel", "yes");
    rules.Put_String("Conditions", "1", "P5ROOT");
    rules.Put_String("Subtype", "1", "P5FLAG");
    rules.Put_String("Subtype", "2", "P5A");
    rules.Put_String("Subtype", "3", "P5B");
    rules.Put_String("P5ROOT", "Type", "All");
    rules.Put_String("P5ROOT", "Subtype", "P5FLAG, P5A, P5B");
    rules.Put_String("P5FLAG", "Type", "CaptureRaids");
    rules.Put_String("P5FLAG", "House", "Self");
    rules.Put_String("P5FLAG", "Value", "yes");
    rules.Put_String("P5A", "Type", "Prerequisite");
    rules.Put_String("P5A", "Object", carrier.Name());
    rules.Put_String("P5B", "Type", "Prerequisite");
    rules.Put_String("P5B", "Object", engineer.Name());
    rules.Put_String(raid.Name(), "Conditions", "P5ROOT");
    const auto hash = Gate::Configure(&map, nullptr);
    const auto& gate = raid.Condition_Binding();
    Verify(hash && gate.root > 0 && gate.minimum == 5 && Gate::Valid(gate), "raid registered All");
    auto pass = [&] { return Gate::Evaluate(gate, player, nullptr) == 1; };
    const bool enabled = GameExtensions::TeamRaid::Enabled(player);
    map.Put_String("P5FLAG", "Value", enabled ? "yes" : "no");
    map.Put_String(raid.Name(), "TechLevel.Max", "7");
    const auto digest = Gate::Configure(&map, nullptr);
    player.Control.TechLevel = 4;
    Verify(digest != hash && !pass(), "raid raw AI trigger tech floor");
    player.Control.TechLevel = 8;
    Verify(!pass(), "raid upper tech limit");
    player.Control.TechLevel = 5;
    Verify(pass(), "raid exact level and matching mode");
    engineer.Prerequisite.Add(INT_MAX);
    Verify(!pass(), "raid missing engineer prerequisite");
    engineer.Prerequisite.Clear();
    carrier.Prerequisite.Add(INT_MAX);
    Verify(!pass(), "raid missing transport prerequisite");
    carrier.Prerequisite.Clear();
    map.Put_String("P5FLAG", "Value", enabled ? "no" : "yes");
    Gate::Configure(&map, nullptr);
    Verify(!pass(), "raid disabled by mode");
    map.Put_String("P5B", "Object", "P5UNKNOWN");
    Verify(Gate::Configure(&map, nullptr) && gate.root == -1 && !pass(), "raid unknown prerequisite fails closed");
    map.Put_String("P5B", "Object", engineer.Name());
    map.Put_String("P5FLAG", "Value", enabled ? "yes" : "no");
    Gate::Configure(&map, nullptr);
    NativeSave::PolicyBlock saved, readback;
    saved.header.semantics = 1;
    saved.header.mapVersion = NativeSave::VariableVersion();
    Gate::Capture(saved);
    ILockBytesPtr bytes;
    IStoragePtr storage;
    Verify(saved.nodes.size() == 4 && saved.edges.size() == 3 &&
               SUCCEEDED(CreateILockBytesOnHGlobal(nullptr, TRUE, &bytes)) &&
               SUCCEEDED(StgCreateDocfileOnILockBytes(bytes, STGM_CREATE | STGM_READWRITE | STGM_SHARE_EXCLUSIVE,
                                                      0, &storage)) &&
               saved.Write(storage) &&
               readback.Read(storage, NativeSave::PolicyVersion(), saved.header.mapVersion) &&
               Gate::Matches(readback),
           "condition program stream roundtrip");
    saved.edges[0] = uint32_t(saved.nodes.size() - 1);
    Verify(!Gate::Matches(saved), "cyclic condition rejected on restore");
    saved.edges = readback.edges;
    saved.nodes[1].object = INT_MAX;
    Verify(!Gate::Matches(saved), "invalid prerequisite key rejected on restore");
    IStreamPtr stream;
    Verify(SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) && SUCCEEDED(raid.Save(stream, FALSE)),
           "raid trigger native save");
    RuleINI = &empty;
    // The session digest also covers team scheduling, even with no conditions.
    // Inspect the trigger and stored graph directly when testing reset.
    const auto freshDigest = Gate::Configure(nullptr, nullptr);
    NativeSave::PolicyBlock fresh;
    Gate::Capture(fresh);
    Verify(freshDigest != digest && !gate.root && fresh.nodes.empty() && fresh.edges.empty() &&
               fresh.routes.empty(), "raid fresh session resets binding");
    Verify(SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) && SUCCEEDED(raid.Load(stream)) &&
               SUCCEEDED(Swizzler.Reset()) && Gate::Matches(readback) &&
               Gate::Configure(nullptr, &readback) == digest && pass(),
           "raid restored without consulting changed INI");
    Swizzler.Discard();
    auto invalid = raid.Condition_Binding();
    invalid.root = INT_MIN;
    Verify(!Gate::Valid(invalid), "corrupted condition binding rejected");
    player.Control.TechLevel = oldLevel;
    RuleINI = original;
    Gate::Configure(nullptr, nullptr);
}
