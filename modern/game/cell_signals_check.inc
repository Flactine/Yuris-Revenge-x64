// SPDX-License-Identifier: GPL-3.0-or-later
struct TaggedCellFixture : MapClass {
    static DynamicVectorClass<Cell>& Roster() { return Map.*(&TaggedCellFixture::TaggedCells); }
};

static void CheckCellSignals()
{
    namespace Signals = YR::ECS::CellSignals;
    // Preserve any existing scenario's projection, including deliberately
    // unregistered fixture coordinates. The native roster is never cleared.
    struct Restore {
        Signals::Index saved;
        DynamicVectorClass<Cell> native = TaggedCellFixture::Roster();
        const int length = Map.Array.Length();
        Restore() {
            std::swap(saved,Signals::State());
            if (length < 5) {
                Map.Array.Resize(5);
                for (int i = length; i < 5; ++i) Map.Array[i] = nullptr;
            }
        }
        ~Restore() {
            TaggedCellFixture::Roster() = native;
            std::swap(saved,Signals::State());
            if (length < 5) Map.Array.Resize(length);
        }
    } restore;
    const int nativeCount = TaggedCellFixture::Roster().Count();
    {
        TagClass first, second;
        CellClass west, east, north, remote;
        west.Set_CellID(Cell(30000,30000));
        east.Set_CellID(Cell(30003,30000));
        north.Set_CellID(Cell(30000,29997));
        remote.Set_CellID(Cell(30007,30007));
        west.Attach_Tag(&first);
        east.Attach_Tag(&first);
        north.Attach_Tag(&second);
        remote.Attach_Tag(&second);
        const auto horizontal = [](int y,int first,int length,std::initializer_list<int> expected) {
            auto next = expected.begin();
            bool matching = true;
            const bool completed = Signals::Run<true>(y,first,length,[&](int x) {
                if (next == expected.end() || *next++ != x) matching = false;
                return true;
            });
            return completed && matching && next == expected.end();
        };
        const auto vertical = [](int x,int first,int length,std::initializer_list<int> expected) {
            auto next = expected.begin();
            bool matching = true;
            const bool completed = Signals::Run<false>(x,first,length,[&](int y) {
                if (next == expected.end() || *next++ != y) matching = false;
                return true;
            });
            return completed && matching && next == expected.end();
        };
        Check(first.AttachCount == 2 && second.AttachCount == 2 &&
            TaggedCellFixture::Roster().Count() == nativeCount + 4 &&
            horizontal(30000,29999,5,{30000,30003}) && vertical(30000,29996,5,{29997,30000}),
            "E12 tagged cell attachment maintains both ordered coordinate orientations");
        Check(horizontal(30000,30000,3,{30000}) && horizontal(30000,30001,3,{30003}) &&
            horizontal(30001,29999,10,{}) && vertical(30001,29990,20,{}),
            "E12 cell signals keep row column and exclusive range boundaries separate");
        west.Attach_Tag(&first);
        west.Attach_Tag(&second);
        Check(first.AttachCount == 1 && second.AttachCount == 3 &&
            TaggedCellFixture::Roster().Count() == nativeCount + 4 && horizontal(30000,29999,5,{30000,30003}),
            "E12 rebinding a cell tag updates references without duplicating native or derived coordinates");
        bool rebound = false;
        Signals::Run<true>(30000,30000,1,[&](int) { rebound = west.Tag == &second; return true; });
        Check(rebound, "E12 cell signal consumers observe the current tag after same-cell rebinding");
        int rebindings = 0;
        const bool reboundInside = Signals::Run<true>(30000,30000,1,[&](int) {
            ++rebindings;
            west.Attach_Tag(&first);
            west.Attach_Tag(&second);
            return true;
        });
        Check(reboundInside && rebindings == 1 && first.AttachCount == 1 && second.AttachCount == 3 &&
            TaggedCellFixture::Roster().Count() == nativeCount + 4,
            "E12 rebinding the current tag inside a callback never dispatches its coordinate twice");
        west.Detach(&first);
        Check(west.Tag == &second && horizontal(30000,29999,5,{30000,30003}),
            "E12 detaching a different tag preserves the current cell signal");
        west.Detach(&second);
        Check(!west.Tag && second.AttachCount == 2 && TaggedCellFixture::Roster().Count() == nativeCount + 3 &&
            horizontal(30000,29999,5,{30003}) && vertical(30000,29996,5,{29997}),
            "E12 detaching the current tag removes both coordinate orientations");
        west.Attach_Tag(&first);
        int calls = 0;
        const bool halted = Signals::Run<true>(30000,29999,5,[&](int) { ++calls; return false; });
        Check(!halted && calls == 1, "E12 a destroyed crossing actor stops cell signal dispatch immediately");
        calls = 0;
        Check(Signals::Run<true>(30000,30000,0,[&](int) { ++calls; return false; }) &&
            Signals::Run<true>(30000,30000,-1,[&](int) { ++calls; return false; }) && !calls,
            "E12 empty and reversed cell signal ranges dispatch no callbacks");

        // Removing both current and later entries invalidates every tree
        // iterator a naive walk might retain. New later coordinates remain visible.
        std::vector<int> visited;
        const bool changed = Signals::Run<true>(30000,30000,5,[&](int x) {
            visited.push_back(x);
            if (x == 30000) {
                west.Attach_Tag(nullptr);
                east.Attach_Tag(nullptr);
                east.Set_CellID(Cell(30002,30000));
                east.Attach_Tag(&second);
            }
            return true;
        });
        Check(changed && visited == std::vector<int>({30000,30002}) &&
            horizontal(30000,30000,5,{30002}),
            "E12 cell signal callbacks may remove and replace later coordinates during ordered dispatch");
        east.Attach_Tag(nullptr);
        north.Attach_Tag(nullptr);
        remote.Attach_Tag(nullptr);
        Check(TaggedCellFixture::Roster().Count() == nativeCount && !first.AttachCount && !second.AttachCount,
            "E12 tag fixtures release all native cell registrations and attachment counts");

        Signals::Add(2,4);
        Signals::Add(5,4);
        calls = 0;
        Check(Signals::Run<true>(4,0,9,[&](int) { ++calls; Signals::Clear(); return true; }) && calls == 1 &&
            horizontal(4,0,9,{}), "E12 clearing cell signals inside a callback leaves no stale tree cursor");
        Signals::Add(INT_MAX,6);
        Signals::Add(INT_MAX-1,6);
        Check(horizontal(6,INT_MAX-1,4,{INT_MAX-1,INT_MAX}),
            "E12 cell signal range arithmetic does not wrap at the signed integer boundary");
        Signals::Clear();
        TaggedCellFixture::Roster().Clear();
        west.Set_CellID(Cell(0,0));
        CellClass empty;
        empty.Set_CellID(Cell(1,0));
        auto* oldFirst = Map.Array[0];
        auto* oldSecond = Map.Array[1];
        Map.Array[0] = &west;
        Map.Array[1] = &empty;
        west.Attach_Tag(&first);
        TaggedCellFixture::Roster().Add(Cell(0,0));
        TaggedCellFixture::Roster().Add(Cell(-1,0));
        TaggedCellFixture::Roster().Add(Cell(1,0));
        Signals::Clear();
        Map.Rebuild_Cell_Signals();
        Map.Rebuild_Cell_Signals();
        Check(horizontal(0,0,2,{0}) && vertical(0,0,1,{0}) &&
            TaggedCellFixture::Roster().Count() == 1 && first.AttachCount == 1,
            "E12 repeated cell signal restore discards invalid duplicate and detached native roster entries");
        west.Attach_Tag(nullptr);
        Map.Array[0] = oldFirst;
        Map.Array[1] = oldSecond;

        Signals::Clear();
        TaggedCellFixture::Roster().Clear();
        west.Set_CellID(Cell(0,0));
        east.Set_CellID(Cell(1,0));
        north.Set_CellID(Cell(2,0));
        remote.Set_CellID(Cell(3,0));
        empty.Set_CellID(Cell(4,0));
        CellClass* original[5];
        CellClass* fixtures[] = {&west,&east,&north,&remote,&empty};
        for (int i = 0; i < 5; ++i) { original[i] = Map.Array[i]; Map.Array[i] = fixtures[i]; }
        west.Attach_Tag(&first);
        east.Attach_Tag(&first);
        north.Attach_Tag(&second);
        remote.Attach_Tag(&second);
        empty.Attach_Tag(&first);
        Map.Detach(&first);
        Check(!west.Tag && !east.Tag && !empty.Tag && north.Tag == &second && remote.Tag == &second &&
            !first.AttachCount && second.AttachCount == 2 && TaggedCellFixture::Roster().Count() == 2 &&
            TaggedCellFixture::Roster()[0] == north.CellID && TaggedCellFixture::Roster()[1] == remote.CellID &&
            horizontal(0,0,5,{2,3}) && vertical(0,0,1,{}),
            "E12 retiring a tag stably compacts adjacent and separated matching cell records once");
        Map.Detach(&first);
        Check(second.AttachCount == 2 && TaggedCellFixture::Roster().Count() == 2 && horizontal(0,0,5,{2,3}),
            "E12 repeated tag retirement leaves unrelated cell order and attachment counts intact");
        north.Attach_Tag(nullptr);
        remote.Attach_Tag(nullptr);
        for (int i = 0; i < 5; ++i) Map.Array[i] = original[i];
        TaggedCellFixture::Roster() = restore.native;
    }
    Check(TaggedCellFixture::Roster().Count() == nativeCount,
        "E12 cell signal fixtures preserve the surrounding scenario tag roster");
}
