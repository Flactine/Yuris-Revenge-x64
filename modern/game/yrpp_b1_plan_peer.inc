// SPDX-License-Identifier: GPL-3.0-or-later
// Deliberately different keys and decisions from the legacy provider.
static const PH_TypePlanRulesV1 typePlans=[] {
    PH_TypePlanRulesV1 p{};
    p.base.base.struct_size=sizeof(p);
    p.base.base.semantics=1;
    p.base.base.configure_type=[](const YR_SidebarConfigV2*,int32_t,const char*) { return 0u; };
    p.type_plan=[](const YR_BindSourceV1* src,const char* name,int kind,uint32_t facts,PH_TypePlanV1* out) {
        if (out->struct_size<sizeof(*out) || std::strncmp(name,"B1_",3)) return 0;
        if (src->number(src->context,YR_RULE_VALUE,"General","RetireProbe",YR_INTEGER,0)) return 0;
        out->present=PH_PLAN_SHARE|PH_PLAN_OWNER|PH_PLAN_PROTECTION|PH_PLAN_ORE;
        out->shared=out->sync_owner=out->keep_force=out->empty_hold=1;
        out->group=src->number(src->context,YR_RULE_VALUE,name,"ProbeGroup",YR_INTEGER,-1);
        if (facts&PH_FACT_GATTLING) {
            out->present|=PH_PLAN_DECAY;
            out->decay_key=7;
        }
        if (kind==YR_TECHNO_UNIT) {
            out->present|=PH_PLAN_DUMP|PH_PLAN_SPIN|PH_PLAN_AMMO|PH_PLAN_TARGET;
            const auto limit=src->real(src->context,"General","ProbeDump",0);
            out->dump_limit=float(src->real(src->context,name,"ProbeDump",limit));
            out->spin=0.25f;
            out->auto_min=2;
            out->auto_max=4;
            out->unlock_min=1;
            out->unlock_max=5;
            out->delta=-3;
            out->keep_target=1;
            out->weapon=2;
            out->distance=768;
            if (facts&PH_FACT_SIMPLE) {
                out->present|=PH_PLAN_LAND;
                out->custom_land=out->check_path=out->block_buildings=1;
                out->blocked_land=2;
            }
        } else if (kind==YR_TECHNO_INFANTRY) {
            out->present|=PH_PLAN_PRONE|PH_PLAN_AUTO;
            out->auto_deploy=1;
            out->prone=(facts&PH_FACT_CRAWLS) ? 0.5 : 0.25;
        } else if (kind==YR_TECHNO_AIRCRAFT) {
            out->present|=PH_PLAN_DROP;
            out->drop=19;
            out->drop_end=-1;
        }
        if (!std::strcmp(name,"B1_SHORT")) out->struct_size=sizeof(*out)-1; // below the base, even if an optional tail fits
        return std::strcmp(name,"B1_FAIL") ? 1 : -1;
    };
    p.share=[](int a,int b) { return int(a!=b); };
    p.decay=[](int key,int ammo,int,int* rate) { *rate=key; return int(ammo==3); };
    p.research=[](const YR_BindSourceV1*,const char* name,int* out) {
        *out=PH_RESEARCH_HOUSE;
        return int(!std::strcmp(name,"B1_WARHEAD"));
    };
    p.display=[](const YR_BindSourceV1*,PH_DisplayPlanV1* out) {
        out->flash_frames=13;
        out->enhancer_preview=1;
        return 1;
    };
    p.stop_planning=[](const YR_BindSourceV1*,int* stop) { *stop=0; return 1; };
    p.layer=[](const PH_LayerInputV1* in,int* out) {
        const auto key=in->operation==PH_LAYER_ROTATION ? "RotateProbe" :
            in->operation==PH_LAYER_SIGHT ? "SightProbe" :
            in->operation==PH_LAYER_TRAFFIC ? "TrafficProbe" : "UpdateProbe";
        *out=in->read(in->context,"General",key,-1000,0);
        return int(*out!=-1000);
    };
    return p;
}();
