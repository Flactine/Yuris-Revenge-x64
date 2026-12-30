// SPDX-License-Identifier: GPL-3.0-or-later
static void CheckDiskTurn(HouseClass& owner)
{
    // The production fixture shares the engine queue. Isolate the native
    // drain so no unrelated standing request can be released by this case.
    std::vector<AbstractClass*> pending;
    for (int i=0;i<ObjectsToDelete.Count();++i) pending.push_back(ObjectsToDelete[i]);
    ObjectsToDelete.Reset_Active();
    const int base=DiskLasers.Count(), queued=0;
    UnitTypeClass type("E11_DISK");
    WeaponTypeClass gun("E11_LASER");
    gun.Range=500;
    struct Actor final : UnitClass {
        ~Actor() override {
            IsDown=false;
            IsInLimbo=true;
            House=nullptr;
            Class=nullptr;
        }
    } firer,victim,spare;
    for (auto* actor: {&firer,&victim,&spare}) {
        actor->Class=&type;
        actor->House=&owner;
        actor->Position=Coord(128,128,0);
        actor->Strength=100;
        actor->IsActive=true;
    }
    victim.Position=Coord(384,128,0);
    spare.Position=Coord(2048,128,0);
    {
        auto* first=new DiskLaserClass;
        auto* self=new DiskLaserClass;
        auto* last=new DiskLaserClass;
        DiskLaserClass other;
        first->Fire(&firer,&victim,&gun,31);
        self->Fire(&victim,&victim,&gun,30);
        last->Fire(&victim,&spare,&gun,19);
        other.Fire(&spare,&victim,&gun,7);
        other.Target=&firer;
        ObjectLinks::Dispatch(&victim,true);
        Check(ObjectsToDelete.Count()==queued && !first->Delay && !self->Delay && !last->Delay,
            "E11 ordinary dispatch cannot deliver disk callbacks ahead of the native late phase");
        Detach_This_From_All(&victim,false);
        Check(ObjectsToDelete.Count()==queued+3 && ObjectsToDelete[queued]==last &&
            ObjectsToDelete[queued+1]==self && ObjectsToDelete[queued+2]==first &&
            !last->Owner && !self->Owner && !self->Target && first->Owner==&firer && !first->Target &&
            !other.Delay && other.Target==&firer,"E11 disks merge equal endpoints, ignore stale targets and invalidate newest first");
        Detach_This_From_All(&victim,true);
        first->AI();
        last->Mark_For_Removal();
        Check(ObjectsToDelete.Count()==queued+3,"E11 repeated retirement cannot enqueue one disk twice");
        delete self;
        Check(ObjectsToDelete.Count()==queued+2,"E11 direct disposal withdraws a queued disk");
        Process_Deferred_Deletion();
        Check(ObjectsToDelete.Count()==queued && DiskLasers.Count()==base+1,
            "E11 native deferred deletion consumes the remaining disk tickets once");
        other.Delay=1;
        DiskLaserClass::Update_All();
        Check(!other.Delay && !other.Progress,"E11 skipped rim turn preserves the native one-turn gate");
        other.AI();
        Check(other.Delay==DiskLaserClass::Queued && ObjectsToDelete.Count()==queued+1,
            "E11 out-of-range disk retires before rendering or dealing damage");
    }
    {
        // The actual update loop can lose earlier elements during a shot.
        struct Probe final : DiskLaserClass {
            int ticks=0;
            DiskLaserClass* cancel=nullptr;
            DiskLaserClass* added=nullptr;
            void AI() override {
                ++ticks;
                if (!cancel) return;
                delete cancel;
                cancel=nullptr;
                added=new DiskLaserClass;
                added->Delay=3;
            }
        };
        auto* first=new Probe;
        Probe middle,last;
        last.cancel=first;
        DiskLaserClass::Update_All();
        Check(middle.ticks==1 && last.ticks==1 && last.added && last.added->Delay==3,
            "E11 disk pass keeps its entry range through erased earlier slots and immediate reuse");
        delete last.added;
    }
    CellClass ground;
    ground.CellID=Cell(1,1);
    StreamFixture image;
    {
        DiskLaserClass disk;
        disk.Fire(&firer,&ground,&gun,17);
        disk.Progress=5;
        disk.Delay=1;
        Check(SUCCEEDED(disk.Save(&image,FALSE)),"E11 save a ground-targeted disk in its charge gap");
    }
    for (int mode: {0,1,2,3}) {
        DiskLaserClass disk;
        SwizzleLoadScope scope;
        Check(SUCCEEDED(image.Seek({},STREAM_SEEK_SET,nullptr)) && SUCCEEDED(disk.Load(&image)) &&
            !disk.Owner && !disk.Target && !disk.Weapon,"E11 disk remains unpublished until all three references resolve");
        disk.AI();
        Swizzler.Announce(reinterpret_cast<SwizzleID>(&firer),&victim,mode==0 ? RTTI_CELL : RTTI_UNIT);
        Swizzler.Announce(reinterpret_cast<SwizzleID>(&ground),&ground,mode==1 ? RTTI_HOUSE : RTTI_CELL);
        Swizzler.Announce(reinterpret_cast<SwizzleID>(&gun),&gun,mode==2 ? RTTI_UNITTYPE : RTTI_WEAPONTYPE);
        const auto result=Swizzler.Reset();
        if (mode<3) {
            Check(FAILED(result) && !disk.Owner && !disk.Target && !disk.Weapon &&
                ObjectsToDelete.Count()==queued,"E11 mismatched disk owner, scene target or weapon aborts the full batch");
            continue;
        }
        Check(SUCCEEDED(result) && disk.Owner==&victim && disk.Target==&ground && disk.Weapon==&gun &&
            disk.Progress==5 && disk.Delay==1,"E11 restore a relocated disk owner, cell and rim phase");
        Detach_This_From_All(&ground,true);
        Check(disk.Target==&ground && ObjectsToDelete.Count()==queued,
            "E11 losing a wall keeps disks aimed at the underlying cell");
        {
            CellClass temporary;
            temporary.CellID=Cell(2,1);
            disk.Fire(&victim,&temporary,&gun,17);
        }
        Check(!disk.Target && disk.Owner==&victim && ObjectsToDelete.Count()==queued+1,
            "E11 actual cell retirement queues its disk once");
    }
    Check(ObjectsToDelete.Count()==queued && DiskLasers.Count()==base,
        "E11 disk passes, invalidations and restores leave no registrations or deletion tickets");
    for (auto* request: pending) ObjectsToDelete.Add(request);
}
