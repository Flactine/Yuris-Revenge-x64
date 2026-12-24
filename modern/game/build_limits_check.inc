// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/build_limits.h"

struct GroupFixture {
    // Use a tracked product without a locomotor, as in the native production fixture.
    struct Product final : TechnoClass {
        const TechnoTypeClass* type;
        Product(const TechnoTypeClass* t,HouseClass* h):TechnoClass(h),type(t) { h->Tracking_Add(this); }
        ~Product() override { if (CountedAsOwned && House) House->Tracking_Remove(this); }
        HRESULT STDMETHODCALLTYPE GetClassID(CLSID*) override { return E_NOTIMPL; }
        RTTIType Fetch_RTTI() const override { return RTTI_UNIT; }
        int Fetch_Object_Size() const override { return sizeof(*this); }
        ObjectTypeClass const* Class_Of() const override { return type; }
        void Death_Announcement(TechnoClass const*) const override {}
        bool ForceCreate(Coord&, unsigned) override { return false; }
    };
    struct Order final : UnitTypeClass {
        BuildingClass* producer{};
        BuildingClass* Who_Can_Build_Me(bool,bool,bool,HouseClass*) const override { return producer; }
        explicit Order(const char* name):UnitTypeClass(name) { Cost=100; }
        ObjectClass* Create_One_Of(HouseClass* h) const override { return new Product(this,h); }
    };
    Order a{"LRFSV"}, b{"LRFSV2"}, c{"LRFSVUP"}, d{"LRFSVUP2"};
    UnitTypeClass mobile{"SOVMF"}, marv{"MARV"}, clone{"MARVX"}, invalid{"P6INVALID"};
    BuildingTypeClass site{"CAWEAP"};

    GroupFixture(CCINIClass& rules, CCINIClass& map)
    {
        mobile.DeploysInto=&site;
        site.UndeploysInto=&mobile;
        rules.Put_String("General","BuildLimitGroup.NotBuildableIfQueueMatch","yes");
        auto define=[&](TechnoTypeClass& t,const char* members,const char* nums) {
            t.BuildLimit=INT_MAX;
            rules.Put_String(t.Name(),"BuildLimitGroup.Types",members);
            rules.Put_String(t.Name(),"BuildLimitGroup.Nums",nums);
        };
        for (auto* t:{&a,&b,&c,&d}) define(*t,"LRFSV, lrFSV2,LRFSVUP,LRFSVUP2","9");
        map.Put_String("LRFSVUP","BuildLimitGroup.NotBuildableIfQueueMatch","no");
        define(mobile,"SOVMF,CAWEAP","1");
        define(site,"SOVMF","1");
        map.Put_String("SOVMF","BuildLimitGroup.Nums","2");
        define(marv,"MARV,MARVX","1");
        define(clone,"MARV,MARVX","1");
        rules.Put_String("MARV","BuildLimitGroup.ExtraLimit.Types","CAWEAP");
        rules.Put_String("MARV","BuildLimitGroup.ExtraLimit.Nums","1");
        rules.Put_String("MARV","BuildLimitGroup.ExtraLimit.MaxCount","1");
        define(invalid,"MARV,BAD_REFERENCE","0");
    }

    void Pair(HouseClass& h,bool full)
    {
        using GameExtensions::BuildLimits::Blocked;
        h.BQuantity.Increment(site.HeapID);
        Verify(Blocked(h,mobile,true)==full && Blocked(h,site,false),
            "explicit and implicit deployment pairs count one building exactly once");
        h.BQuantity.Decrement(site.HeapID);
    }

    void Check(HouseClass& h)
    {
        using GameExtensions::BuildLimits::Blocked;
        Pair(h,false);
        h.UQuantity.Increment(clone.HeapID);
        Verify(Blocked(h,marv,false) && !Blocked(h,invalid,true),"cross-type limit and unknown ID fallback");
        h.BQuantity.Increment(site.HeapID);
        Verify(!Blocked(h,marv,false) && Blocked(h,clone,false),"owned provider expands only configured product");
        h.BQuantity.Decrement(site.HeapID);
        h.UQuantity.Decrement(clone.HeapID);
        for (int i=0;i<7;++i) h.UQuantity.Increment(c.HeapID);
        const auto prior=Rule->MaximumQueuedObjects;
        Rule->MaximumQueuedObjects=10;
        FactoryClass factory;
        auto* prev=h.Fetch_Factory(RTTI_UNITTYPE,false,0);
        h.Set_Factory(&factory,RTTI_UNITTYPE,false,0);
        Verify(factory.Set(a,h,false) && !h.FUN_0050B370(&b),"current product consumes one shared slot");
        Verify(factory.Set(b,h,false) && h.FUN_0050B370(&d) && !Blocked(h,b,false),
            "ninth slot reserved in queue without blocking promotion");
        Verify(!h.FUN_0050B370(&c),"map can opt one product out of the default queue rule");
        auto* paid=factory.Get_Object();
        GameExtensions::BuildLimits::Reconcile(h);
        Verify(factory.Total(&b)==1,"exact shared cap preserves the waiting order");
        h.UQuantity.Increment(d.HeapID);
        GameExtensions::BuildLimits::Reconcile(h);
        Verify(!factory.Total(&b) && factory.Get_Object()==paid,"ownership change trims only the excess backlog");
        h.UQuantity.Decrement(d.HeapID);
        Verify(factory.Set(b,h,false),"restored capacity accepts a new reservation");
        Verify(factory.Remove_From_Queue(&b) && !h.FUN_0050B370(&d),"cancellation frees shared slot");
        h.UQuantity.Increment(d.HeapID);
        Verify(h.Can_Build(&b,true,false)==-1 && Blocked(h,b,false),"native build eligibility at shared cap");
        Verify(h.FUN_0050B370(&c),"queue opt-out still respects the ownership limit");
        Verify(!factory.Set(b,h,false),"factory refuses an additional order at capacity");
        h.UQuantity.Decrement(d.HeapID);
        BuildingClass producer;
        b.producer=&producer;
        Verify(factory.Set(b,h,false) && factory.Abandon(),"pending order survives cancellation of current item");
        h.UQuantity.Increment(d.HeapID);
        factory.Resume_Queue();
        Verify(factory.Get_Object() && factory.Get_Object()->TClass==&b && factory.Total(&b)==1 &&
            factory.Is_Building() && h.FUN_0050B370(&b),"native queue promotes its own ninth reservation");
        Verify(factory.Suspend(true) && h.Begin_Production(RTTI_UNITTYPE,b.HeapID,false,false)==PROD_OK &&
            factory.Is_Building() && factory.Total(&b)==1,"resume at capacity without duplicate reservation");
        Verify(h.Begin_Production(RTTI_UNITTYPE,b.HeapID,false,false)==PROD_CANT &&
            factory.Total(&b)==1,"new order rejected while the ninth item runs");
        factory.Abandon();
        h.UQuantity.Decrement(d.HeapID);
        b.producer=nullptr;
        h.Set_Factory(prev,RTTI_UNITTYPE,false,0);
        Rule->MaximumQueuedObjects=prior;
        for (int i=0;i<7;++i) h.UQuantity.Decrement(c.HeapID);
    }
};
