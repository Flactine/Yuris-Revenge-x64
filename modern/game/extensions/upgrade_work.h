// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "upgrade_policy.h"
#include <cstdint>
class BuildingClass;
class HouseClass;
class BuildingTypeClass;
namespace GameExtensions::UpgradeWork {
// Native image. The default constructor initializes fresh buildings only.
struct Work {
    int type,owner,paid,cost,elapsed,frames,delay,cursor;
    uint64_t approved;
    bool Valid() const {
        if (delay< -1 || cursor<0 || cursor>64 || type< -1) return false;
        if (type==-1) return !paid && !cost && !elapsed && !frames;
        return owner>=0 && frames>0 && elapsed>=0 && elapsed<=frames && cost>=0 &&
            paid==int64_t(cost)*elapsed/frames;
    }
    int Due() const {
        return elapsed<frames ? int(int64_t(cost)*(elapsed+1)/frames)-paid : 0;
    }
};
inline constexpr Work fresh{-1,-1,0,0,0,0,-1,0,0};
inline bool enabled{};
void Clear();
void Configure(const YR_SidebarConfigV2&,YR_EntryExistsV1,const BuildingTypeClass&);
void Finalize();
const YR_HubLayoutV1* HubLayout(const BuildingTypeClass*);
bool Hidden(int);
// Borrowed synchronous projection of the AI combat lane; no factory or payment.
const BuildingTypeClass* DefenseProduct(const HouseClass&,int* progress=nullptr);
bool DefenseReserved(HouseClass&);
void Tick(BuildingClass&);
void Cancel(BuildingClass&,bool refund);
struct Row { int x{},y{},count{}; };
Row Options(const BuildingClass&);
const BuildingTypeClass* Option(const BuildingClass&,int);
bool Choose(BuildingClass&,int,bool);
}
