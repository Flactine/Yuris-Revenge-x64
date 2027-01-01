// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors

#include "xstraw.h"
#include <string>

static void IniCompositionCheck()
{
    CCINIClass parsed;
    char data[] = "[Parent]\nA=1\nB=2\n[Child] : [Parent]\nA=3\n[BaseTypes]\n+=A\n[Types]:[BaseTypes]\n+=B";
    BufferStraw input(data, sizeof(data)-1);
    Check(parsed.Load(input, false) && parsed.Get_Int("Child", "A", 0) == 3 &&
        parsed.Get_Int("Child", "B", 0) == 2 && parsed.Entry_Count("Types") == 2 &&
        strcmp(parsed.Get_Entry("Types", 0), parsed.Get_Entry("Types", 1)),
        "INI inheritance and repeated list keys retain explicit values and final line");
    char patch[] = "[Sub]:[Child]\nB=4\n[Types]\n+=C\n";
    BufferStraw more(patch, sizeof(patch)-1);
    Check(parsed.Load(more, false) && parsed.Get_Int("Sub", "A", 0) == 3 &&
        parsed.Get_Int("Sub", "B", 0) == 4 && parsed.Entry_Count("Types") == 3 &&
        !strcmp(parsed.Find_Entry("Types", parsed.Get_Entry("Types", 0))->Value, "A") &&
        !strcmp(parsed.Find_Entry("Types", parsed.Get_Entry("Types", 2))->Value, "C"),
        "merging a second INI inherits the loaded parent and appends a third list item");
    std::string values = "7";
    for (int i = 0; i < 600; ++i) values += ",1234";
    values += ",99";
    std::string longIni = "[Long]\r\nValues=" + values + "\r\n[Inherited]:[Long]\r\nExtra=yes";
    CCINIClass extended;
    BufferStraw original(longIni.data(), int(longIni.size()));
    Check(extended.Load(original, false), "load long INI values");
    const auto ints = extended.Get_IntList("Inherited", "Values", {});
    Check(ints.Count() == 602 && ints[0] == 7 && ints[601] == 99 &&
        extended.Get_Bool("Inherited", "Extra", false), "inherited numeric list reaches past 3 KB");
    std::string replacement = "[Long]\nValues=" + values + ",42";
    BufferStraw overlay(replacement.data(), int(replacement.size()));
    Check(extended.Load(overlay, false), "merge long INI line without a final newline");
    const auto changed = extended.Get_IntList("Long", "Values", {});
    char shortValue[5] = {};
    Check(changed.Count() == 603 && changed[602] == 42 &&
        extended.Get_String("Long", "Values", "", shortValue, sizeof(shortValue)) == 4 &&
        !strcmp(shortValue, "7,12"), "long merged list and bounded fixed destination");
    wchar_t bounded[5] = {0, 0, 0, 0, L'!'};
    extended.Put_String("Long", "Wide", "41,42,43,44,45");
    Check(extended.Get_UnicodeString("Long", "Wide", L"", bounded, 4) == 3 &&
        !wcscmp(bounded, L"ABC") && bounded[4] == L'!' &&
        extended.Get_UnicodeString("Long", "Missing", L"ABCDE", bounded, 4) == 3 &&
        !wcscmp(bounded, L"ABC") && bounded[4] == L'!', "encoded INI values reserve the terminator");
    std::string root = "yr-rules-" + std::to_string(GetCurrentProcessId());
    auto save = [&](const std::string &name, const std::string &content) {
        auto f = CreateFileA(name.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
            FILE_ATTRIBUTE_TEMPORARY, nullptr);
        if (f == INVALID_HANDLE_VALUE) return false;
        DWORD written = 0;
        bool ok = WriteFile(f, content.data(), DWORD(content.size()), &written, nullptr) && written == content.size();
        CloseHandle(f);
        if (!ok) DeleteFileA(name.c_str());
        return ok;
    };
    const auto a = root + "a.ini", b = root + "b.ini", c = root + "c.ini";
    auto child = save(a, "[Child]\nA=4\n[$Include]\n1="+b);
    auto nested = save(b, "[Child]\nA=5\nB=6\n[#include]\n1="+a);
    auto last = save(c, "[Child]\nB=7\n[YENGINEER]\nTechLevel=-1");
    if (child && nested && last) {
        parsed.Put_String("#include", "1", a.c_str());
        parsed.Put_String("#include", "2", c.c_str());
        parsed.Load_Includes("rulesmd.ini");
        Check(parsed.Get_Int("Child","A",0)==5 && parsed.Get_Int("Child","B",0)==7,
            "nested includes apply depth first, skip cycles and preserve sibling order");

        CCINIClass mission;
        mission.Put_String("$Include", "0", a.c_str());
        mission.Put_String("$Include", "1", c.c_str());
        mission.Put_Int("Child", "A", 42);
        mission.Load_Includes("all01t.map", true);
        Check(mission.Get_Int("YENGINEER", "TechLevel", 2) == -1 &&
            mission.Get_Int("Child", "A", 0) == 42 && mission.Get_Int("Child", "B", 0) == 7 &&
            !mission.Is_Present("$Include") && !mission.Is_Present("#include"),
            "campaign includes supply missing rules, keep mission overrides and terminate cycles");
    } else Check(false, "create INI include fixtures");
    if (child) DeleteFileA(a.c_str());
    if (nested) DeleteFileA(b.c_str());
    if (last) DeleteFileA(c.c_str());
}

static void CampaignAlliesCheck(HouseTypeClass &country)
{
    // Multiple scenario houses may share the same country. The last ones
    // must survive both the old 128-byte cutoff and whitespace after commas.
    std::array<std::unique_ptr<HouseClass>, 23> players;
    std::string map = "[Scenario]\nAllies=Unknown House";
    unsigned expected = 0;
    for (int i = 0; i < 23; ++i) {
        auto &player = players[i];
        player.reset(new HouseClass(&country));
        const auto name = "Faction " + std::to_string(i) + " House";
        player->IniName = TStringID<HOUSE_NAME_MAX>(name.c_str());
        if (i == 3 || i == 12) continue;
        map += ", " + name + " ";
        expected |= 1u << player->HeapID;
    }
    CCINIClass scenario;
    BufferStraw data(map.data(), int(map.size()));
    Check(scenario.Load(data, false) &&
        unsigned(scenario.Get_Houses("Scenario", "Allies", 0)) == expected &&
        scenario.Get_Houses("Scenario", "Missing", 42) == 42,
        "23 campaign houses resolve late allies by instance and ignore unknown names");
    Check(scenario.Put_Houses("Scenario", "RoundTrip", int(expected)) &&
        unsigned(scenario.Get_Houses("Scenario", "RoundTrip", 0)) == expected,
        "long campaign alliance list round trip");
}
