// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace DA=GameExtensions::Battle::DeathArt;
    UnitTypeClass dying("B_B3_DEATH");
    dying.MaxStrength=100;
    dying.MinDebris=dying.MaxDebris=5;
    dying.DebrisTypes.Add(&debris);
    Actor casualty;
    casualty.Class=&dying;
    casualty.House=&player;
    casualty.IsActive=true;
    casualty.IsInLimbo=false;
    casualty.Strength=100;
    casualty.Set_Coord(origin);
    CHECK(DA::Fragments(casualty)==3 && VoxelAnims.Count()==nv+2);
    while (VoxelAnims.Count()>nv) delete VoxelAnims[nv];
    dying.MinDebris=dying.MaxDebris=1;
    CHECK(DA::Fragments(casualty)==0 && VoxelAnims.Count()==nv+1);
    delete VoxelAnims[nv];
    dying.DestroyAnim.Add(&fx);
    dying.DestroyAnim.Add(&smallFx);
    DA::Destroy(casualty);
    CHECK(Anims.Count()==n+1 && Anims[n]->Type==&smallFx && Anims[n]->Owner==&player);
    clearArt();
    AnimTypeClass unfold("B_UNFOLD");
    unfold.End=9;
    unfold.LoopEnd=5;
    unfold.Normalized=true;
    unfold.Rate=4;
    dying.DeployingAnim=&unfold;
    CHECK(DA::Playback(casualty,false)==1 && DA::Playback(casualty,true)==2);
    auto* reverse=new AnimClass(&unfold,origin,0,1,ShapeFlags_Type(0x600),0,true);
    CHECK(DA::DurationFrames(*reverse)==4 && reverse->Animation.Fetch_Stage()==4 &&
        reverse->Animation.Fetch_Step()<0);
    clearArt();
    dying.DeployingAnim=nullptr;
    CHECK(!DA::Playback(casualty,true));
}
