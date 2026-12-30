// SPDX-License-Identifier: GPL-3.0-or-later
#include "zone_graph.h"
#include "subzone_routes.h"
#include <cstdio>
#include <stdexcept>
#include <random>
#if defined(_WIN64)
#include "ecs/parallel.h"
#endif

namespace {
using namespace YR::Navigation;
using Id=unsigned short;
void Require(bool ok) {
    if (!ok) throw std::runtime_error("unexpected component or route");
}
void Bridge() {
    Components graph;
    // Two land masses, with water under the only bridge, then a second bridge.
    std::vector<Link> base{{1,2},{2,3},{3,4},{4,5}};
    graph.Build(6,[](int i) { return i!=3; },base);
    Id labels[6]{};
    Require(graph.Publish({{2,4}},labels) && labels[1]==labels[5] && labels[3]==1);
    Require(!graph.Publish({{2,4}},labels));
    Require(graph.Publish({},labels) && labels[1]!=labels[5]);
    Require(graph.Publish({{2,4},{1,5}},labels) && labels[1]==labels[5]);
    graph.Publish({{1,5}},labels);
    Require(labels[1]==labels[5]);
    graph.Build(6,[](int) { return true; },base);
    Require(graph.Publish({},labels) && labels[1]==labels[5] && labels[3]==labels[1]);
    graph.Build(6,[](int i) { return i==3; },base);
    Require(graph.Publish({{2,4}},labels) && labels[1]==1 && labels[3]==2 && labels[0]==65535);
}
void Differential() {
    std::mt19937 random(382);
    Components graph;
    for (int trial=0;trial<200;++trial) {
        const int count=2+random()%95;
        std::vector<Link> base, bridges;
        std::vector<Id> result(count);
        std::vector<int> allowed(count);
        for (int i=1;i<count;++i) allowed[i]=int(random()%3)!=0;
        auto link=[&] { return Link{Id(random()%count),Id(random()%count)}; };
        for (int i=0;i<count;++i) base.push_back(link());
        graph.Build(count,[&](int i){return allowed[i];},base);
        for (int edit=0;edit<32;++edit) {
            if (bridges.empty() || random()%2) bridges.push_back(link());
            else bridges.erase(bridges.begin()+random()%bridges.size());
            graph.Publish(bridges,result.data());
            std::vector<Id> reference(count);
            for (int i=0;i<count;++i) reference[i]=!allowed[i];
            reference[0]=65535;
            Id next=2;
            for (Id i=1;i<count;++i) if (!reference[i]) {
                std::vector<Id> work{i};
                reference[i]=next;
                while (!work.empty()) {
                    Id v=work.back();
                    work.pop_back();
                    for (auto* edges : {&base,&bridges}) for(auto e : *edges) {
                        if (v!=e.a && v!=e.b) continue;
                        Id u=v==e.a ? e.b : e.a;
                        if (!reference[u]) { reference[u]=next; work.push_back(u); }
                    }
                }
                ++next;
            }
            Require(result==reference);
        }
    }
}
void ConnectionInputs() {
    std::vector<Link> current;
    const auto changed=[&](bool reuse,std::initializer_list<Link> values) {
        ConnectionPass incoming(current,reuse);
        for (auto link:values) incoming.Add(link);
        const bool dirty=incoming.Changed();
        Require(current==std::vector<Link>(values));
        return dirty;
    };
    Require(changed(false,{})); // first publication, even on an empty graph
    Require(!changed(true,{}));
    Require(changed(true,{{1,2},{3,4}}));
    Require(!changed(true,{{1,2},{3,4}}));
    Require(changed(true,{{3,4},{1,2}})); // same count, reversed
    Require(changed(true,{{3,4},{1,5}})); // replace just the final edge
    Require(changed(true,{{3,4}}));
    Require(changed(false,{{3,4}})); // same links, different terrain
    Require(changed(true,{}));
}

struct CheckLabels : PendingLabels {
    bool fail=false;
    unsigned requests=0;
    unsigned short* prepared=nullptr;
    unsigned short* Prepare(unsigned count) noexcept {
        ++requests;
        return prepared=fail ? nullptr : PendingLabels::Prepare(count);
    }
};

template<unsigned N>
struct LiveLabels {
    Id* entries[N]{};
    ~LiveLabels() { for (auto* entry:entries) delete[] entry; }
};

void PublicationLifetime() {
    Components movement[2];
    // Only ground movement is split at cell 3. Amphibious movement already
    // connects both shores and has no new label work after the first publish.
    const std::vector<Link> land{{1,2},{2,3},{3,4},{4,5}};
    movement[0].Build(6,[](int id) { return id!=3; },land);
    movement[1].Build(6,[](int) { return true; },land);
    CheckLabels pending[2];
    LiveLabels<2> data;
    auto& live=data.entries;
    LabelBatch<2> plan;
    pending[1].fail=true;
    bool refused=false;
    try { plan.Prepare(movement,pending,live,6,{}); }
    catch (const std::bad_alloc&) { refused=true; }
    Require(refused && !live[0] && !live[1]);
    pending[1].fail=false;
    plan.Prepare(movement,pending,live,6,{});
    Require(plan.Count()==2 && plan.Mode(0)==0 && plan.Mode(1)==1);
    plan.Compute(1,2);
    plan.Compute(0,1);
    Require(!live[0] && !live[1]);
    plan.Commit(movement,pending,live,6);
    Require(!plan.Count() && live[0][1]!=live[0][5] && live[1][1]==live[1][5]);
    auto* const initial=live[0];
    auto* const unchanged=live[1];
    const auto requests=pending[1].requests;
    pending[0].fail=true;
    plan.Prepare(movement,pending,live,6,{{2,4}});
    Require(plan.Count()==1 && plan.Mode(0)==0 && pending[1].requests==requests);
    plan.Compute(0,plan.Count());
    Require(live[0][1]!=live[0][5]); // the fallback cannot write on a worker
    plan.Commit(movement,pending,live,6);
    Require(live[0]==initial && live[0][1]==live[0][5] && live[1]==unchanged);
    pending[0].fail=false;
    const auto before=pending[0].requests;
    plan.Prepare(movement,pending,live,6,{{1,5}}); // different edges, same roots
    Require(!plan.Count() && pending[0].requests==before && pending[1].requests==requests);
    plan.Prepare(movement,pending,live,6,{});
    Require(plan.Count()==1);
    plan.Compute(0,1);
    Require(live[0]==initial && live[0][1]==live[0][5]);
    plan.Commit(movement,pending,live,6);
    Require(live[0]!=initial && live[0][1]!=live[0][5] && live[1]==unchanged);
}
void RebuildLifetime() {
    Components movement[2], serial[2];
    CheckLabels pending[2];
    LiveLabels<2> data;
    auto& live=data.entries;
    LabelBatch<2> plan;
    std::vector<Id> expected[2], small[2];
    Id* retained[2]{};
    const std::vector<Link> links{{2,4}};
    int count=0;
    auto publish=[&](const std::vector<Link>& input) {
        Id* previous[]{live[0],live[1]};
        std::vector<Id> before[2];
        bool changed[2]{};
        unsigned jobs=0;
        for (unsigned m=0;m<2;++m) {
            if (live[m]) before[m].assign(live[m],live[m]+count);
            changed[m]=serial[m].Publish(input,expected[m].data());
            jobs+=changed[m];
        }
        plan.Prepare(movement,pending,live,count,input);
        Require(plan.Count()==jobs);
        unsigned job=0;
        for (unsigned m=0;m<2;++m) if (changed[m]) {
            Require(plan.Mode(job++)==m && pending[m].prepared && pending[m].prepared!=live[m]);
        }
        // Finish in reverse order, including after a failed preparation. No
        // live pointer or label may change until the owner commits the batch.
        for (unsigned i=jobs;i;--i) plan.Compute(i-1,i);
        for (unsigned m=0;m<2;++m) {
            Require(live[m]==previous[m]);
            if (live[m]) Require(std::equal(before[m].begin(),before[m].end(),live[m]));
        }
        plan.Commit(movement,pending,live,count);
        Require(!plan.Count() && live[0]!=live[1]);
        for (unsigned m=0;m<2;++m) {
            Require(live[m] && std::equal(expected[m].begin(),expected[m].end(),live[m]));
            Require(live[m]==(changed[m] ? pending[m].prepared : previous[m]));
        }
    };
    for (unsigned rebuild=0;rebuild<4;++rebuild) {
        count=rebuild==1 ? 19 : 6;
        const bool changedRules=rebuild==3;
        // Model Zone_Reset's ownership boundary without constructing a map:
        // live arrays are released, while the derived graph and spare capacity
        // survive. The last rebuild keeps both count and connection stream.
        for (auto*& entry:live) { delete[] entry; entry=nullptr; }
        std::vector<Link> base;
        for (int id=1;id<count-1;++id) base.push_back({Id(id),Id(id+1)});
        for (unsigned m=0;m<2;++m) {
            auto allowed=[=](int id) { return id!=3 && (!changedRules || id!=(m ? 2 : 5)); };
            movement[m].Build(count,allowed,base);
            serial[m].Build(count,allowed,base);
            expected[m].resize(count);
        }
        if (rebuild==1) {
            // Mode 0 has already grown its spare when mode 1 refuses the
            // first publication. A retry must reuse that buffer and still
            // publish both modes; no component may commit the partial plan.
            pending[1].fail=true;
            bool refused=false;
            try { plan.Prepare(movement,pending,live,count,links); }
            catch (const std::bad_alloc&) { refused=true; }
            Require(refused && !live[0] && !live[1] && pending[0].prepared);
            auto* const prepared=pending[0].prepared;
            pending[1].fail=false;
            publish(links);
            Require(live[0]==prepared);
        } else {
            publish(links);
        }
        if (rebuild>=2) for (unsigned m=0;m<2;++m) Require(live[m]==retained[m]);
        if (!rebuild) for (unsigned m=0;m<2;++m) small[m]=expected[m];
        if (rebuild>=2) for (unsigned m=0;m<2;++m)
            Require((expected[m]==small[m])!=changedRules);
        const auto requests0=pending[0].requests, requests1=pending[1].requests;
        publish(links);
        Require(pending[0].requests==requests0 && pending[1].requests==requests1);
        // Retain a spare in each affected mode before the next size change.
        publish({});
        for (unsigned m=0;m<2;++m) retained[m]=live[m];
        publish(links);
    }
}
void MovementBatchDifferential() {
    constexpr unsigned movements=13;
    constexpr int count=65;
    Components serial[movements], batch[movements];
    std::vector<Link> base, links;
    std::vector<Id> expected[movements];
    PendingLabels pending[movements];
    int passability[count]{};
    for (int i=1;i<count;++i) passability[i]=i%3;
    for (int i=1;i<count-1;++i) base.push_back({Id(i),Id(i+1)});
    // Normal check stays portable; on x64 run twice with YR_X64_ECS_WORKERS
    // set before process startup (0 and 3) to exercise the shared dispatcher.
    auto dispatch=[](unsigned n,auto&& fn) {
#if defined(_WIN64)
        YR::ECS::ParallelFor(n,1,fn);
#else
        fn(0,n);
#endif
    };
    for (int rebuild=0;rebuild<2;++rebuild) {
        LiveLabels<movements> state;
        auto& live=state.entries;
        for (unsigned m=0;m<movements;++m) {
            expected[m].resize(count);
            serial[m].Build(count,[=,&passability](int id) noexcept {
                return (passability[id]+rebuild)%4 != int(m%4);
            },base);
            batch[m].PrepareBuild(count);
        }
        dispatch(movements,[&](unsigned begin,unsigned end) noexcept {
            for (unsigned m=begin;m<end;++m)
                batch[m].BuildPrepared(count,[=,&passability](int id) noexcept {
                    return (passability[id]+rebuild)%4 != int(m%4);
                },base);
        });
        for (int edit=0;edit<32;++edit) {
            if (edit%3==0) links.clear();
            else if (edit%3==1) links.push_back({Id(1+edit),Id(count-1-edit)});
            // Every third edit repeats unchanged inputs and must reuse output.
            LabelBatch<movements> plan;
            plan.Prepare(batch,pending,live,count,links);
            if (edit%3==2) Require(!plan.Count());
            if (plan.Count()) dispatch(plan.Count(),[&](unsigned begin,unsigned end) noexcept { plan.Compute(begin,end); });
            // Completing a task must never publish any part of its result.
            unsigned work=0;
            for (unsigned m=0;m<movements;++m) {
                if (edit) Require(std::equal(expected[m].begin(),expected[m].end(),live[m]));
                else Require(!live[m]);
                if (serial[m].Publish(links,expected[m].data())) {
                    Require(work<plan.Count() && plan.Mode(work)==m);
                    ++work;
                }
            }
            Require(work==plan.Count());
            plan.Commit(batch,pending,live,count);
            for (unsigned m=0;m<movements;++m)
                Require(live[m] && std::equal(expected[m].begin(),expected[m].end(),live[m]));
        }
    }
}
void Corridor() {
    struct Work {
        int HierSubzonePathCount[3]{4,2,1};
        Id HierSubzonePath[3][500]{{1,2,4,3},{2,7},{3}};
        int HierOnPath[3][16]{};
        int UniqueID=7;
    } work;
    Routes r;
    short from[]{1,2,3},to[]{3,7,3};
    const auto key=r.MakeKey(0,from,to);
    Require(!r.Read(key,work));
    r.Save(key,work);
    work.HierSubzonePath[0][1]=8;
    Require(r.Read(key,work) && work.HierOnPath[0][2]==7 && work.HierSubzonePath[0][1]==2);
    Require(!r.Read(r.MakeKey(1,from,to),work) && !r.Read(r.MakeKey(0,to,from),work));
    to[2]++;
    Require(!r.Read(r.MakeKey(0,from,to),work));
    r.Invalidate();
    Require(!r.Read(key,work));
    work.HierSubzonePathCount[0]=Routes::Limit;
    const auto large=r.MakeKey(0,from,to);
    r.Save(large,work);
    Require(!r.Read(large,work));
}
}
int main() {
    try {
        Bridge();
        Differential();
        ConnectionInputs();
        PublicationLifetime();
        RebuildLifetime();
        MovementBatchDifferential();
        Corridor();
        std::puts("PASS zone partition, bridge edits, 6400 graph comparisons, changed-only movement batches, rebuild lifetime, low-memory publication and corridor invalidation");
    } catch(const std::exception& error) {
        std::puts(error.what());
        return 1;
    }
}
