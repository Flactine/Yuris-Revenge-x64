// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace O18=GameExtensions::Battle::Overload;
    O18::Query q{nullptr,nullptr,774,8};
    CHECK(q.Read(O18::Step,1,1)==4);
    CHECK(q.Read(O18::Delay,4,15)==0 && q.Read(O18::Damage,4,7)==19);
    CHECK(q.Read(O18::System,4,-2,7)==-1 && q.Read(0,4,3,6)==-1);
    CHECK(q.Read(O18::Damage,4,7,18)==7 && q.Read(O18::System,3,-2,7)==-2);
    CHECK(q.Read(O18::Particles,4,5,256)==256 && q.Read(O18::Particles,4,6,256)==6);
    q.captives=9;
    CHECK(q.Read(O18::Step,2,2)==2 && q.Read(0,4,3,6)==3);
    struct List {
        int size;
        int Count() const { return size; }
        int operator[](int i) const { return i+9; }
    };
    CHECK(!O18::At(List{0},4) && O18::At(List{2},INT32_MAX)==10);
}
