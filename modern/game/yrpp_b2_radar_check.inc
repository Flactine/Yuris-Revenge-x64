// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace R19=GameExtensions::Battle::RadarStyle;
    CHECK(R19::Read(YR_B_UI_STEALTH,774,nullptr,nullptr,1,1)==1);
    CHECK(R19::Read(YR_B_UI_STEALTH,774,nullptr,nullptr,0,1)==0);
    CHECK(R19::Read(YR_B_UI_STEALTH,player.HeapID,&player,nullptr,1,1)==0);
    CHECK(R19::Read(YR_B_UI_STEALTH,player.HeapID,&player,nullptr,0,1)==1);
    CHECK(R19::Read(YR_B_UI_STEALTH,775,nullptr,nullptr,1,1)==1);
    CHECK(R19::Ink(&player,774)==0xffffff && R19::Ink(&player,775)==-1);
    CHECK(R19::Ink(nullptr,774)==-1 && R19::Ink(&player,-1)==-1);
    CHECK(R19::Scheme(&player,774,8)==7 && R19::Scheme(&player,774,7)==-1);
    CHECK(R19::Scheme(&player,774,0)==-1 && R19::Scheme(nullptr,774,8)==-1);
}
