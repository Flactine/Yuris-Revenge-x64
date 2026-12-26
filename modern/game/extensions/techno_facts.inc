// SPDX-License-Identifier: GPL-3.0-or-later
// Included in GameExtensions::TechnoRefs. Every operation uses the existing
// tracker/house slot or a direct native link. No discovery pass or cache.
int32_t __cdecl ReadSession(YR_SessionInfoV1* out) noexcept
{
    if (!out) return YR_TECHNO_INVALID;
    *out={};
    const auto session=YR::Common::Scenario();
    if (session.phase!=YR::Common::Phase::Running || !OfflineSession()) return YR_TECHNO_WRONG_PHASE;
    const auto& r=Map.PlayRect;
    *out={session.generation,session.frame,r.X,r.Y,r.Width,r.Height,-1,-1};
    if (PlayerPtr) {
        const int slot=PlayerPtr->Fetch_Heap_ID();
        if (slot>=0 && slot<Houses.Count() && Houses[slot]==PlayerPtr) {
            out->local_slot=slot;
            out->local_id=PlayerPtr->Fetch_ID();
        }
    }
    return YR_TECHNO_OK;
}

int32_t __cdecl ReadHouse(uint64_t generation,int32_t slot,int32_t id,YR_OwnerInfoV1* out) noexcept
{
    if (!out) return YR_TECHNO_INVALID;
    *out={};
    const auto session=YR::Common::Scenario();
    if (session.phase!=YR::Common::Phase::Running || !OfflineSession()) return YR_TECHNO_WRONG_PHASE;
    if (!generation || slot<0 || id<=0) return YR_TECHNO_INVALID;
    if (!session.Accepts(generation) || slot>=Houses.Count()) return YR_TECHNO_EXPIRED;
    const auto* h=Houses[slot];
    if (!h || h->Fetch_ID()!=id) return YR_TECHNO_EXPIRED;
    return OwnerInfo(h,out);
}

static int32_t Living(const YR_TechnoRefV1* ref,int32_t expected,const TechnoClass*& actor) noexcept
{
    const auto result=ResolveRef(ref,expected,actor);
    if (result!=YR_TECHNO_OK && result!=YR_TECHNO_LIMBO) return result;
    return OfflineSession()?YR_TECHNO_OK:YR_TECHNO_WRONG_PHASE;
}

int32_t __cdecl ReadActorType(const YR_TechnoRefV1* ref,int32_t expected,YR_ActorTypeV1* out) noexcept
{
    if (!out) return YR_TECHNO_INVALID;
    *out={};
    const TechnoClass* actor{};
    const auto result=Living(ref,expected,actor);
    if (result!=YR_TECHNO_OK) return result;
    const auto& t=*actor->Techno_Type_Class();
    const auto* id=t.Name();
    if (!id || !*id) return YR_TECHNO_INVALID;
    const auto length=strnlen(id,sizeof(out->id));
    if (length>=sizeof(out->id)) return YR_TECHNO_INVALID;
    uint32_t flags=0;
    if (t.IsTrainable) flags|=YR_TRAIT_TRAINABLE;
    if (t.Organic) flags|=YR_TRAIT_ORGANIC;
    if (t.Naval) flags|=YR_TRAIT_NAVAL;
    if (t.IsCloakable) flags|=YR_TRAIT_CLOAKABLE;
    if (t.PassengersBySize) flags|=YR_TRAIT_PASSENGERS_BY_SIZE;
    *out={ref->kind,t.Fetch_Heap_ID(),t.MaxStrength,t.Cost,int(t.Armor),t.SightRange,
        int(t.MaxSpeed),t.MaxAmmo,t.MaxPassengers,flags};
    std::memcpy(out->id,id,length);
    return YR_TECHNO_OK;
}

