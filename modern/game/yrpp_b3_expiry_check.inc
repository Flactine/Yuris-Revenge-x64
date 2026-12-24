// SPDX-License-Identifier: GPL-3.0-or-later
{
    AnimTypeClass burn("B_BURN");
    burn.End=burn.LoopEnd=2;
    burn.Scorch=true;
    auto startBurn=[&]() {
        auto* a=new AnimClass(&burn,origin);
        a->Owner=actor.House;
        B::BindInvoker(*a,&actor);
        a->Attach_To(&actor);
        a->SkipProcessOnce=false;
        a->Animation.Set_Rate(1);
        a->Animation.Set_Stage(1);
        a->Animation.Timer=0;
        a->RemainingIterations=1;
        return a;
    };
    auto* flame=startBurn();
    flame->RemainingIterations=2;
    flame->AI();
    CHECK(Anims.Count()==n+1 && flame->RemainingIterations==1);
    flame->Animation.Set_Stage(1);
    flame->Animation.Timer=0;
    flame->AI();
    Process_Deferred_Deletion();
    CHECK(Anims.Count()==n+1 && Anims[n]->Type==&smallFx &&
        Anims[n]->OwnerObject==&actor && Anims[n]->AnimationInvoker==&actor &&
        Anims[n]->Owner==actor.House);
    clearArt();
    burn.Flamer=true;
    flame=startBurn();
    const auto beforeBurn=Scen->RandomNumber.Diagnostic_State_Hash();
    flame->AI();
    Process_Deferred_Deletion();
    CHECK(Anims.Count()==n && Scen->RandomNumber.Diagnostic_State_Hash()==beforeBurn);
    burn.Flamer=false;
    flame=startBurn();
    flame->UnableToContinue=true;
    flame->AI();
    Process_Deferred_Deletion();
    CHECK(Anims.Count()==n);
}
