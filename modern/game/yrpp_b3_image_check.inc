// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace Img3=GameExtensions::Battle::Image;
    CCINIClass art3;
    CHECK(art3.Put_String("B_BASE","Image","B_ALT"));
    CHECK(art3.Put_String("B_ALT","Image","B_THIRD"));
    char name3[26]{};
    const char* section3="B_BASE";
    CHECK(Img3::Stem(art3,section3,false,name3)==section3);
    const auto* alias3=Img3::Stem(art3,section3,true,name3);
    CHECK(alias3==name3 && !std::strcmp(alias3,"B_ALT"));
    CHECK(Img3::Pair(section3,alias3,[](auto,auto ext){ return !std::strcmp(ext,".VXL"); })==section3);
    CHECK(Img3::Pair(section3,alias3,[](auto,auto){ return true; })==alias3);
    CHECK(art3.Put_String("B_BASE","Image","../escape"));
    CHECK(Img3::Stem(art3,section3,true,name3)==section3);
    CHECK(art3.Put_String("B_BASE","Image","B_12345678901234567890123456789"));
    CHECK(Img3::Stem(art3,section3,true,name3)==section3);
}