int32_t __cdecl ReadCondition(const YR_TechnoRefV1* ref,int32_t expected,YR_ActorConditionV1* out) noexcept
{
    if (!out) return YR_TECHNO_INVALID;
    *out={};
    const TechnoClass* actor{};
    const auto result=Living(ref,expected,actor);
    if (result!=YR_TECHNO_OK) return result;
    uint32_t flags=0;
    if (actor->Cloak==CLOAKED) flags|=YR_CONDITION_CLOAKED;
    if (actor->Cloak==UNCLOAKED) flags|=YR_CONDITION_UNCLOAKED;
    if (actor->IsDisguised()) flags|=YR_CONDITION_DISGUISED;
    if (actor->Deactivated) flags|=YR_CONDITION_DEACTIVATED;
    if (actor->IsUnderEMP()) flags|=YR_CONDITION_EMP;
    if (actor->IsIronCurtained()) flags|=YR_CONDITION_INVULNERABLE;
    if (actor->IsBeingWarpedOut()) flags|=YR_CONDITION_WARP_OUT;
    if (actor->IsWarpingIn()) flags|=YR_CONDITION_WARP_IN;
    if (actor->IsCrashing) flags|=YR_CONDITION_CRASHING;
    if (actor->IsSinking) flags|=YR_CONDITION_SINKING;
    if (actor->IsInTransport) flags|=YR_CONDITION_IN_TRANSPORT;
    if (actor->IsImmobilized) flags|=YR_CONDITION_IMMOBILIZED;
    if (actor->IsSelected) flags|=YR_CONDITION_SELECTED;
    if (actor->IsFalling) flags|=YR_CONDITION_FALLING;
    *out={actor->Veterancy.Is_Elite()?2:actor->Veterancy.Is_Veteran()?1:0,actor->Cargo.How_Many(),flags};
    return YR_TECHNO_OK;
}

int32_t __cdecl ReadLink(const YR_TechnoRefV1* ref,int32_t relation,YR_ActorLinkV1* out) noexcept
{
    if (!out) return YR_TECHNO_INVALID;
    *out={};
    const TechnoClass* actor{};
    const auto result=ResolveRef(ref,YR_TECHNO_ANY_TYPE,actor);
    if (result!=YR_TECHNO_OK && result!=YR_TECHNO_LIMBO) return result;
    if (!(OfflineSession() || Modules::Coordinated())) return YR_TECHNO_WRONG_PHASE;
    const TechnoClass* linked{};
    switch (relation) {
        case YR_LINK_TRANSPORTER: linked=actor->Transporter; break;
        case YR_LINK_ATTACHMENT_PARENT: linked=Units::Parts::Parent(*actor); break;
        case YR_LINK_CONTROLLER: linked=actor->MindControlledBy; break;
        case YR_LINK_SPAWN_OWNER: linked=actor->SpawnOwner; break;
        case YR_LINK_FIRST_PASSENGER: linked=actor->Cargo.Attached_Object(); break;
        case YR_LINK_PARASITE:
        case YR_LINK_PARASITE_VICTIM: {
            if (!actor->Is_Foot()) return YR_TECHNO_INVALID;
            const auto* foot=static_cast<const FootClass*>(actor);
            if (relation==YR_LINK_PARASITE) {
                const FootClass* rider=foot->ParasiteEatingMe;
                if (rider && (!rider->ParasiteImUsing || rider->ParasiteImUsing->Victim!=foot ||
                    rider->ParasiteImUsing->Owner!=rider)) return YR_TECHNO_EXPIRED;
                linked=rider;
            } else if (const auto* parasite=foot->ParasiteImUsing) {
                if (parasite->Owner!=foot || (parasite->Victim && parasite->Victim->ParasiteEatingMe!=foot))
                    return YR_TECHNO_EXPIRED;
                linked=parasite->Victim;
            }
            break;
        }
        default: return YR_TECHNO_INVALID;
    }
    if (linked) {
        auto key=Make(*linked);
        if (!key.registration) return YR_TECHNO_EXPIRED;
        *out={key,1};
    }
    return YR_TECHNO_OK;
}
