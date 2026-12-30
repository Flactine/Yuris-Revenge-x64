// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/hit_intake.h"

static void CheckHitIntake()
{
    using Intake=YR::ECS::HitIntake;
    using Route=Intake::Route;
    struct Hit {
        std::string calls;
        char abort=0;
        bool immune=false,relative=true,evade=false;
        int scaled=0,converted=0,contact=0;
        bool Step(char phase) {calls+=phase;return phase!=abort;}
        bool Policy(int) {return Step('p');}
        void Preview(int) {Step('v');}
        bool PayloadImmune(int) {Step('m');return immune;}
        void Timing(int) {Step('t');}
        bool Infiltrate() {return Step('i');}
        bool AffectsHouse() {return Step('h');}
        bool Relative() const {return relative;}
        int Scale(int n) {Step('s');return n*2;}
        int Convert(int n) {Step('r');return n+1;}
        bool Observe(int& n,int raw) {
            scaled=raw;converted=n;
            if (evade) n=0;
            return Step('o');
        }
        bool Critical(int) {return Step('c');}
        bool Attach() {return Step('a');}
        int Directional(int n) {Step('d');return n-3;}
        void Contact(int n) {Step('k');contact=n;}
        int Modify(int n) {Step('f');return n/2;}
        double Rebate() {Step('b');return 1.5;}
    } unit;
    Intake ordinary{false},forced{true};
    int n=10;
    Check(ordinary.Admit(unit,n)==Route::Accept && unit.calls=="pvmtih" && n==10,
        "E8 admission applies policy and preview, payload filter, timing, spy then house gate");
    Check(ordinary.Receive(unit,n) && ordinary.relative && unit.scaled==20 && unit.converted==21 &&
        n==21 && unit.calls=="pvmtihsroca","E8 scale and relative conversion precede observation, critical and attach");
    Check(ordinary.Prepare(unit,n)==1.5 && unit.contact==18 && n==9 && unit.calls=="pvmtihsrocadkfb",
        "E8 directional contact ammo, final damage, rebate quote precede hull commit");
    unit={};unit.abort='p';n=10;
    Check(forced.Admit(unit,n)==Route::Blocked && !n && unit.calls=="p",
        "E8 forced recipient veto stops even the combat preview");
    unit={};unit.immune=true;n=10;
    Check(ordinary.Admit(unit,n)==Route::Blocked && !n && unit.calls=="pvm",
        "E8 payload immunity precedes relative damage and spy contact");
    unit={};unit.abort='i';n=0;
    Check(ordinary.Admit(unit,n)==Route::Removed && unit.calls=="pvmti",
        "E8 zero-damage infiltration removal stops before house lookup");
    unit={};unit.abort='h';n=-3;
    Check(ordinary.Admit(unit,n)==Route::Blocked && !n && unit.calls=="pvmtih",
        "E8 house veto after spy contact still cancels healing");
    unit={};n=10;
    Check(forced.Admit(unit,n)==Route::Accept && forced.Receive(unit,n) &&
        !forced.relative && unit.scaled==20 && unit.converted==20 &&
        forced.Prepare(unit,n)==0. && unit.calls=="pvmisocadkf",
        "E8 forced route skips target timing, house, relative and rebate while preserving contact hooks");
    unit={};unit.evade=true;n=10;
    Check(ordinary.Receive(unit,n) && !n && unit.calls=="sroa",
        "E8 evasion cancels direct critical without suppressing attach effects");
    unit={};unit.abort='o';n=10;
    Check(!ordinary.Receive(unit,n) && unit.calls=="sro",
        "E8 shared-hit death stops before a critical or a new attached effect");
    unit={};unit.abort='c';n=10;
    Check(!ordinary.Receive(unit,n) && unit.calls=="sroc",
        "E8 critical death suppresses the later attach");
    unit={};unit.abort='a';n=10;
    Check(!ordinary.Receive(unit,n) && unit.calls=="sroca",
        "E8 attach removal stops before armor and hull");
}
