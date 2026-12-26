// SPDX-License-Identifier: GPL-3.0-or-later
// Included after native payload helpers. Only one impacted cell is visited,
// only at a bounce. Maintaining a second occupancy index would duplicate every
// unit move and building foundation change for this sparse query.
namespace {
int32_t __cdecl LaunchFacing(const YR_TechnoRefV1* ref,int32_t turret,YR_BFacingV1* out) noexcept {
    if (!out || out->struct_size<sizeof(*out) || unsigned(turret)>1 || !YR::Common::OnSimulationThread()) return 0;
    const auto* t=Live(ref);
    if (!t || !t->TClass || !t->IsActive || t->IsInLimbo || t->Strength<=0) return 0;
    const auto dir=turret && t->TClass->IsTurretEquipped ? t->SecondaryFacing.Current():t->PrimaryFacing.Current();
    const double angle=-dir.As_Radian32();
    *out={sizeof(*out),{t->PositionCoord.X,t->PositionCoord.Y,t->PositionCoord.Z},std::cos(angle),std::sin(angle)};
    return 1;
}
int32_t __cdecl BounceSurface(const YR_ObjectRefV1* key,YR_BPointV1 at,
    uint32_t targets,uint32_t houses,YR_BBounceSurfaceV1* out) noexcept {
    if (!key || key->kind!=YR_REF_BULLET || !out || out->struct_size<sizeof(*out) ||
        targets>255 || houses>15 || !YR::Common::OnSimulationThread() || !WorldPoint(at)) return 0;
    const auto* bullet=static_cast<const BulletClass*>(References::Resolve(*key));
    if (!bullet || !bullet->IsActive || bullet->IsInLimbo) return 0;
    const Coord pos(at.x,at.y,at.z);
    const auto& tile=Map[pos];
    const int ground=Map.Get_Height_GL(pos);
    const bool deck=tile.IsUnderBridge && at.z>=ground+BRIDGE_LEPTON_HEIGHT;
    const bool water=tile.Land==LAND_WATER && !deck;
    bool eligible=targets && (!(targets&3) || (targets&(water ? 2u:1u)));
    // A raised flat tile contacted below its top is a side wall. Use only
    // the crossed cell boundary, without a neighbourhood/object scan.
    const auto previous=bullet->PositionCoord;
    const bool side=!tile.Ramp && !deck && ground-Map.Get_Height_GL(previous)>384 && at.z<ground;
    const auto* owner=bullet->Firing_Owner();
    if (eligible && ((targets&124) || houses!=15)) {
        for (auto* object=tile.Cell_Occupier(deck);object;object=object->Next) {
            if (!object->Is_Techno()) continue;
            const auto* t=static_cast<const TechnoClass*>(object);
            if (!t->House) {eligible=false;break;}
            if (houses!=15) {
                const auto* h=t->House;
                const bool own=owner==h;
                const bool neutral=h->Class && !_stricmp(h->Class->Name(),"Neutral");
                const bool allied=owner && owner->Is_Ally(h);
                if (!(own ? houses&1 : (neutral && (houses&8)) || (houses&(allied ? 2:4)))) {
                    eligible=false;break;
                }
            }
            if (targets&124) {
                const unsigned bit=t->Fetch_RTTI()==RTTI_INFANTRY ? 8u :
                    t->Fetch_RTTI()==RTTI_BUILDING && !t->IsStrange() ? 32u : 16u;
                if (!(targets&bit)) {eligible=false;break;}
            }
        }
    }
    double nx=0.,ny=0.,nz=1.;
    const unsigned slope=deck ? 0 : tile.Ramp;
    if (side) {
        const bool crossX=(at.x/CELL_LEPTON)!=(previous.X/CELL_LEPTON);
        const bool crossY=(at.y/CELL_LEPTON)!=(previous.Y/CELL_LEPTON);
        nx=crossX ? (at.x>previous.X ? -1.:1.):0.;
        ny=crossY ? (at.y>previous.Y ? -1.:1.):0.;
        const double length=std::sqrt(nx*nx+ny*ny);
        if (length>0.) {nx/=length;ny/=length;nz=0.;}
        else eligible=false; // Ambiguous same-cell contact: native termination.
    }
    if (!side && slope && slope<=16) {
        // Mix's slope groups use one level for ramps, two for steep ramps.
        const double h=double(slope>12 ? 2*LEVEL_LEPTON_H : LEVEL_LEPTON_H);
        const double norm=std::sqrt(h*h*(slope<=4 ? 1.:2.)+double(CELL_LEPTON)*CELL_LEPTON);
        const double side=h/norm;
        nz=CELL_LEPTON/norm;
        if (slope<=4) {
            if (slope==1) nx=-side;
            else if (slope==2) ny=-side;
            else if (slope==3) nx=side;
            else ny=side;
        } else {
            const unsigned corner=(slope-5)%4;
            nx=(corner==0 || corner==3) ? -side:side;
            ny=corner<2 ? -side:side;
        }
    }
    *out={sizeof(*out),int(eligible),deck ? ground+BRIDGE_LEPTON_HEIGHT:ground,int(slope),nx,ny,nz};
    return 1;
}
int32_t __cdecl BounceImpact(const YR_ObjectRefV1* key,YR_BPointV1 at,double attenuation,int32_t blast) noexcept {
    if (!key || key->kind!=YR_REF_BULLET || !InSimulationCallback() ||
        !YR::Common::OnSimulationThread() || !WorldPoint(at) ||
        !std::isfinite(attenuation) || attenuation<0. || attenuation>32767. || unsigned(blast)>1) return 0;
    auto* bullet=const_cast<BulletClass*>(static_cast<const BulletClass*>(References::Resolve(*key)));
    if (!bullet || !bullet->IsActive || bullet->IsInLimbo ||
        bullet->PositionCoord!=Coord(at.x,at.y,at.z)) return 0;
    const auto damage=bullet->Strength;
    const double reduced=double(damage)*attenuation;
    if (reduced<INT_MIN+1. || reduced>INT_MAX) return 0;
    // Commit before the extra explosion: it may invalidate the original shot.
    bullet->Strength=damage && !int(reduced) ? (damage>0 ? 1:-1) : int(reduced);
    if (blast && bullet->Warhead && bullet->Class) {
        ReadOnlyScope guard;
        auto* shot=Create_Bullet(bullet->Class,nullptr,bullet->Firing_Unit(),damage,bullet->Warhead,0,bullet->Warhead->IsBright);
        if (shot) {
            shot->FiringOwnerSlot=bullet->FiringOwnerSlot;shot->FiringOwnerID=bullet->FiringOwnerID;
            shot->DamageMultiplier=bullet->DamageMultiplier;
            const Coord point(at.x,at.y,at.z);
            shot->SourceCoords=point;shot->PositionCoord=point;shot->TargetCoords=point;
            shot->Detonate(shot->PositionCoord);
            shot->Release();
        }
    }
    return 1;
}
}
const YR_BBounceV1* BounceService() noexcept {
    static constexpr YR_BBounceV1 api{sizeof(api),BounceSurface,BounceImpact,LaunchFacing};
    return &api;
}
