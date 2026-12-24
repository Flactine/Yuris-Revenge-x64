// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace S20=GameExtensions::Battle::Succession;
    struct Subject;
    struct Node { Subject* Unit; int* OriginalOwner; };
    struct Nodes {
        Node* rows[2];
        int Count() const { return 2; }
        Node* operator[](int i) { return rows[i]; }
    };
    struct Manager { Nodes ControlNodes; };
    struct Controller { Manager* CaptureManager; };
    struct Subject {
        int* OriginallyOwnedByHouse;
        Controller* MindControlledBy;
        int* GetOriginalOwner() { return OriginallyOwnedByHouse; }
    };
    int from=1,to=2,other=3;
    Manager manager{};
    Controller controller{&manager};
    Subject a{&from,&controller},b{&other,&controller};
    Node n{&a,&from},untouched{&b,&other};
    manager.ControlNodes={{&n,&untouched}};
    CHECK(S20::Original(a,&from,(int*)nullptr)==&from && n.OriginalOwner==&from);
    CHECK(S20::Original(a,&from,&to)==&to && a.OriginallyOwnedByHouse==&to);
    CHECK(n.OriginalOwner==&to && untouched.OriginalOwner==&other);
    CHECK(S20::Original(b,&from,&to)==&other);
    manager.ControlNodes.rows[0]=nullptr;
    CHECK(!S20::Original(a,&from,&to));
    b.MindControlledBy=nullptr;
    CHECK(S20::Original(b,&other,&to)==&to);
}
