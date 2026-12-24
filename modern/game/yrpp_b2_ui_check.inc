// SPDX-License-Identifier: GPL-3.0-or-later
// After loading the B peer, before enabling any simulation listener.
{
    namespace UI = GameExtensions::Battle::LocalUI;
    CHECK(UI::Flag(YR_B_UI_CHAT) && UI::Flag(YR_B_UI_CSF_SPACES));
    CHECK(UI::Seconds(120,0,30,false)==60 && UI::Seconds(120,0,30,true)==30);
    CHECK(UI::Seconds(120,4,30,false)==120 && UI::Seconds(0,0,30,true)==0);
    CHECK(UI::Blink(5,8)==2 && UI::Blink(5,7)==5 && UI::Blink(5,0)==-1);
    CHECK(YR::Input::DecodeLayoutByte(0xc0,1251)==L'\u0410');
    CHECK(YR::Input::DecodeLayoutByte(0xc0,1252)==L'\u00c0');
    CHECK(YR::Input::DecodeLayoutByte(0xc0,0)==0xc0 && YR::Input::DecodeLayoutByte(9,1251)==9);
    CHECK(YR::Input::LayoutCharacter(0x4e2d)==0x4e2d);

    auto entry = [](const wchar_t* value) {
        std::vector<unsigned char> bytes;
        auto append = [&](const void* src, size_t length) {
            const auto* first = static_cast<const unsigned char*>(src);
            bytes.insert(bytes.end(), first, first+length);
        };
        auto number = [&](int n) { append(&n,sizeof(n)); };
        number(CSF_SIGNATURE); number(3); number(1); number(1); number(0); number(CSF_US);
        number(CSF_LABEL_SIGNATURE); number(1); number(3); append("B2T",3);
        number(CSF_EXVALUE_SIGNATURE); number(int(wcslen(value)));
        while (*value) {
            const auto code = static_cast<wchar_t>(~*value++);
            append(&code,sizeof(code));
        }
        number(3); append("wav",3);
        return bytes;
    };
    AresCSF::Table table;
    const auto* source = L"  A  B \t C \n D  ";
    CHECK(table.Merge(entry(source),true));
    auto* item = table.Find("b2t");
    CHECK(item && item->Text==L"A B\tC\nD" && item->Extra=="wav");
    const auto* borrowed = item->BorrowOriginal();
    CHECK(borrowed && !wcscmp(borrowed,source));
    auto broken = entry(L"bad  patch");
    broken.pop_back();
    CHECK(!table.Merge(broken,false) && table.Find("B2T")->BorrowOriginal()==borrowed);
    CHECK(table.Merge(entry(L"valid"),false) && !table.Find("B2T")->original && !wcscmp(borrowed,source));
    CHECK(table.Merge(entry(L"one "),false) && table.Find("B2T")->Text==L"one");
    const auto* trailing = table.Find("B2T")->BorrowOriginal();
    CHECK(trailing && !wcscmp(trailing,L"one "));
    CHECK(table.Overlay("b2t",L"LLF  value",0)==AresCSF::Table::OverlayResult::Applied);
    CHECK(!table.Find("B2T")->original && table.Find("B2T")->Text==L"LLF  value" &&
        !wcscmp(trailing,L"one ") && !wcscmp(borrowed,source));
}
