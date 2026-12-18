// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/script_lists.h"
#include "persistence/policy_block.h"
#include "script.h"
#include "infatype.h"
#include "unittype.h"
#include "airctype.h"
#include "builtype.h"

static void CheckScriptLists(HouseClass&)
{
    namespace L = GameExtensions::ScriptLists;
    auto* original = RuleINI;
    NativeSave::PolicyBlock previous;
    L::Capture(previous);
    const auto oldDigest = L::Digest();
    CCINIClass rules, map;
    RuleINI = &rules;
    ScriptTypeClass a("P5CHOICEA"), b("P5CHOICEB"), empty("P5EMPTY");
    a.MissionCount = b.MissionCount = 1;
    a.MissionList[0] = TeamMissionClass(TMISSION_GUARD,1);
    b.MissionList[0] = TeamMissionClass(TMISSION_GUARD,2);

    {
        InfantryTypeClass soldier("P5SOLDIER");
        UnitTypeClass tank("P5TANK");
        AircraftTypeClass plane("P5PLANE");
        BuildingTypeClass yard("P5YARD");
        rules.Put_String("AITargetTypes","42","P5YARD, p5tank,,MISSING, P5PLANE,P5SOLDIER,P5TANK");
        rules.Put_String("AITargetTypes","3","P5YARD");
        map.Put_String("AITargetTypes","3","BAD");
        map.Put_String("AITargetTypes","extra","P5PLANE");
        L::Configure(nullptr,nullptr);
        Verify(L::TargetCount(0) == 5 && L::TargetAt(0,0) == &yard && L::TargetAt(0,1) == &tank &&
            L::TargetAt(0,2) == &plane && L::TargetAt(0,3) == &soldier && L::TargetAt(0,4) == &tank &&
            L::TargetAt(1,0) == &yard, "AITargetTypes resolves all four registries and skips unknown entries");
        Verify(L::TargetSlot(0,&tank) == 1 && L::TargetSlot(0,&yard) == 0 &&
            L::TargetSlot(0,&soldier) == 3 && L::TargetSlot(0,&plane) == 2 &&
            L::TargetSlot(1,&tank) == -1, "AITargetTypes lookup returns the first slot for duplicates");
        const auto before = L::Digest();
        L::Configure(&map,nullptr);
        Verify(before && before != L::Digest() && !L::TargetCount(1) && L::TargetSlot(1,&yard) == -1 &&
            L::TargetSlot(2,&plane) == 0 && L::TargetSlot(-1,&plane) == -1 && L::TargetSlot(0,nullptr) == -1 &&
            !L::TargetAt(0,-1) && !L::TargetAt(0,5) && !L::TargetCount(INT_MAX),
            "AITargetTypes map override preserves empty groups and appends new keys");
        L::Clear();
        Verify(!L::TargetAt(0,0) && L::TargetSlot(0,&tank) == -1, "AITargetTypes clear drops reverse index");
    }
    // The enclosing map-rules fixture has this full-width vehicle in its policy.
    rules.Put_String("AITargetTypes","42","ABCDEFGHIJKLMNOPQRSTUVWX");
    rules.Put_String("AITargetTypes","3","UNKNOWN");
    map.Put_String("AITargetTypes","extra","abcdefghijklmnopqrstuvwx");
    rules.Put_String("AIScriptsList","late","P5CHOICEA,,p5choiceb, P5CHOICEA");
    rules.Put_String("AIScriptsList","7","P5CHOICEB");
    rules.Put_String("AIScriptsList","early",",,");
    map.Put_String("AIScriptsList","7","P5CHOICEA");
    map.Put_String("AIScriptsList","other","BAD,P5EMPTY,P5CHOICEB");
    L::Configure(nullptr,nullptr);
    Verify(L::Count(0) == 3 && L::At(0,0) == &a && L::At(0,1) == &b && L::At(0,2) == &a &&
        L::At(1,0) == &b && !L::Count(7), "16004 rules declaration order and repeated script weights");
    const auto rulesDigest = L::Digest();
    L::Configure(&map,nullptr);
    Verify(L::At(1,0) == &a && !L::Count(2) && L::Count(3) == 3 && !L::At(3,0) &&
        !L::At(3,1) && L::At(3,2) == &b, "16004 map replaces a key, preserves empty groups and appends new lists");
    Verify(!L::At(-1,0) && !L::At(0,-1) && !L::At(0,3) && !L::Count(INT_MAX),
        "16004 invalid list or element is safe");
    const auto savedDigest = L::Digest();
    Verify(savedDigest && rulesDigest != savedDigest,"16004 effective groups affect synchronized rules");

    NativeSave::PolicyBlock saved, restored;
    ILockBytesPtr bytes;
    IStoragePtr storage;
    Verify(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr,TRUE,&bytes)) &&
        SUCCEEDED(StgCreateDocfileOnILockBytes(bytes,STGM_CREATE|STGM_READWRITE|STGM_SHARE_EXCLUSIVE,0,&storage)) &&
        NativeSave::CapturePolicy(saved) && saved.header.scriptGroups == 4 && saved.header.scriptSlots == 7 &&
        saved.Write(storage) &&
        restored.Read(storage,NativeSave::PolicyVersion(),NativeSave::VariableVersion()) &&
        L::Matches(restored),
        "16004 script lists survive the native policy stream");
    const auto* unit = L::TargetAt(0,0);
    Verify(unit && restored.header.targetGroups == 3 && restored.header.targetSlots == 2 &&
        restored.targets.slots == saved.targets.slots && restored.targets.ends == saved.targets.ends,
        "AITargetTypes round trip includes 24-byte names and empty lists");
    saved.targets.ends[1] = 0;
    Verify(!saved.Write(storage),"AITargetTypes rejects descending bounds");
    saved = restored;
    saved.targets.slots[1] = INT_MAX;
    Verify(!saved.Write(storage) && !L::Matches(saved),"AITargetTypes rejects invalid category references");
    saved = restored;
    saved.targets.slots[1] = -1;
    Verify(!saved.Write(storage),"AITargetTypes rejects a missing type marker");
    saved = restored;
    saved.header.schema = 4;
    Verify(!saved.Write(storage),"AITargetTypes rejects prior policy schema");
    saved = restored;
    saved.scripts.ends[1] = 0;
    Verify(!saved.Write(storage),"16004 rejects descending script group ends");
    saved = restored;
    saved.scripts.slots[1] = -2;
    Verify(!saved.Write(storage),"16004 rejects an undefined negative slot");
    saved.scripts.slots[1] = ScriptTypes.Count();
    Verify(!L::Matches(saved),"16004 rejects unavailable script types after load");
    saved = restored;
    saved.header.chronoSphere = -2;
    Verify(!saved.Write(storage),"10104 rejects an invalid negative superweapon index");
    NativeSave::PolicyBlock plain;
    plain.header.chronoWarp = 0;
    Verify(!plain.Write(storage),"10104 no superweapon references without active map rules");

    ++b.MissionList[0].Data.Value;
    L::Configure(&map,nullptr);
    Verify(L::Digest() != savedDigest,"16004 group digest includes target script operands");
    --b.MissionList[0].Data.Value;
    L::Clear();
    Verify(L::Digest() == 0 && !L::Count(0),"16004 clear retires group state");
    map.Put_String("AITargetTypes","extra","BAD");
    map.Put_String("AIScriptsList","7","P5CHOICEB");
    L::Configure(&map,&restored);
    Verify(L::Digest() == savedDigest && L::At(1,0) == &a && L::At(3,2) == &b,
        "16004 saved groups override changed INI");
    Verify(L::TargetAt(2,0) == unit && L::TargetSlot(2,unit) == 0,
        "AITargetTypes restores the saved slot and derived index over changed INI");
    RuleINI = original;
    L::Configure(nullptr,&previous);
    Verify(L::Digest() == oldDigest,"16004 restore previous group state");
}
