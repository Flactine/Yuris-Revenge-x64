// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace T26=GameExtensions::Battle::Tip;
    wchar_t exact26[6]=L"X",short26[5]=L"X",empty26[4]{};
    CHECK(T26::Append(exact26,&player,-401,3,true,false));
    CHECK(exact26[0]=='X' && exact26[1]=='\n' && exact26[2]==0x7532 &&
          exact26[3]==0xd83d && exact26[4]==0xde03 && !exact26[5]);
    CHECK(!T26::Append(short26,&player,-401,3,false,true) && !std::wcscmp(short26,L"X"));
    CHECK(T26::Append(empty26,&player,-401,3,false,false) && !std::wcscmp(empty26,exact26+2));
    CHECK(!T26::Append(short26,&player,-401,2,false,false));
    CHECK(!T26::Append(short26,&player,-401,5,false,false));
    CHECK(!T26::Append(short26,&player,-401,0,false,false) && !std::wcscmp(short26,L"X"));
}
