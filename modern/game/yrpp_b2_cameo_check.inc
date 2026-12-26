// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace C22=GameExtensions::Battle::Cameo;
    CHECK(C22::IsLockedCard(&player,774,8) && !C22::IsLockedCard(&player,774,9));
    CHECK(!C22::IsLockedCard(nullptr,774,8) && !C22::IsLockedCard(&player,774,-1));
    const auto missing=C22::Read(0,nullptr,774,0,false,false);
    CHECK(!std::strcmp(missing.name,"miss.shp") && !missing.pcx && !missing.frame);
    CHECK(C22::Read(1,nullptr,774,0,true,true).pcx);
    CHECK(!C22::Read(1,nullptr,774,2,true,true).name[0]);
    CHECK(!C22::Read(2,nullptr,774,0,false,false).name[0]);
    CHECK(!C22::Read(3,nullptr,774,0,false,false).name[0]);
    const auto overlay=C22::Read(4,nullptr,774,7,false,false);
    CHECK(overlay.frame==7 && !std::strcmp(overlay.name,"layer.shp") && !std::strcmp(overlay.palette,"test.pal"));
    CHECK(!C22::Read(4,nullptr,774,8,false,false).name[0]);
    CHECK(C22::Read(4,nullptr,774,3,false,false).frame==3 && !missing.palette[0]);
    CHECK(!C22::Read(4,nullptr,774,-1,false,false).name[0]);
    CHECK(!C22::Read(0,nullptr,775,0,false,false).name[0]);
}
