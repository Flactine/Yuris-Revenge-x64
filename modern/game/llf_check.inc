// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/llf.h"
#include "game/vector_font.h"
#include "game/extensions/heading.h"
#include "mixfile.h"
#include "crc.h"
#include "cd.h"

extern const wchar_t *AresReleaseNote;

static void CheckLLF(const std::vector<unsigned char>& base, const std::vector<unsigned char>& patch)
{
    AresCSF::Table strings;
    std::vector<int> warnings;
    auto report = [&](int row, std::string_view, const char*) { warnings.push_back(row); };
    const char input[] =
        "\xef\xbb\xbf# comment\r\n"
        "  orphan\r\n"
        "Name:Base: >- # multiline\n"
        "  \xe4\xb8\xad\xe6\x96\x87: 100% # note\n"
        "  # ignore this line\n"
        "    [color=#ffaa00]#1[/color]\r"
        "  \r\n"
        "  \xf0\x9f\x8c\x8d\n"
        "Brief: Start\n"
        "  End \\#1 C:\\new\n"
        "Broken\n"
        "Empty: \n"
        "Dup: previous\n"
        "dUP: last\n"
        "Dup: corrupt\n"
        "  \xc0\x80\n"
        "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
        "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
        "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
        "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx: no\n"
        "Nul: left\0right\n"
        "Next: good";
    const int applied = YR::LLF::Read(strings, {input, sizeof(input)-1}, 0, report);
    auto match = [&](const char* key, const wchar_t* expected) {
        auto* item = strings.Find(key);
        return item && item->Text == expected;
    };
    Check(applied == 6 && strings.Count() == 5 && strings.Values == 5 &&
        match("NAME:Base", L"\u4e2d\u6587: 100%\n  [color=#ffaa00]#1[/color]\n\n\U0001f30d") &&
        match("Brief", L"Start\nEnd #1 C:\\new") && match("Empty", L""),
        "LLF preserves UTF-8, indentation, blank lines, CSF styles and literals across CRLF/CR/LF");
    Check(warnings == std::vector<int>{2,11,14,16,17,18} && match("Dup", L"last") && match("Next", L"good"),
        "LLF reports duplicate, invalid byte, orphan, oversized and malformed rows without losing valid records");
    strings.Values = AresCSF::Table::Limit;
    warnings.clear();
    YR::LLF::Read(strings, "Full: omitted\nDUP: replaced", 99, report);
    Check(!strings.Find("Full") && match("Dup", L"replaced") && warnings == std::vector<int>{1},
        "LLF permits replacements at the CSF limit without inserting excess labels");

    // Exercise the production lookup in a private directory; never overwrite
    // a real mod's numbered tables, even when run from the game directory.
    wchar_t original[32768];
    const auto cwd = GetCurrentDirectoryW(ARRAY_SIZE(original), original);
    const auto dir = L"yr-llf-" + std::to_wstring(GetCurrentProcessId());
    if (!cwd || cwd >= ARRAY_SIZE(original) || !CreateDirectoryW(dir.c_str(), nullptr) ||
        !SetCurrentDirectoryW(dir.c_str())) {
        Check(false, "create isolated LLF fixture");
        return;
    }
    auto write = [](const char* path, const auto& bytes) {
        FILE *file = nullptr;
        if (fopen_s(&file, path, "wb")) return false;
        const auto count = fwrite(bytes.data(), 1, bytes.size(), file);
        return fclose(file) == 0 && count == bytes.size();
    };
    std::string content = "FromMix: loaded\nWinner: MIX";
    CRCEngine crc;
    const char name[] = "STRINGTABLE42.LLF";
    const int length = int(content.size());
    const MixFileClass::SubBlock entry{crc(name, sizeof(name)-1), 0, length};
    std::string mix("\x01\0", 2);
    mix.append(reinterpret_cast<const char*>(&length), sizeof(length));
    mix.append(reinterpret_cast<const char*>(&entry), sizeof(entry));
    mix += content;
    const auto disk = CD::Get_Required_Disk();
    CD::Set_Required_Disk(DISK_LOCAL);
    if (write("base.csf", base) && write("stringtable99.csf", patch) &&
        write("stringtable00.llf", std::string("Name:Base: LLF\nWinner: low\nName:Bitmap: [u][b]AB[/b][/u]\nBrief:Bitmap: [color=#55FF55]Title[/color]")) &&
        write("stringtable99.llf", std::string("Winner: high\nTXT_RELEASE_NOTE: beta\nYRHUD:Reset: test\nYRHUD:Off: \nTXT_HK_APPLY: \xe5\xba\x94\xe7\x94\xa8\nMSG:DirectionalSW_Bearing: Aim here")) &&
        write("language-test.mix", mix)) {
        MixFileClass archive("language-test.mix", nullptr);
        auto lookup = [](const char* key) {
            return std::wstring_view(StringTable::LoadString(key, nullptr, __FILE__, __LINE__));
        };
        Check(StringTable::LoadFile("base.str") && lookup("Name:Base") == L"LLF" &&
            lookup("FromMix") == L"loaded" && lookup("winner") == L"high" &&
            AresReleaseNote && !wcscmp(AresReleaseNote, L"beta"),
            "LLF 00 overrides CSF 99, sparse MIX and loose LLF overlay in numeric order");
        YR::Text::Configure();
        const auto styled = lookup("Name:Bitmap");
        const auto colored = lookup("Brief:Bitmap");
        Check(!YR::Text::Enabled() && YR::Text::RichTextEnabled() &&
            styled.find(L'[')==styled.npos && styled.find(L"AB")!=styled.npos &&
            styled.data()==lookup("Name:Bitmap").data() &&
            colored.find(L'[')==colored.npos && colored.find(L"Title")!=colored.npos,
            "LLF bitmap markup and stable string pointers without a vector font");
        YR::Text::Close();
        const auto revision = AresCSF::TextRevision();
        Check(!wcscmp(AresCSF::CommandText("TXT_HK_APPLY",L"Apply",L"fallback"),L"\u5e94\u7528"),
            "hotkey labels use the LLF translation ahead of either language fallback");
        using GameExtensions::Heading::BearingPrompt;
        Check(!wcscmp(BearingPrompt(),L"Aim here"),"heading prompt accepts an LLF translation");
        Check(!wcscmp(AresCSF::OptionalText("YRHUD:Reset", L"Reset"), L"test") &&
            !wcscmp(AresCSF::OptionalText("YRHUD:Off", L"OFF"), L"OFF") &&
            !wcscmp(AresCSF::OptionalText("YRHUD:On", L"ON"), L"ON"),
            "HUD uses LLF entries and English for missing or empty labels");
        StringTable::Unload();
        constexpr auto english=L"Choose the flight direction. Right-click to cancel.";
        Check(!wcscmp(BearingPrompt(),english),"heading prompt without any language table");
        Check(revision != AresCSF::TextRevision() &&
            !wcscmp(AresCSF::OptionalText("YRHUD:Reset", L"Reset"), L"Reset"),
            "HUD pixels expire with the language table");
        DeleteFileA("stringtable00.llf");
        DeleteFileA("stringtable99.llf");
        Check(StringTable::LoadFile("base.str") && lookup("Name:Base") == L"New" &&
            lookup("Winner") == L"MIX" && !AresReleaseNote, "LLF unload drops old overrides before reload");
        Check(!wcscmp(BearingPrompt(),english),"heading prompt English fallback");
        StringTable::Unload();
        auto chinese=base;
        const CSFLanguages language=CSF_CHINESE;
        std::memcpy(chinese.data()+offsetof(CSFHeader,Language),&language,sizeof(language));
        Check(write("base.csf",chinese) && StringTable::LoadFile("base.str") &&
            !wcscmp(BearingPrompt(),L"\u8bf7\u9009\u62e9\u98de\u673a\u98de\u5f80\u7684\u65b9\u5411\uff08\u53f3\u952e\u53d6\u6d88\uff09"),
            "heading prompt Chinese fallback");
        StringTable::Unload();
    } else Check(false, "write LLF fixture");
    CD::Set_Required_Disk(disk);
    for (auto file : {"base.csf", "stringtable99.csf", "stringtable00.llf", "stringtable99.llf",
                       "language-test.mix", "YR-LLF.log"}) DeleteFileA(file);
    Check(SetCurrentDirectoryW(original) && RemoveDirectoryW(dir.c_str()), "remove isolated LLF fixture");
}
