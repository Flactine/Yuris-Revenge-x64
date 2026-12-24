// SPDX-License-Identifier: GPL-3.0-or-later
// Public ABI only. Synthetic rules are intentionally confined to B1 types.
static const YR_ObservationPlansV1 observations=[] {
    YR_ObservationPlansV1 p{};
    auto& api=p.base.base;
    api.struct_size=sizeof(p);
    api.index=[](const char* name) {
        return !std::strcmp(name,"B1_FREEZE") ? 0 : !std::strcmp(name,"B1_DENY") ? 1 :
            !std::strcmp(name,"B1_TRAIN") ? 2 : !std::strcmp(name,"B1_FIRST") ? 3 :
            !std::strcmp(name,"B1_SECOND") ? 4 : -1;
    };
    api.rule=[](uint32_t id)->const YR_ObservationRuleV1* {
        static const auto frozen=[] {
            YR_ObservationRuleV1 r{};
            r.struct_size=sizeof(r);
            r.name="B1_FREEZE";
            r.duration=30;
            r.limit=3;
            r.freeze=1;
            r.xp.gain=r.xp.kill=1;
            return r;
        }();
        static const auto deny=[] { auto r=frozen; r.name="B1_DENY"; return r; }();
        static const auto train=[] {
            auto r=frozen;
            r.name="B1_TRAIN";
            r.freeze=0;
            r.max_rank=2;
            r.grant=0.125;
            r.period=20;
            return r;
        }();
        static const YR_ObservationWeaponV1 a{0,"B1_GUN_A",nullptr},b{0,"B1_GUN_B",nullptr};
        static const auto mount=[] {
            YR_MountV1 m{};
            m.weapon[0]="B1_GUN_A";
            m.interval=4;
            return m;
        }();
        static const auto first=[] {
            auto r=frozen;
            r.name="B1_FIRST";
            r.freeze=0;
            r.replacements=&a;
            r.replacement_count=1;
            r.evasion=r.attempts=1;
            r.mount=&mount;
            return r;
        }();
        static const auto second=[] {
            auto r=first;
            r.name="B1_SECOND";
            r.replacements=&b;
            r.mount=nullptr;
            return r;
        }();
        return id==0 ? &frozen : id==1 ? &deny : id==2 ? &train : id==3 ? &first : id==4 ? &second : nullptr;
    };
    api.source=[](const char* name,int warhead)->const YR_ObservationSourceV1* {
        static const uint32_t ids[]={0};
        static const YR_LowHealthV1 low{"B1_GAIN",10,1,1};
        static const auto passenger=[] {
            YR_ObservationSourceV1 s{sizeof(s)};
            s.passenger={1,ids};
            return s;
        }();
        static const auto owner=[] {
            YR_ObservationSourceV1 s{sizeof(s)};
            s.low_count=1;
            s.low=&low;
            return s;
        }();
        static const auto spin=[] {
            YR_ObservationSourceV1 s{sizeof(s)};
            s.lift={3,40,0,1,0,1};
            return s;
        }();
        if (warhead) return !std::strcmp(name,"B1_LIFT") ? &spin : nullptr;
        return !std::strcmp(name,"B1_PASS") ? &passenger :
            !std::strcmp(name,"B1_OWNER") ? &owner : nullptr;
    };
    api.advance=[](const YR_GrowthInputV1* in,const YR_ObservationXPV1*) {
        return in->progress+in->amount;
    };
    api.has_passengers=[] { return 1; };
    api.has_flares=[] { return 0; };
    p.attach=[](const char* effect,const char* type,int source,int,int,int) {
        if (!std::strcmp(effect,"B1_DENY") || (source>0 && type && !std::strcmp(type,"B1_DENY_BUS"))) return 0;
        return 1;
    };
    p.priority=[](const char*,uint32_t id){return 100u-id;};
    p.below=[](const YR_LowHealthV1*,int hp,int max,uint32_t){ return int(hp<=max/2); };
    p.training=[](const char*,int layers,double,double* grant,int* period){
        *grant=0.25*layers;
        *period=2;
        return 1;
    };
    p.mount_rank=[](const char*,int,int,uint32_t) {
        ++timingCalls[150];
        return -1;
    };
    p.replace=[](const char*,int,int,int,int,int64_t,int64_t,uint64_t,uint64_t) {
        ++timingCalls[151];
        return 0;
    };
    p.evasion=[](const char* name,int,int,double* chance,int* delay) {
        ++timingCalls[!std::strcmp(name,"B1_SECOND") ? 152 : 153];
        *chance=1.;
        *delay=1;
        return 1;
    };
    p.lift=[](const char*,uint32_t age,int base,int,uint32_t,int* height,uint32_t* phase,int* pulse) {
        ++timingCalls[154];
        *height=base+70+int(age);
        *phase=1024;
        *pulse=0;
        return 1;
    };
    return p;
}();
