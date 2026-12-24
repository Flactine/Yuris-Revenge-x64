// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace PF=GameExtensions::Battle::PreFire;
    WeaponTypeClass waitGun("B_B3_WAIT");
    waitGun.Bullet=&projectile;
    waitGun.WarheadPtr=&wh;
    const int old=gunner.BurstIndex;
    armed.Weapons[0].Weapon=&waitGun;
    gunner.BurstIndex=1;
    CHECK(PF::Gate(gunner,&actor,0,1)==1);
    {
        PF::Launch outer(gunner,0);
        CHECK(PF::Launch::Checked(gunner,gunner.TarCom,0));
        { PF::Launch inner(gunner,1); CHECK(!PF::Launch::Checked(gunner,gunner.TarCom,0)); }
        CHECK(PF::Launch::Checked(gunner,gunner.TarCom,0));
        gunner.BurstIndex=2;
        CHECK(!PF::Launch::Checked(gunner,gunner.TarCom,0));
    }
    CHECK(PF::Gate(gunner,&actor,0,2)==2);
    gunner.BurstIndex=3;
    CHECK(!PF::Gate(gunner,&actor,0,3) && !PF::Gate(gunner,nullptr,0,3));
    AnimTypeClass waitArt("B_B3_WAITART");
    waitArt.LoopEnd=waitArt.End=8;
    WeaponTypeClass startGun("B_B3_START");
    startGun.Bullet=&projectile;
    startGun.WarheadPtr=&wh;
    startGun.Burst=2;
    armed.Weapons[0].Weapon=&startGun;
    const int count3=Anims.Count();
    gunner.TarCom=&actor;
    gunner.BurstIndex=0;
    CHECK(!gunner.TechnoClass::Fire_At(&actor,0));
    CHECK(Anims.Count()==count3+1);
    auto* pending3=Anims[count3];
    CHECK(pending3->OwnerObject==&gunner && pending3->AnimationInvoker==&gunner);
    YR_ObjectRefV1 key3{};
    CHECK(GameExtensions::References::Find(YR_REF_ANIM,pending3->Fetch_ID(),&key3));
    auto wrong3=key3;
    ++wrong3.generation;
    CHECK(!GameExtensions::References::Resolve(wrong3));
    gunner.TechnoClass::Assign_Target(nullptr);
    CHECK(!GameExtensions::References::Resolve(key3));
    Process_Deferred_Deletion();
    CHECK(Anims.Count()==count3);
    CHECK(PF::Gate(gunner,&actor,0,1)==2 && Anims.Count()==count3+1);
    gunner.BurstIndex=1;
    CHECK(!PF::Gate(gunner,&actor,0,1));
    Process_Deferred_Deletion();
    CHECK(Anims.Count()==count3);
    gunner.BurstIndex=old;
    armed.Weapons[0].Weapon=&mainGun;
}
