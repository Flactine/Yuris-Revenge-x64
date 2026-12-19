// SPDX-License-Identifier: GPL-3.0-or-later
static void HiddenDeliveryChecks()
{
    struct Value { double value{}; unsigned frame{}; int extra{}; };
    struct Entries : std::map<std::string,Value> {
        int failAt=-1,calls=0;
        auto try_emplace(const char* key) {
            if (calls++==failAt) throw std::bad_alloc();
            return std::map<std::string,Value>::try_emplace(key);
        }
    };
    struct Grid { int generated{},drain{}; };
    struct Ledger {
        Entries entries;
        std::unique_ptr<std::vector<int>> hiddenTypes;
        std::unique_ptr<GameExtensions::HiddenDelivery::Order> hiddenOrder;
        std::unique_ptr<Grid> grid;
        bool failPower=false;
        Grid& power() {
            if (failPower) throw std::bad_alloc();
            if (!grid) grid=std::make_unique<Grid>();
            return *grid;
        }
    };
    using GameExtensions::HiddenDelivery::Grant;
    for (int node=0;node<3;++node) {
        Ledger book;
        book.entries.failAt=node;
        Check(!Grant(book,7,9,100,40) && book.entries.empty() &&
            book.hiddenTypes->empty() && !book.hiddenOrder->size && !book.grid->generated && !book.grid->drain,
            "hidden grant failure leaves no count, provider or power contribution");
        book.entries.failAt=-1;
        Check(Grant(book,7,9,100,40) && book.entries.at("$Virtual:7").extra==1 &&
            book.entries.at("$Limbo:7:9").extra==1 && book.hiddenTypes->size()==1 &&
            book.grid->generated==100 && book.grid->drain==40 && book.hiddenOrder->First(9)->count==1,
            "hidden grant retry publishes exactly one building");
        Check(Grant(book,7,10,100,40) && book.entries.at("$Virtual:7").extra==2 &&
            book.entries.at("$Limbo:7:9").extra==1 && book.entries.at("$Limbo:7:10").extra==1 &&
            book.hiddenTypes->size()==1 && book.grid->generated==200,
            "hidden groups share one provider index without losing independent counts");
        book.entries.at("$Virtual:7").extra=INT_MAX;
        Check(!Grant(book,7,11,100,40) && !book.entries.contains("$Limbo:7:11") &&
            book.grid->generated==200 && book.hiddenTypes->size()==1,
            "count exhaustion rejects hidden grants without adding a phantom group");
    }
    Ledger powerless;
    Check(Grant(powerless,2,0,0,0) && !powerless.grid &&
        !powerless.entries.contains("$HiddenGrid"), "unpowered markers do not allocate a grid");
    powerless.failPower=true;
    Check(!Grant(powerless,3,0,100,40) && powerless.hiddenTypes->size()==1 &&
        !powerless.entries.contains("$Virtual:3"), "failed grid preparation never publishes another provider");
    powerless.failPower=false;
    Check(Grant(powerless,3,0,INT_MAX,INT_MAX) && Grant(powerless,3,0,100,40) &&
        powerless.grid->generated==INT_MAX && powerless.grid->drain==INT_MAX &&
        powerless.entries.at("$HiddenGrid").value==double(INT_MAX),
        "hidden power preserves saturating arithmetic on repeated grants");
    powerless.entries.failAt=powerless.entries.calls+1;
    Check(!Grant(powerless,4,0,1,1) && !powerless.entries.contains("$Virtual:4") &&
        powerless.hiddenOrder->First(0)->type==2 && powerless.hiddenOrder->size==2 &&
        powerless.entries.at("$Virtual:3").extra==2,
        "failed later grant preserves existing FIFO and counts without adding a phantom run");
    powerless.entries.failAt=-1;
    Check(Grant(powerless,4,0,0,0) && powerless.hiddenOrder->size==3 &&
        powerless.entries.at("$Virtual:4").extra==1, "retry after populated-ledger failure appends exactly once");
    GameExtensions::HiddenDelivery::Production support;
    support.Change(RTTI_UNITTYPE,false,false,2);
    support.Change(RTTI_UNITTYPE,true,false,3);
    Check(support.Count(RTTI_UNIT,false)==2 && support.Count(RTTI_UNIT,true)==3 &&
        !support.Plans(RTTI_INFANTRYTYPE,false), "hidden production keeps land and naval lanes independent");
    support.Change(RTTI_NONE,false,true,1);
    Check(support.Plans(RTTI_INFANTRYTYPE,false), "all-plans hidden buildings supply native country qualifications");
    support.Change(RTTI_NONE,false,true,-1);
    support.Change(RTTI_UNITTYPE,false,false,-2);
    Check(!support.Count(RTTI_UNIT,false) && !support.Plans(RTTI_INFANTRYTYPE,false) &&
        support.Count(RTTI_UNIT,true)==3, "revocation removes only the granted lane and plans");
    support.Change(RTTI_UNITTYPE,true,false,INT_MAX);
    Check(support.Count(RTTI_UNIT,true)==INT_MAX, "hidden production query saturates without wrapping");
    support.Change(RTTI_UNITTYPE,true,false,-INT_MAX);
    Check(support.Count(RTTI_UNIT,true)==3, "saturated production cache retains exact removal counts");
    support.Change(RTTI_NONE,false,false,INT_MAX,true);
    support.Change(RTTI_NONE,false,false,2,true);
    Check(support.Purifiers(3)==INT_MAX && !support.Count(RTTI_INFANTRY,false),
        "hidden purifier bonuses saturate without opening a factory lane");
    support.Change(RTTI_NONE,false,false,-INT_MAX,true);
    Check(support.Purifiers(3)==5, "purifier removal retains contributions beyond the displayed integer cap");
    support.Change(RTTI_NONE,false,false,-2,true);
    Check(support.Purifiers(3)==3, "last hidden purifier removal preserves deployed purifiers");
    GameExtensions::HiddenDelivery::Order order;
    Check(order.Add(8,3) && order.Add(2,3) && order.Add(8,3) && order.Add(2,4) &&
        order.First(3)->type==8 && order.First(4)->type==2 && order.size==4,
        "group FIFO follows delivery order rather than numeric type order");
    Check(order.Remove(8,3,1)==1 && order.First(3)->type==2 && order.Remove(8,3,INT_MAX)==1 &&
        order.Remove(8,3,1)==0 && order.Remove(2,3,INT_MAX)==1 && !order.First(3) && order.First(4),
        "typed FIFO removal preserves other types and groups without duplicate destruction");
    Check(order.Remove(2,4,0)==0 && order.Remove(2,4,-1)==0 && order.Remove(2,9,1)==0 &&
        order.Remove(2,4,INT_MAX)==1 && !order.size && order.groups.empty(),
        "order rejects nonpositive removal and releases empty groups");
    Check(order.Add(1,0,INT_MAX) && !order.Add(1,0) && order.First(0)->count==INT_MAX,
        "run count overflow cannot publish another delivery");
}

