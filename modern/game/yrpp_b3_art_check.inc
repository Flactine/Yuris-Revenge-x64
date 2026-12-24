// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace AV3=GameExtensions::Battle::ArtView;
    struct Axis { float X,Y,Z; };
    const auto v=AV3::Direction(Axis{.6f,0.f,.8f});
    CHECK(v.X==.6f && v.Y==.8f && v.Z==0.f);
    const auto bad=AV3::Direction(Axis{-.6f,0.f,.8f});
    CHECK(bad.X==-.6f && bad.Z==.8f);
    CHECK(!AV3::Palette(1,0,"B_B3_PALETTE",1000,nullptr));
    CHECK(!AV3::Palette(2,0,"B_B3_PALETTE",1000,nullptr));
    CHECK(AV3::Stamp(true,1,"B_B3_STAMP",2,2,3)==0);
    CHECK(AV3::Stamp(false,1,"B_B3_STAMP",2,2,11)==11);
    CHECK(AV3::Stamp(false,1,"B_B3_STAMP",2,2,4)==4);
    CHECK(AV3::Stamp(false,1,"B_B3_STAMP",2,2,6)==0);
    CHECK(AV3::Stamp(false,1,"B_B3_STAMP",2,2,12)==0);
}
