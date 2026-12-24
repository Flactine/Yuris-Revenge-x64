// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/placing_selection.h"
#include "yrpp_legacy_check.h"
#include "jumpjet.h"

namespace PlacementComparison {
namespace S = GameExtensions::Placing::Selection;
using YRppLegacyCheck::Row;

void Check(const PhobosSiteSelectionV1& api) {
    const auto select=api.select;
    Verify(select!=nullptr,"S2 candidate callback exists");
    // Enumerate the four real kinds, three independent exclusion reasons,
    // destination, active motion, positive speed and locomotor intent.
    // The exclusion facts are synthetic normalized inputs. They do not
    // test the host child or CanBeBuiltOn checks that precede selection.
    unsigned differences=0;
    for (unsigned group=0;group<16;++group) {
        Row legacy[32]{};
        PH_SiteOccupantV1 rows[32]{};
        uint32_t native=0;
        for (unsigned i=0;i<32;++i) {
            const int id=int(group*32+i);
            const int kind=id&3;
            const bool child=id&4, buildable=id&8, except=id&16;
            const bool destination=id&32, now=id&64, speed=id&128, moving=id&256;
            legacy[i]={id,kind==YR_TECHNO_INFANTRY,kind==YR_TECHNO_UNIT,child,buildable,except,speed?4:0,moving};
            const uint32_t motion=(destination ? YR_FOOT_HAS_DESTINATION : 0u) | (now ? YR_FOOT_MOVING : 0u);
            rows[i]={kind,motion,uint32_t(child || buildable || except)};
            if (S::Stationary(rows[i])) native|=1u<<i;
        }
        const auto old=YRppLegacyCheck::Select(legacy);
        uint32_t sdk=0;
        Verify(select(32,rows,&sdk)==1,"S2 SDK accepts normalized batch");
        for (unsigned i=0;i<32;++i) {
            const auto& r=legacy[i];
            const bool before=std::find(old.begin(),old.end(),r.id)!=old.end();
            const bool existing=native&(1u<<i), candidate=sdk&(1u<<i);
            const bool eligible=(r.infantry || r.vehicle) && !r.child && !r.buildable && !r.except;
            const bool expectedOld=eligible && !(r.speed>0 && r.moving);
            const bool expectedNow=eligible && !((r.id&32) && (r.id&64));
            if (before!=expectedOld || existing!=expectedNow || candidate!=existing) {
                std::printf("S2 row %d legacy=%d x64=%d SDK=%d\n",r.id,before,existing,candidate);
                Verify(false,"S2 first unexpected selection difference");
            }
            differences+=(before!=existing);
        }
    }
    Verify(differences==12,"S2 512 rows agree with x64; 12 intentional x86 motion differences");
    const PH_SiteOccupantV1 row{YR_TECHNO_UNIT,0,0};
    Verify(S::Checked(nullptr,1,&row,1)==1 &&
        S::Checked([](uint32_t,const PH_SiteOccupantV1*,uint32_t*) {return 0;},1,&row,1)==1 &&
        S::Checked([](uint32_t,const PH_SiteOccupantV1*,uint32_t* bits) {*bits=2;return 1;},1,&row,1)==1 &&
        S::Checked([](uint32_t,const PH_SiteOccupantV1*,uint32_t* bits) {*bits=0;return 1;},1,&row,1)==1,
        "S2 missing, failed, extra-bit or divergent result preserves native mask");

    UnitClass a,b;
    std::vector<FootClass*> output;
    S::Batch batch(&output,select);
    for (int i=0;i<33;++i) batch.Add(i%2 ? &b : &a,row);
    batch.Flush();
    bool ordered=output.size()==33;
    for (size_t i=0;i<output.size();++i) ordered&=output[i]==(i%2 ? &b : &a);
    Verify(ordered,"S2 repeated occupants keep order across a 32+1 split");
}

void Run() {
    auto& host=GameExtensions::GameModule();
    const auto* base=static_cast<const PhobosPlacingV1*>(host.FindService(PH_PLACING_SERVICE,1,sizeof(PhobosPlacingV1)));
    const auto* api=static_cast<const PhobosSiteSelectionV1*>(host.FindService(PH_PLACING_SERVICE,1,sizeof(PhobosSiteSelectionV1)));
    if (api) {
        Verify(base && base->struct_size>=sizeof(*api) && static_cast<const void*>(api)==base,"S2 table prefix");
        Check(*api);
    } else {
        Verify(base && base->struct_size<sizeof(PhobosSiteSelectionV1),"S2 short table keeps native filter");
    }
    const auto valid=[](const std::vector<uint32_t>& destinations) {
        std::vector<uint32_t> offsets{0,2,3};
        return S::ValidAssignment(offsets,{0,1,1},destinations,3);
    };
    Verify(valid({0,1}) && !valid({1,1}) && !valid({0,0}) && !valid({2,1}) &&
        !valid({3,1}) && !valid({0,UINT32_MAX}) && !valid({0}),
        "S2 reject duplicate, unreachable, out-of-range and incomplete assignments before commit");
}
} // namespace PlacementComparison
