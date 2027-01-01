// SPDX-License-Identifier: GPL-3.0-or-later
// Included in the opt-in scene acceptance case after sparse map / COM setup.
        {
            Actor vessel(ship,*owner),target(type,*enemy);place(vessel,0);place(target,1);
            vessel.PrimaryFacing.Set_ROT(ship.ROT);
            vessel.SecondaryFacing.Set_ROT(ship.Turret_Rate());
            const auto bearing=vessel.GetTargetDirection(&target);
            vessel.PrimaryFacing.Set(bearing);vessel.SecondaryFacing.Set(bearing);
            vessel.CurrentMission=MISSION_GUARD;
            vessel.LastFireBulletFrame=Frame-Rule->GuardAreaTargetingDelay-10;
            vessel.Rotation_AI();
            CHECK(vessel.IdleTimer.Is_Active() && vessel.IdleTimer==2);
            Frame+=2;vessel.Rotation_AI();
            CHECK(vessel.IdleTimer==5);
            CHECK(std::abs((vessel.SecondaryFacing.Desired()-bearing).As_Int())<=8192);
            vessel.TarCom=&target;
            vessel.Rotation_AI();
            CHECK(!vessel.IdleTimer.Is_Active());
            CHECK(vessel.PrimaryFacing.Desired()==DirType(bearing.As_Int()-16384));
            CHECK(vessel.SecondaryFacing.Desired()==bearing);
            vessel.NavCom=&cells[1];
            vessel.PrimaryFacing.Set(DirType(bearing.As_Int()+32768));
            const auto aft=vessel.PrimaryFacing.Current();
            vessel.Rotation_AI();
            CHECK(vessel.PrimaryFacing.Desired()==aft);
            CHECK(std::abs((vessel.SecondaryFacing.Desired()-aft).As_Int())<=21845);
            vessel.NavCom=nullptr;vessel.TarCom=nullptr;
            detach(vessel,target);
            std::puts("PASS ship idle clock, symmetric broadside, navigation precedence and turret arc");
        }
        // Exercise the registered DLL through the actual spawn, step, detonation
        // and retirement paths, with a diagonal line of cells across this scene.
        {
            struct Shot final : BulletClass {
                int retired=0;
                bool Mark(MarkType) override { return true; }
                void Delete_Me() override { ++retired; IsActive=false; IsInLimbo=true; }
            };
            CellClass route[3];
            for(int n=8;n<=10;++n) {
                route[n-8].CellID=Cell(n,n);
                CHECK(!Map.Array[n+n*MAP_CELL_W]);
                Map.Array[n+n*MAP_CELL_W]=&route[n-8];
            }
            Actor source(type,*owner),victim(type,*enemy);place(source,0);place(victim,1);
            CHECK(stinger.TrajectoryRanged && !stinger.IsFueled && !stinger.ROT && !stinger.Arming);
            const auto oldActive=GameActive;GameActive=true;
            const Coord muzzle(cells[0].CellID,128);
            const auto launch=[&](Shot& rocket,int range) {
                rocket.Construct(&stinger,&victim,&source,42,&good,100,false);
                rocket.IsActive=true;rocket.WeaponType=&gun;rocket.Range=range;
                ++ScenarioInit;
                CHECK(rocket.Unlimbo(muzzle,TVelocity3D<double>(20.,0.,0.)));
                --ScenarioInit;
                CHECK(rocket.Flow.interceptArmor==1+int(Armor_From_Name("MissileArmor")));
                CHECK(rocket.Flow.interceptHealth==5);
                CHECK(Near(rocket.Velocity.Magnitude(),20.) && rocket.Velocity.Z>17.);
            };
            {
                Shot rocket;
                launch(rocket,2048);
                int peak=muzzle.Z;
                bool diving=false;
                for(int i=1;i<=36 && !rocket.retired;++i) {
                    const double expected=(std::min)(200.,std::hypot(rocket.Velocity.X,
                        rocket.Velocity.Y,rocket.Velocity.Z-6.)+6.);
                    ++Frame;rocket.AI();
                    if(i==1) CHECK(rocket.Range==2028);
                    if(i<=10) CHECK(rocket.Velocity.Z>0.);
                    if(!rocket.retired) CHECK(Near(std::hypot(rocket.Velocity.X,
                        rocket.Velocity.Y,rocket.Velocity.Z),expected));
                    if(rocket.Velocity.Z<0.) diving=true;
                    peak=(std::max)(peak,rocket.PositionCoord.Z);
                }
                CHECK(rocket.retired==1 && diving && peak>375 && peak<420);
                CHECK(rocket.PositionCoord.As_Cell()==cells[1].CellID);
            }
            {
                Shot shortRange;
                launch(shortRange,18);
                ++Frame;shortRange.AI();
                CHECK(shortRange.retired==1 && !shortRange.Range && shortRange.PositionCoord==muzzle);
            }
            {
                Shot incoming;
                launch(incoming,2048);
                const auto fire=[&](int damage,WarheadTypeClass& wh) {
                    Shot counter;
                    counter.Construct(&shotType,&incoming,&victim,damage,&wh,100,false);
                    counter.IsActive=true;counter.IsInLimbo=false;
                    counter.Detonate(incoming.PositionCoord);
                    counter.IsInLimbo=true;
                };
                fire(40,filter);
                CHECK(incoming.Flow.interceptHealth==5 && incoming.Strength==42 && incoming.WeaponType==&gun);
                fire(5,interceptHit);
                CHECK(incoming.Flow.interceptHealth==3 && !incoming.Flow.intercepted);
                CHECK(incoming.WeaponType==&blockedShot && incoming.Warhead==&other && incoming.Strength==32);
                ++Frame;incoming.AI();
                CHECK(!incoming.retired && incoming.PositionCoord.Z>muzzle.Z);
                interceptHit.SpreadFactor=.5f;
                fire(6,interceptHit);
                CHECK(!incoming.Flow.interceptHealth && incoming.Flow.intercepted);
                ++Frame;incoming.AI();
                CHECK(incoming.retired==1);
            }
            GameActive=oldActive;
            for(int n=8;n<=10;++n) Map.Array[n+n*MAP_CELL_W]=nullptr;
            detach(source,victim);
            std::puts("PASS Stinger missile launch, climb, dive, single acceleration, range and armored interception");
        }
