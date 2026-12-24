// SPDX-License-Identifier: GPL-3.0-or-later
// Included by rule_views.cpp. All lookups borrow the current rules session.
const BuildingTypeClass::AnimDataType* UpgradeArt(const BuildingTypeClass* type,int slot)
{
    return unsigned(slot)<session.upgradeArt.size() ? Find(session.upgradeArt[slot],type) : nullptr;
}
static void BindFactory(const YR_BindSourceV1& src,const BuildingTypeClass& t)
{
    const YR_FactoryFactsV1 facts{int(t.HeapID),*t.PowersUpBuilding!=0,
        t.IsGate || t.IsLaserFence || t.IsLaserFencePost || t.ToTile || t.ToOverlay || t.IsWall,
        t.Naval,t.IsWeaponsFactory,t.IsHelipad ? t.NumberOfDocks : 0,
        t.ToBuild==RTTI_UNITTYPE || t.ToBuild==RTTI_INFANTRYTYPE || t.IsWeaponsFactory,t.Name(),t.Graphic_Name()};
    // At most three native upgrade slots at bind, only store altered art.
    // Never mutate a shared type, even when map overrides are active.
    for (int i=0;i<BUILDING_UPGRADE_MAX;++i) {
        auto& overrides=session.upgradeArt[i];
        if (!overrides.empty()) overrides.erase(&t);
        if (i>=t.Upgrades) continue;
        const auto& a=t.AnimData[i];
        const uint32_t flags=uint32_t(a.Powered) | (uint32_t(a.PoweredLight)<<1) |
            (uint32_t(a.PoweredEffect)<<2) | (uint32_t(a.PoweredSpecial)<<3);
        const auto bits=session.policy->upgrade_art(&src,t.Graphic_Name(),i,flags);
        if (bits==flags || bits>15) continue;
        auto& art=overrides[&t];
        art=a;
        art.Powered=(bits&1)!=0; art.PoweredLight=(bits&2)!=0;
        art.PoweredEffect=(bits&4)!=0; art.PoweredSpecial=(bits&8)!=0;
    }
    session.sites.erase(&t);
    session.upgrades.erase(t.Name());
    const auto& anim=t.AnimData[BANIM_PRODUCTION];
    YR_FactoryPlanV1 plan{};
    auto& r=plan.roof;
    r.x=anim.Location.X; r.y=anim.Location.Y;
    r.YSort=anim.YSort; r.ZAdjust=anim.ZAdjust;
    r.Powered=anim.Powered; r.PoweredEffect=anim.PoweredEffect;
    r.PoweredLight=anim.PoweredLight; r.PoweredSpecial=anim.PoweredSpecial;
    if (!session.policy->factory(&src,&facts,&plan)) return;
    if (plan.upgrade) session.upgrades.insert(t.Name());
    if (!plan.hasRoof && plan.direction<0 && plan.bib==2 && plan.rows==2) return;
    auto& site=session.sites[&t];
    site.direction=plan.direction;
    site.bib=plan.bib;
    site.rows=plan.rows;
    if (!plan.hasRoof || !*r.Anim || r.Anim[15] || r.AnimDamaged[15] || r.AnimGarrisoned[15]) return;
    site.hasRoof=true;
    auto& a=site.roof;
    a=anim;
    strcpy_s(a.Anim,r.Anim);
    strcpy_s(a.AnimDamaged,r.AnimDamaged);
    strcpy_s(a.AnimGarrisoned,r.AnimGarrisoned);
    a.Location.X=r.x; a.Location.Y=r.y; a.YSort=r.YSort; a.ZAdjust=r.ZAdjust;
    a.Powered=r.Powered!=0; a.PoweredLight=r.PoweredLight!=0;
    a.PoweredEffect=r.PoweredEffect!=0; a.PoweredSpecial=r.PoweredSpecial!=0;
}
bool ExtendedUpgrade(const char* name)
{
    return name && Active() && !session.upgrades.empty() && session.upgrades.contains(name);
}
bool AutomaticEnabled(bool combat)
{
    return BuildingService() && session.policy->automatic(0,combat,-1,0);
}
bool ToggleAutoBuilding(bool combat)
{
    return BuildingService() && session.policy->automatic(1,combat,-1,0);
}
// Resolve only authored form links once after type binding. A child may
// appear in both lists, under several parents or in a cycle. Never expand
// the placement whitelist, modify physical counts or retain house pointers.
void FinalizeForms()
{
    std::vector<const BuildingTypeClass*> work;
    for (auto& [root,forms]:session.directions) {
        if (!forms.count) continue;
        work.clear();
        auto append=[&](const Directions& children) {
            for (auto* t:children.valid)
                if (t!=root && forms.identities.insert(t).second) work.push_back(t);
        };
        append(forms);
        while (!work.empty()) {
            const auto it=session.directions.find(work.back());
            work.pop_back();
            if (it!=session.directions.end() && it->second.count) append(it->second);
        }
    }
}
bool CountsAs(const BuildingTypeClass* main,const BuildingTypeClass* actual)
{
    const auto* v=Find(session.directions,main);
    return v && v->identities.contains(actual);
}
bool ActiveForm(const HouseClass& owner,const BuildingTypeClass* main)
{
    if (session.directions.empty()) return false;
    const auto* v=Find(session.directions,main);
    if (!v) return false;
    // Only a negative native prerequisite reaches this projection. Read
    // unique type counters, not buildings. No per-house mirror to restore.
    for (auto* t:v->identities) if (owner.ABQuantity.Peek(t->HeapID)>0) return true;
    return false;
}
FormArt DirectionArt(const BuildingTypeClass* main,bool water,unsigned direction)
{
    if (session.directions.empty()) return {};
    const auto* v=Find(session.directions,main);
    if (!v || v->shape.empty()) return {};
    const int i=(water ? v->waterFrames : v->landFrames)[direction&31];
    return i<0 ? FormArt{} : FormArt{v->shape.c_str(),v->palette.c_str(),i};
}
bool HasForms(const BuildingTypeClass* main)
{
    return !session.directions.empty() && Find(session.directions,main);
}
BuildingTypeClass* Form(const BuildingTypeClass* main,bool water,unsigned direction)
{
    const auto* forms=Find(session.directions,main);
    return forms ? (water ? forms->water : forms->land)[direction&31] : nullptr;
}
bool AcceptForm(const BuildingTypeClass* main,const BuildingTypeClass* form)
{
    const auto* options=Find(session.directions,main);
    return options && options->valid.contains(form);
}
int AutoBuildingGap(const BuildingTypeClass& type)
{
    return BuildingService() ? session.policy->automatic(2,type.BuildCat==5,type.HeapID,0) : -1;
}
bool AutoUpgrade(const BuildingTypeClass& type)
{
    return BuildingService() && session.policy->automatic(3,type.BuildCat==5,type.HeapID,ExtendedUpgrade(type.Name()));
}
bool AcceptUpgrade(const BuildingTypeClass& part,const BuildingClass& host,const HouseClass& payer,int decision)
{
    if (decision<0 || !host.House || !host.Class) return false;
    const bool same=host.House==&payer;
    const bool native=*part.PowersUpBuilding && !_stricmp(part.PowersUpBuilding,host.Class->IniName);
    if (!BuildingService()) return same && (native || decision>0);
    return session.policy->upgrade(part.HeapID,host.Class->HeapID,same,payer.Is_Ally(host.House),
        host.House->Class && host.House->Class->IsMultiplayPassive,native,decision)!=0;
}
bool RequiresExitLink(const BuildingTypeClass& type)
{
    const auto* api=BuildingService();
    return api ? api->requires_link(type.IsWeaponsFactory,type.FactoryRules.VehicleCloning)!=0 : !type.IsWeaponsFactory;
}
int FactoryDirection(const BuildingTypeClass* type)
{
    const auto* site=Find(session.sites,type);
    return site ? site->direction : -1;
}
bool ThroughRoof(const TechnoTypeClass* type,bool native)
{
    const auto* v=Type(type);
    return v && v->roof>=0 ? v->roof!=0 : native;
}
int BibDirection(const BuildingTypeClass* type)
{
    const auto* site=Find(session.sites,type);
    return site ? site->bib : 2;
}
int RowDirection(const BuildingTypeClass* type)
{
    const auto* site=Find(session.sites,type);
    return site ? site->rows : 2;
}
Cell FactoryDoor(const BuildingClass& b,Cell fallback)
{
    const int direction=FactoryDirection(b.Class);
    if (direction<0) return fallback;
    auto cell=b.Get_Cell();
    const auto origin=b.Exit_Coord(0).As_Cell();
    if (direction&2) {
        cell.Y=origin.Y;
        if (direction==2) cell.X+=b.Class->Width()-1;
    } else {
        cell.X=origin.X;
        if (direction==4) cell.Y+=b.Class->Height()-1;
    }
    return cell;
}
const BuildingTypeClass::AnimDataType* RoofArt(const BuildingTypeClass* type,const char* current)
{
    const auto* site=Find(session.sites,type);
    if (!site || !site->hasRoof) return nullptr;
    const auto& r=site->roof;
    if (current && _stricmp(current,r.Anim) && _stricmp(current,r.AnimDamaged) && _stricmp(current,r.AnimGarrisoned))
        return nullptr;
    return &r;
}
int AircraftPose(const AircraftClass& plane,const BuildingClass* dock,bool production,int fallback)
{
    if (!BuildingService()) return fallback;
    // Pose_Dir also runs outside Fly::Process. Resolve the same native
    // contact in either path without searching the map or other aircraft.
    const TechnoClass* carrier=plane.SpawnOwner;
    const auto* link=!dock && !carrier && plane.RadioLinkCount() ? plane.RadioLinks[0] : nullptr;
    if (link && link->Fetch_RTTI()==RTTI_BUILDING) dock=static_cast<const BuildingClass*>(link);
    if (dock && !dock->Class) return fallback;
    const bool airport=plane.Class && plane.Class->IsAirportBound;
    if (!dock && link && !airport) carrier=link;
    int slot=dock && dock->Class->NumberOfDocks>1 ? dock->FindLinkIndex(&plane) : 0;
    if (dock && unsigned(slot)>=unsigned(dock->Class->NumberOfDocks)) slot=0;
    const auto* v=Type(plane.Class);
    const int pose=Rule ? int(Rule->PoseDir)&255 : fallback;
    // An airport-bound aircraft with a non-building link is not in the
    // field. Preserve a type-specific heading, then fall back to PoseDir.
    int landing=v ? v->landing_dir : INT_MIN;
    if (!production && !dock && link && airport && landing==INT_MIN) landing=pose;
    const YR_LandingV1 view{carrier ? int(carrier->PrimaryFacing.Current().As_Dir256()) : -1,
        dock ? int(dock->Class->HeapID) : -1,slot,dock ? int(dock->PrimaryFacing.Current().As_Dir256()) : -1,
        pose,production,session.defaults.defaultPose,
        landing,airport,int(plane.PrimaryFacing.Current().As_Dir256()),fallback};
    return session.policy->landing(&view);
}