static void HiddenNativeDeliveryChecks()
{
    using namespace GameExtensions::Counters;
    HouseTypeClass home("HIDDENHOME");
    BuildingTypeClass factory("HIDDENFACTORY");
    UnitTypeClass product("HIDDENPRODUCT");
    HouseClass owner(&home),restored(&home);
    factory.ToBuild=RTTI_UNITTYPE;
    factory.Naval=false;
    factory.Power=100;
    factory.Drain=40;
    struct Record { char key[64]; YR_CounterValueV1 value; };
    Record records[4]{};
    sprintf_s(records[0].key,"$HiddenGrid"); records[0].value={300.,0,120};
    sprintf_s(records[1].key,"$Limbo:%d:3",int(factory.HeapID)); records[1].value.extra=2;
    sprintf_s(records[2].key,"$Limbo:%d:4",int(factory.HeapID)); records[2].value.extra=1;
    sprintf_s(records[3].key,"$Virtual:%d",int(factory.HeapID)); records[3].value.extra=3;
    IStream* stream=nullptr;
    Check(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)), "create hidden ledger fixture stream");
    if (!stream) return;
    using GameExtensions::HiddenDelivery::DeliveryRun;
    const DeliveryRun runs[]={{int(factory.HeapID),3,2},{int(factory.HeapID),4,1}};
    const uint32_t runCount=2;
    const uint32_t count=0x40000004u;
    ULONG written{};
    Check(SUCCEEDED(stream->Write(&count,sizeof(count),&written)) && written==sizeof(count) &&
        SUCCEEDED(stream->Write(records,sizeof(records),&written)) && written==sizeof(records) &&
        SUCCEEDED(stream->Write(&runCount,sizeof(runCount),&written)) &&
        SUCCEEDED(stream->Write(runs,sizeof(runs),&written)), "write hidden ledger fixture");
    LARGE_INTEGER start{};
    stream->Seek(start,STREAM_SEEK_SET,nullptr);
    Check(SUCCEEDED(Load(stream,owner.CounterData)), "restore hidden ledger and derived production index");
    RebuildVirtualProduction(owner);
    RebuildVirtualProduction(owner);
    factory.BuildLimit=3;
    Check(VirtualLimitReached(owner,factory)==GameExtensions::RulesActive(),
        "positive live limit includes active hidden deliveries");
    factory.BuildLimit=-1;
    Check(!VirtualLimitReached(owner,factory),"permanent limits do not block protocol grants");
    Check(VirtualFactoryCount(owner,RTTI_UNITTYPE,false)==(GameExtensions::RulesActive()?3:0),
        "restored factory cache respects active rules without publishing a producer address");
    Check(!owner.FUN_00500910(RTTI_UNITTYPE,false) && !owner.FUN_00500910(RTTI_BUILDINGTYPE,false) &&
        !YR::Common::Production::FindProducer(owner,product,YR::Common::Production::FactoryUse::Sidebar).Site,
        "hidden-only factories create neither a native base nor a map exit");
    product.BuildTime.Cost=1000;
    product.BuildTime.Speed=1.;
    product.BuildTime.MultipleFactory=.5;
    product.BuildTimeMultiplier=1.;
    const int ticks=product.Build_Time_For(owner,false);
    Check(ticks>0 && product.Build_Time_For(owner,true)==ticks,
        "hidden factories alone do not activate a production lane");
    owner.UnitFactories=1;
    const int accelerated=GameExtensions::RulesActive() ? ticks/2/2/2 : ticks;
    Check(product.Build_Time_For(owner,true)==accelerated,
        "hidden factory count feeds the deployed lane's native rounded production bonus");
    owner.UnitFactories=0;
    Check(RevokeVirtual(owner,factory.HeapID,3,1)==1 && RevokeVirtual(owner,factory.HeapID,9,1)==0,
        "native hidden revocation respects group identity");
    stream->Seek(start,STREAM_SEEK_SET,nullptr);
    Check(SUCCEEDED(Save(stream,owner.CounterData)), "save partially revoked hidden delivery");
    stream->Seek(start,STREAM_SEEK_SET,nullptr);
    Check(SUCCEEDED(Load(stream,restored.CounterData)), "read partially revoked hidden ledger");
    RebuildVirtualProduction(restored);
    Check(RevokeVirtual(restored,factory.HeapID,3,INT_MAX)==1 &&
        RevokeVirtual(restored,factory.HeapID,4,INT_MAX)==1 &&
        RevokeVirtual(restored,factory.HeapID,4,1)==0,
        "round-trip preserves remaining groups and repeated destruction is a no-op");
    Check(!VirtualFactoryCount(restored,RTTI_UNITTYPE,false), "last hidden revocation removes production support");
    stream->Seek(start,STREAM_SEEK_SET,nullptr);
    Check(SUCCEEDED(Save(stream,restored.CounterData)), "save fully revoked hidden ledger");
    stream->Seek(start,STREAM_SEEK_SET,nullptr);
    uint32_t remaining{};
    Record emptyGrid{};
    Check(stream->Read(&remaining,sizeof(remaining),&written)==S_OK && remaining==1 &&
        stream->Read(&emptyGrid,sizeof(emptyGrid),&written)==S_OK && !strcmp(emptyGrid.key,"$HiddenGrid") &&
        !emptyGrid.value.value && !emptyGrid.value.extra, "last revocation clears power and all hidden group records");
    owner.IsDefeated=true;
    Check(!VirtualFactoryCount(owner,RTTI_UNITTYPE,false) && !VirtualCount(owner,factory.HeapID),
        "defeated owners cannot retain hidden production or prerequisites");
    stream->Seek(start,STREAM_SEEK_END,nullptr);
    Check(FAILED(Load(stream,owner.CounterData)) && !owner.CounterData,
        "failed hidden ledger load releases its previous derived production index");
    records[1].value.extra=4;
    stream->Seek(start,STREAM_SEEK_SET,nullptr);
    Check(SUCCEEDED(stream->Write(&count,sizeof(count),&written)) &&
        SUCCEEDED(stream->Write(records,sizeof(records),&written)), "write inconsistent hidden group fixture");
    stream->Seek(start,STREAM_SEEK_SET,nullptr);
    Check(FAILED(Load(stream,owner.CounterData)) &&
        !owner.CounterData, "inconsistent groups cannot restore a phantom factory cache");

    BuildingTypeClass otherFactory("HIDDENOTHER");
    otherFactory.ToBuild=RTTI_INFANTRYTYPE;
    otherFactory.Power=7;
    otherFactory.Drain=3;
    const int a=factory.HeapID,b=otherFactory.HeapID;
    Record mixed[6]{};
    strcpy_s(mixed[0].key,"$HiddenGrid"); mixed[0].value={214.,0,86};
    sprintf_s(mixed[1].key,"$Limbo:%d:3",a); mixed[1].value.extra=2;
    sprintf_s(mixed[2].key,"$Limbo:%d:3",b); mixed[2].value.extra=1;
    sprintf_s(mixed[3].key,"$Limbo:%d:4",b); mixed[3].value.extra=1;
    sprintf_s(mixed[4].key,"$Virtual:%d",a); mixed[4].value.extra=2;
    sprintf_s(mixed[5].key,"$Virtual:%d",b); mixed[5].value.extra=2;
    std::sort(std::begin(mixed),std::end(mixed),[](const Record& x,const Record& y){return strcmp(x.key,y.key)<0;});
    DeliveryRun delivered[]={{a,3,1},{b,3,1},{a,3,1},{b,4,1}};
    const auto fixture=[&](uint32_t descriptor,uint32_t total,ULONG bytes) {
        ULARGE_INTEGER empty{};
        return stream->SetSize(empty)==S_OK && stream->Seek(start,STREAM_SEEK_SET,nullptr)==S_OK &&
            stream->Write(&descriptor,sizeof(descriptor),&written)==S_OK &&
            stream->Write(mixed,sizeof(mixed),&written)==S_OK &&
            stream->Write(&total,sizeof(total),&written)==S_OK &&
            stream->Write(delivered,bytes,&written)==S_OK && written==bytes &&
            stream->Seek(start,STREAM_SEEK_SET,nullptr)==S_OK;
    };
    owner.IsDefeated=false;
    Check(fixture(0x40000006u,4,sizeof(delivered)) && SUCCEEDED(Load(stream,owner.CounterData)),
        "restore interleaved hidden types in actual delivery order");
    RebuildVirtualProduction(owner);
    Check(!RevokeVirtualGroup(owner,-1,1) && !RevokeVirtualGroup(owner,3,0) &&
        !RevokeVirtualGroup(owner,3,-1) && !RevokeVirtualGroup(owner,99,INT_MAX) &&
        RevokeVirtualGroup(owner,3,1)==1, "group revocation validates input and removes the oldest delivery");
    stream->Seek(start,STREAM_SEEK_SET,nullptr);
    Check(SUCCEEDED(Save(stream,owner.CounterData)) && stream->Seek(start,STREAM_SEEK_SET,nullptr)==S_OK &&
        SUCCEEDED(Load(stream,restored.CounterData)), "partially consumed cross-type order survives save and load");
    RebuildVirtualProduction(restored);
    Check(RevokeVirtualGroup(restored,3,1)==1 && !RevokeVirtual(restored,b,3,1) &&
        RevokeVirtual(restored,a,3,INT_MAX)==1 && !RevokeVirtualGroup(restored,3,INT_MAX) &&
        RevokeVirtualGroup(restored,4,INT_MAX)==1 && !RevokeVirtualGroup(restored,4,1),
        "group and typed revocations share one FIFO with no repeated or cross-group removal");
    Check(!VirtualFactoryCount(restored,RTTI_UNITTYPE,false) &&
        !VirtualFactoryCount(restored,RTTI_INFANTRYTYPE,false), "mixed revocation clears both production caches");
    stream->Seek(start,STREAM_SEEK_SET,nullptr);
    Check(SUCCEEDED(Save(stream,restored.CounterData)) && stream->Seek(start,STREAM_SEEK_SET,nullptr)==S_OK &&
        stream->Read(&remaining,sizeof(remaining),&written)==S_OK && remaining==1 &&
        stream->Read(&emptyGrid,sizeof(emptyGrid),&written)==S_OK && !strcmp(emptyGrid.key,"$HiddenGrid") &&
        !emptyGrid.value.value && !emptyGrid.value.extra, "group destruction removes power and persisted order with the last delivery");
    Check(fixture(0x40000006u,4,sizeof(delivered)) && SUCCEEDED(Load(stream,restored.CounterData)) &&
        RevokeVirtual(restored,a,3,1)==1 && RevokeVirtualGroup(restored,3,1)==1 &&
        !RevokeVirtual(restored,b,3,1) && RevokeVirtualGroup(restored,3,INT_MAX)==1 &&
        RevokeVirtualGroup(restored,4,INT_MAX)==1,
        "typed removal before group removal preserves the interleaved survivor order");
    Check(fixture(0x40000006u,4,sizeof(delivered)) && SUCCEEDED(Load(stream,restored.CounterData)) &&
        RevokeVirtualGroup(restored,3,INT_MAX)==3 && !RevokeVirtualGroup(restored,3,1) &&
        RevokeVirtualGroup(restored,4,INT_MAX)==1, "one group call consumes all cross-type runs but not another group");
    Check(fixture(0x40000006u,4,sizeof(delivered)) && SUCCEEDED(Load(stream,owner.CounterData)),
        "prepare existing ledger for failed ordered load cleanup");
    Check(fixture(6,4,sizeof(delivered)) && FAILED(Load(stream,owner.CounterData)) && !owner.CounterData,
        "missing delivery order is rejected rather than invented from sorted type counts");
    delivered[0].count=2;
    Check(fixture(0x40000006u,4,sizeof(delivered)) && FAILED(Load(stream,owner.CounterData)) && !owner.CounterData,
        "duplicate or excess deliveries cannot inflate an ordered ledger");
    delivered[0].count=1;
    delivered[1].group=9;
    Check(fixture(0x40000006u,4,sizeof(delivered)) && FAILED(Load(stream,owner.CounterData)) && !owner.CounterData,
        "delivery group mismatch fails without retaining derived state");
    delivered[1].group=3;
    delivered[0].count=0;
    Check(fixture(0x40000006u,4,sizeof(delivered)) && FAILED(Load(stream,owner.CounterData)) && !owner.CounterData,
        "empty delivery runs are invalid");
    delivered[0].count=1;
    Check(fixture(0x40000006u,4,sizeof(delivered)-1) && FAILED(Load(stream,owner.CounterData)) && !owner.CounterData,
        "truncated delivery order releases the temporary ledger");
    Check(fixture(0x40000006u,65537,sizeof(delivered)) && FAILED(Load(stream,owner.CounterData)) && !owner.CounterData,
        "oversized delivery order is rejected before allocation");
    Check(fixture(0x40000006u,3,sizeof(delivered)) && FAILED(Load(stream,owner.CounterData)) && !owner.CounterData,
        "missing delivery runs cannot leave unmatched group counts");
    stream->Release();
}
