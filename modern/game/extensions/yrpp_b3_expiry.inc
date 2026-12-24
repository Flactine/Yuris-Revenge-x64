// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Include after the engine types in anim.cpp. All indices are scenario-local.
namespace GameExtensions::Battle::Expiry {
inline void Emit(AnimClass& parent) {
    if (!parent.Type || (!parent.Type->Scorch && !parent.Type->Flamer) ||
        !Enabled(YR_B_EXPIRY_FX) || !Scen || parent.IsInLimbo || parent.TimeToDie) return;
    const Coord center=parent.Center_Coord();
    if (!Map.Is_Valid(center.As_Cell())) return;
    auto e=Native(YR_B_EXPIRY_FX,0,parent.Owner,parent.OwnerObject,parent.AnimationInvoker);
    e.instance=parent.Fetch_ID();
    e.type_index=parent.Type->Fetch_Heap_ID();
    e.position={center.X,center.Y,center.Z};
    auto& s=e.data.scene;
    s.type_name=parent.Type->Name();
    s.layer=int(Map[center].Land_Type());
    s.flags=(parent.Type->Scorch ? 1 : 0)|(parent.Type->Flamer ? 2 : 0)|
            (parent.OwnerObject ? 4 : 0);
    auto query=[&](int kind,int fallback,int low,int high) {
        e.kind=kind;
        e.original=e.current=fallback;
        return Reduce(e,low,high);
    };
    const int count=query(0,0,0,64);
    // One bounded pass per natural expiry, only over requested emissions.
    // No list or provider pointer survives creation of a child animation.
    for (int i=0;i<count;++i) {
        s.frame=i;
        s.resource=-1;
        const int chance=query(1,0,0,1000000);
        if (!chance || (chance<1000000 && Random_Pick(0,999999)>=chance)) continue;
        const int choices=query(2,1,1,256);
        s.resource=choices==1 ? 0 : Random_Pick(0,choices-1);
        const int id=query(3,-1,0,AnimTypes.Count()-1);
        auto* type=unsigned(id)<unsigned(AnimTypes.Count()) ? AnimTypes[id] : nullptr;
        if (!type || (type->End<0 && !type->Get_Image_Data())) continue;
        const int radius=query(4,0,0,32767);
        const int flags=query(5,0,0,3);
        Coord at=radius ? Coord_Scatter(center,radius,false) : center;
        if (!Map.Is_Valid(at.As_Cell())) continue;
        if (radius && (flags&1)) {
            auto& tile=Map[at];
            at=tile.Closest_Free_Spot(at,true,tile.IsUnderBridge && center.Z>tile.Center_Coord().Z);
            if (at==COORD_NONE || !Map.Is_Valid(at.As_Cell())) continue;
        }
        auto* child=new AnimClass(type,at,0,Random_Pick(1,2),ShapeFlags_Type(0x600));
        if (!child) continue;
        if (child->IsInLimbo) { child->Release(); continue; }
        if (parent.Owner) child->FUN_00424CA0(parent.Owner);
        BindInvoker(*child,parent.AnimationInvoker,parent.Owner);
        if ((flags&2) && parent.OwnerObject && !parent.OwnerObject->IsInLimbo)
            child->Attach_To(parent.OwnerObject);
    }
}
}
