// SPDX-License-Identifier: GPL-3.0-or-later
// Host-only INI adapters. Preserve native typed fallback and ID resolution.
// Do not expose an engine object as the context.
struct BindContext { const CCINIClass* map; };
static const CCINIClass* Layer(void* ctx,uint32_t source,const char* section,const char* key) {
    if (source==YR_ART_VALUE) return &ArtINI;
    if (source==YR_PLAYER_VALUE) return &RA2MDINI;
    const auto* map=static_cast<const BindContext*>(ctx)->map;
    return map && map->Is_Present(section,key) ? map : RuleINI;
}
struct Source final : YR_BindSourceV1 {
    BindContext input;
    Source(const Source&)=delete;
    explicit Source(const CCINIClass* map) : YR_BindSourceV1{&input,
        [](void* ctx,uint32_t src,const char* section,const char* key,uint32_t kind,int32_t fallback)->int32_t {
            const auto* ini=Layer(ctx,src,section,key);
            if (kind==YR_INTEGER || kind==YR_BOOLEAN) {
                if (src==YR_RULE_VALUE) {
                    const Layers values{static_cast<const BindContext*>(ctx)->map,section};
                    return kind==YR_BOOLEAN ? int(values.flag(key,fallback!=0)) : values.integer(key,fallback);
                }
                return kind==YR_BOOLEAN ? int(ini->Get_Bool(section,key,fallback!=0)) : ini->Get_Int(section,key,fallback);
            }
            if (!ini || !ini->Is_Present(section,key)) return fallback;
            if (kind==YR_ZONE) return ini->Get_MZoneType(section,key,MZONE_NORMAL);
            if (kind==YR_SUPER_ID) return ini->Get_SuperWeaponType(section,key,SUPER_NONE);
            return kind==YR_PRESENT ? 1 : fallback;
        },
        [](void* ctx,uint32_t src,const char* section,const char* key,char* out,uint32_t size)->int32_t {
            const auto* ini=Layer(ctx,src,section,key);
            if (!out || !size || size>INT_MAX || !ini || !ini->Is_Present(section,key)) return 0;
            ini->Get_String(section,key,"",out,int(size));
            out[size-1]=0;
            return 1;
        },
        [](void* ctx,const char* s,const char* k,double fallback) {
            return Layers{static_cast<const BindContext*>(ctx)->map,s}.real(k,fallback);
        },
        [](uint32_t kind,const char* name)->int32_t {
            if (!name) return -1;
            switch (kind) {
                case YR_SOUND_ID: return VocClass::FindIndex(name);
                case YR_ANIM_ID: return AnimTypeClass::From_Name(name);
                case YR_SPEED_ID: return Speed_From_Name(name);
                case YR_LAND_ID: {
                    if (!*name || !_stricmp(name,"<none>")) return -1;
                    const int id=Land_From_Name(name);
                    return unsigned(id)<unsigned(LAND_COUNT) ? id : -1;
                }
                case YR_BUILDING_ID: {
                    const int id=BuildingTypeClass::From_Name(name);
                    return unsigned(id)<unsigned(BuildingTypes.Count()) ? id : -1;
                }
            }
            return -1;
        }}, input{map} {}
};
const YR_BuildingPolicyV1* CheckedBuildingPolicy(const PhobosTypeRulesV1* t,uint32_t registered) {
    if (!t || registered<sizeof(*t) || t->base.struct_size<sizeof(*t) || t->base.semantics!=1) return nullptr;
    const auto* api=t->facility_rules && t->factory_rules ? t->buildings : nullptr;
    return api && api->struct_size>=sizeof(*api) &&
        api->reset && api->begin && api->facility && api->building && api->factory &&
        api->product && api->country && api->training && api->terrain && api->campaign &&
        api->upgrade && api->automatic && api->landing && api->form && api->deploy &&
        api->animation && api->validate && api->capture && api->charge && api->level &&
        api->service && api->repair && api->factor && api->healing && api->pip &&
        api->surplus && api->sound && api->voice && api->transfer && api->effect &&
        api->component && api->output && api->mobile && api->discount && api->copies && api->accepts && api->academy && api->face &&
        api->capture_art && api->upgrade_art && api->requires_link && api->use_pointer ? api : nullptr;
}
static const YR_BuildingPolicyV1* PublishedBuildingPolicy() {
    constexpr auto bytes=uint32_t(sizeof(PhobosTypeRulesV1));
    return CheckedBuildingPolicy(RuleTail<PhobosTypeRulesV1>(PH_TECHNO_POLICY_SERVICE,1,bytes),bytes);
}
const YR_BuildingPolicyV1* BuildingService() { return Active() ? session.policy : nullptr; }
bool PlacementMode(unsigned& direction) {
    if (!BuildingService()) return false;
    direction=unsigned(session.defaults.direction)&31;
    return session.defaults.placing!=0;
}
bool CampaignRedeploy(const CCINIClass* map) {
    const auto* p=LocalRulesSession() ? PublishedBuildingPolicy() : nullptr;
    const auto src=Source(map);
    return p && p->campaign(&src);
}
