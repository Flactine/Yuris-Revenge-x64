// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace L15=GameExtensions::Battle::Labels;
    CHECK(!L15::Route(nullptr,778,3,false) && !L15::Route(L"",778,3,false));
    CHECK(L15::Route(L"\u4efb\u52a1",778,3,false) && !L15::Route(L"\u4efb",778,3,true));
    CHECK(!L15::Route(L"message",778,3,false));
    CHECK(L15::Pointer(778,9,1) && !L15::Pointer(778,9,-1));
    CHECK(!L15::Pointer(778,9,0) && !L15::Pointer(778,9,2));
    CHECK(L15::Scheme(778,1558)==1557 && L15::Scheme(778,1557)==-1);
    CHECK(L15::Scheme(-2,16)==-1 && L15::Scheme(778,0)==-1);
}
