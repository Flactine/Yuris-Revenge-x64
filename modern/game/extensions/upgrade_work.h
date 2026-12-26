// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "upgrade_policy.h"
#include <cstdint>
class BuildingClass;
class HouseClass;
struct IStream;
class BuildingTypeClass;
namespace GameExtensions::UpgradeWork {
// Native image. The default constructor initializes fresh buildings only.
struct Work {
    int type,owner,paid,cost,elapsed,frames,delay,cursor;
    uint64_t approved;
    // 0 unbound, -1 legacy selection, -2 rejected after a decision, >0 sampled count.
    int batch;
    bool Valid() const {
        if (batch< -2 || batch>YR_UPGRADE_BATCH_LIMIT || (batch>0 && (approved || cursor>batch || delay<0))) return false;
        if (delay< -1 || cursor<0 || cursor>YR_UPGRADE_BATCH_LIMIT || (cursor>64 && approved) || type< -1) return false;
        if (type==-1) return !paid && !cost && !elapsed && !frames;
        return owner>=0 && frames>0 && elapsed>=0 && elapsed<=frames && cost>=0 &&
            paid==int64_t(cost)*elapsed/frames;
    }
    int Due() const {
        return elapsed<frames ? int(int64_t(cost)*(elapsed+1)/frames)-paid : 0;
    }
};
inline constexpr Work fresh{-1,-1,0,0,0,0,-1,0,0,0};
inline bool enabled{};
void Clear();
void Forget(const BuildingClass&);
long SaveBatch(const BuildingClass&,IStream*);
long LoadBatch(const BuildingClass&,IStream*);
bool RestoreBatches();
void DiscardBatches();
int Page(int count,int capacity,int& page,int& pages,int& offset);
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
bool CardBuildable(BuildingClass&,const BuildingTypeClass&);
Row Options(const BuildingClass&);
const BuildingTypeClass* Option(const BuildingClass&,int);
bool Choose(BuildingClass&,int,bool);
}
