// SPDX-License-Identifier: GPL-3.0-or-later
static void CheckDebrisTurn(HouseClass& owner)
{
    namespace D = YR::ECS::DebrisTurn;
    const auto counts = [] { return std::array{VoxelAnims.Count(), Anims.Count(), ParticleSystems.Count(), ObjectsToDelete.Count()}; };
    const auto before = counts();
    const auto prior = Scen->RandomNumber;
    int remaining = 2;
    Check(D::Begin(true,remaining)==D::Work::Remove && remaining==2 &&
        D::Begin(false,remaining)==D::Work::Move && remaining==1 &&
        D::Begin(false,remaining)==D::Work::Land && !remaining && D::Begin(false,remaining)==D::Work::Land,
        "E11 debris distinguishes retirement, flight and terminal work");
    remaining=INT_MIN;
    Check(D::Begin(false,remaining)==D::Work::Land && remaining==INT_MIN &&
        D::MeteorLife(INT_MIN,-1)==INT_MIN && D::PickOffset(INT_MIN,0.)==0 &&
        D::Horizontal(INT_MIN,0.)==0.f && D::PickOffset(INT_MIN,17.)==9, "E11 invalid debris velocity and lifetime spans");
    int phase=-1;
    Check(!D::TrailDue(3,-1,phase) && D::TrailDue(4,-1,phase) && phase==-1 &&
        D::TrailDue(7,3,phase) && !D::TrailDue(9,3,phase) && D::TrailDue(10,3,phase) && phase==7 &&
        D::TrailDue(11,0,phase) && D::TrailDue(12,1,phase), "E11 saved custom trail phase differs from native even frames");
    bool same=true;
    for (int n=0; n<128; ++n) {
        const int r=Scen->RandomNumber;
        if (r==INT_MIN) continue;
        same &= D::Horizontal(r,3.75)==float(abs(r)%7-3.75) && D::MeteorLife(31,r)==31-abs(r%20);
    }
    Check(same,"E11 valid velocity and meteor lifetime match native truncation");
    Scen->RandomNumber=prior;
    {
        VoxelAnimTypeClass type("E11_DUST");
        type.StartSound=type.StopSound=VocType(-1);
        ParticleSystemClass old, relocated;
        old.OwnerHouse=relocated.OwnerHouse=nullptr;
        StreamFixture image;
        {
            VoxelAnimClass source;
            source.Class=&type;
            source.AttachedParticleSys=&old;
            source.Unused1=107;
            source.ECCounter=37;
            source.Position=Coord(384,384,0);
            Logic.Submit(&source);
            const auto live=SampleEffectSync();
            --source.ECCounter;
            Check(live!=SampleEffectSync(),"E12 live engine CRC sees the debris impact clock");
            ++source.ECCounter;
            source.Make_Invisible();
            Check(live==SampleEffectSync(),"E12 local debris visibility is outside the live CRC");
            source.Make_Visible();
            Logic.Remove(&source);
            Check(SUCCEEDED(source.Save(&image,FALSE)), "E11 voxel saves attached system and native phase");
            source.AttachedParticleSys=nullptr;
        }
        for (int kind: {RTTI_PARTICLESYSTEM, RTTI_UNIT}) {
            VoxelAnimClass copy;
            copy.AttachedParticleSys=&old;
            SwizzleLoadScope scope;
            Check(SUCCEEDED(image.Seek({},STREAM_SEEK_SET,nullptr)) && SUCCEEDED(copy.Load(&image)) &&
                !copy.AttachedParticleSys && !ObjectLinks::Dispatch(&old,true),
                "E11 voxel load retires stale emitter before fixups");
            Swizzler.Announce(reinterpret_cast<SwizzleID>(&type),&type,RTTI_VOXELANIMTYPE);
            Swizzler.Announce(reinterpret_cast<SwizzleID>(&old),&relocated,kind);
            const auto result=Swizzler.Reset();
            if (kind==RTTI_PARTICLESYSTEM) {
                Check(SUCCEEDED(result) && copy.Class==&type && copy.AttachedParticleSys==&relocated &&
                    copy.Unused1==107 && copy.ECCounter==37 && !copy.House,
                    "E11 restore materializes only the relocated voxel attachment");
                ObjectLinks::Dispatch(&relocated,false);
                Check(copy.AttachedParticleSys==&relocated && ObjectLinks::Dispatch(&relocated,true)==1 &&
                    !copy.AttachedParticleSys, "E11 temporary hiding retains a voxel emitter, final retirement clears it");
            } else Check(FAILED(result) && !copy.AttachedParticleSys && !ObjectLinks::Dispatch(&relocated,true),
                "E11 invalid attachment type rejected without publishing a link");
        }
        {
            VoxelAnimClass parent;
            parent.Class=&type;
            parent.AttachedParticleSys=&old;
            auto* emitter=new ParticleSystemClass;
            emitter->OwnerHouse=nullptr;
            parent.AttachedParticleSys=emitter;
            Check(!ObjectLinks::Dispatch(&old,true) && parent.AttachedParticleSys==emitter,
                "E11 invalidation of a previous emitter leaves its replacement");
            delete emitter;
            CRCEngine crc;
            parent.Compute_CRC(crc);
            Check(!parent.AttachedParticleSys, "E11 independent emitter destruction clears parent before neutral CRC");
            parent.AttachedParticleSys=&old;
        }
        Check(old.IsMarkedForDeletion && !relocated.IsMarkedForDeletion,
            "E11 parent retirement lets only its current system fade");
    }
    const auto length=Map.Array.Length();
    if (!length) Map.Array.Resize(1);
    auto* previous=length ? Map.Array[0] : nullptr;
    const auto slope=SlopeMatrices[0];
    SlopeMatrices[0].Make_Identity();
    {
        CellClass tile;
        tile.CellID=Cell(0,0);
        tile.Land=LAND_CLEAR;
        tile.Height=tile.Ramp=0;
        tile.Overlay=OVERLAY_NONE;
        tile.IsUnderBridge=false;
        Map.Array[0]=&tile;
        UnitTypeClass unit("E11_COLLISION");
        WarheadTypeClass warhead("E11_DEBRIS");
        VoxelAnimTypeClass dust("E11_ROCK");
        dust.StartSound=dust.StopSound=VocType(-1);
        dust.Damage=35;
        dust.DamageRadius=25;
        dust.Warhead=&warhead;
        struct Victim final : UnitClass {
            int hits=0;
            UnitClass* replace=nullptr;
            VoxelAnimClass* repeat=nullptr;
            VoxelAnimClass* dispose=nullptr;
            ResultType Take_Damage(int& value,int,WarheadTypeClass const*,TechnoClass*,bool,bool,HouseClass*) override {
                if (value==35) ++hits;
                value=1;
                if (replace) {
                    Next=nullptr;
                    const int id=replace->Fetch_ID();
                    TargetTracker.Remove_Index(id);
                    TargetTracker.Add_Index(id,replace);
                }
                if (repeat) {
                    auto* piece=repeat;
                    repeat=nullptr;
                    piece->AI();
                }
                if (dispose) { delete dispose; dispose=nullptr; }
                return RESULT_NONE;
            }
            ~Victim() override {
                Next=nullptr;
                IsDown=false;
                IsInLimbo=true;
                House=nullptr;
                Class=nullptr;
            }
        } first, recycled, last;
        for(auto* v: {&first,&recycled,&last}) {
            v->Class=&unit;
            v->House=&owner;
            v->Position=Coord(128,128,0);
            v->Strength=100;
            v->IsActive=v->IsDown=true;
            v->IsInLimbo=false;
        }
        tile.OccupierPtr=&first;
        auto launch=[&](VoxelAnimClass& piece) {
            piece.Class=&dust;
            piece.ECCounter=5;
            piece.Position=Coord(128,128,1);
            piece.MyCoord=Vector3(128,128,1);
            piece.Velocity=Vector3(0,0,-10);
            piece.Gravity=0;
            piece.Elasticity=1;
            piece.MaxVelocity=0;
        };
        {
            VoxelAnimClass piece;
            launch(piece);
            first.Next=&recycled;
            recycled.Next=&last;
            first.replace=&recycled;
            first.repeat=&piece;
            piece.AI();
            Check(first.hits==1 && !recycled.hits && last.hits==1 && piece.ECCounter==4 && dust.Damage==35,
                "E11 impact ignores recycled victim, keeps tail and blocks nested advance");
            first.replace=nullptr;
        }
        first.Next=&last;
        auto* dying=new VoxelAnimClass;
        launch(*dying);
        first.dispose=dying;
        dying->AI();
        Check(!first.dispose && first.hits==2 && last.hits==1,
            "E11 damage callback can destroy the active debris before the next victim");
        if(first.dispose) delete first.dispose;
        tile.OccupierPtr=nullptr;
        auto* settled=new VoxelAnimClass;
        launch(*settled);
        settled->Velocity=Vector3(0,0,0);
        settled->Gravity=0.;
        settled->AI();
        Check(settled->IsActive && !settled->ECCounter, "E11 a settled fragment waits until the next turn");
        settled->AI();
        Check(!settled->IsActive && ObjectsToDelete.Count()==before[3]+1,
            "E11 fragment landing requests a single deferred deletion");
        delete settled;
        Map.Array[0]=previous;
    }
    if (!length) Map.Array.Clear();
    SlopeMatrices[0]=slope;
    Scen->RandomNumber=prior;
    Check(before==counts(), "E11 debris, emitter and delete queue memberships return to baseline");
}
