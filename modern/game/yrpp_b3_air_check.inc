// SPDX-License-Identifier: GPL-3.0-or-later
{
    namespace Air=GameExtensions::Battle::AirArt;
    const auto seed=Scen->RandomNumber.Diagnostic_State_Hash();
    CHECK(!Air::Select(actor,&attacker,2,&fx));
    CHECK(Air::Select(actor,nullptr,1,&fx)==&fx);
    CHECK(Air::Draw(actor,1,-1)==0);
    CHECK(Air::Draw(actor,2,777)==123 && Air::Draw(actor,2,778)==778);
    CHECK(Air::Draw(actor,3,-2,77)==smallFx.Fetch_Heap_ID());
    CHECK(Air::Draw(actor,4,1,77,0,2,3)==2 && Air::Draw(actor,4,1,77,0,3,3)==1);
    const int walked=actor.TotalFramesWalked;
    actor.TotalFramesWalked=19;
    CHECK(Air::Draw(actor,4,-1,78,73,4,64)==32+int((uint32_t(Frame)+19)%8u));
    actor.TotalFramesWalked=walked;
    CHECK(Scen->RandomNumber.Diagnostic_State_Hash()==seed);
    const bool limbo=actor.IsInLimbo;
    actor.IsInLimbo=true;
    CHECK(Air::Select(actor,&attacker,2,&fx)==&fx && Air::Draw(actor,1,-1)==-1);
    actor.IsInLimbo=limbo;
}
