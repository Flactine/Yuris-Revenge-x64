// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "battle_assets.h"
#include "audbag.h"
#include "ccfile.h"
#include "ccini.h"
#include "filesystem.h"
#include "msanim.h"
#include "debug_log.h"
#include <algorithm>
#include <memory>

extern CCINIClass RA2MDINI;
extern SHPReference* SHPHead;

namespace YR::BattleAssets {
namespace {
size_t Available() noexcept
{
    MEMORYSTATUSEX status{};
    status.dwLength = sizeof(status);
    if (!GlobalMemoryStatusEx(&status)) return 0;
    return (std::min)(status.ullAvailPhys, status.ullAvailPageFile);
}

// Warm the existing references, including theater-specific shapes. Calling
// type-level loaders here would also initialize rules such as buildup times.
void WarmShape(SHPReference& ref, Budget& budget, Counts& count)
{
    if (ref.Loaded) { ++count.resident; return; }
    if (!ref.Filename || ref.Count <= 0 || ref.Data) { ++count.failed; return; }
    const size_t minimum = sizeof(SHPStruct) + sizeof(SHPFrame) * ref.Count;
    if (budget.remaining < minimum) { ++count.skipped; return; }
    CCFileClass file(ref.Filename);
    if (!file.Is_Available(0) || !file.Open(FileClass::READ)) { ++count.failed; return; }
    const int size = file.Size();
    if (size < 0 || size_t(size) < minimum) {
        ++count.failed;
        return;
    }
    if (!budget.Fits(size)) { ++count.skipped; return; }
    std::unique_ptr<char[]> payload(new char[size]);
    if (file.Read(payload.get(), size) != size) { ++count.failed; return; }
    const auto shape = reinterpret_cast<SHPStruct*>(payload.get());
    if (shape->Flags == -1 || shape->Width != ref.Width || shape->Height != ref.Height ||
            shape->Count != ref.Count) {
        ++count.failed;
        return;
    }
    // SHPStruct::Unload owns the same char[] as Load_Alloc_Data on a normal miss.
    ref.Data = reinterpret_cast<SHPStruct*>(payload.release());
    ref.Loaded = true;
    budget.Charge(size, count);
}
}

bool Budget::Fits(size_t bytes) noexcept
{
    if (!bytes || bytes > remaining) return false;
    if (bytes >= 16 * MiB || sinceCheck >= 16 * MiB) {
        remaining = (std::min)(remaining, Allowance(Available(), 0));
        sinceCheck = 0;
    }
    return bytes <= remaining;
}

void WarmShapes(Budget& budget, Counts& count) noexcept
{
    for (auto* ref = SHPHead; ref; ref = ref->Next) {
        try {
            WarmShape(*ref, budget, count);
        } catch (const std::bad_alloc&) {
            ++count.failed;
            budget.remaining = 0;
        }
    }
}

void Prepare()
{
    if (!RA2MDINI.Get_Bool("Options", "PreloadBattleAssets", true)) {
        DebugLog::Write("battle-assets: enabled=0");
        return;
    }
    const auto start = GetTickCount64();
    const int cap = RA2MDINI.Get_Int("Options", "PreloadBattleAssets.MaxMB", 0);
    const size_t limit = Allowance(Available(), cap);
    Budget budget{limit};
    Counts shp, bag, loose;
    // These are registered by draw functions on their first encounter, after
    // scenario initialization. Resolve only the names they already use. The
    // normal file cache reuses existing entries and ignores absent optional art.
    if (limit) {
        try {
            for (auto name : {"SHROUD.SHP", "FOG.SHP", "OREGATH.SHP", "FLAGFLY.SHP",
                    "POD.SHP", "INFSHDW.SHP", "PBEACON.SHP", "RDRBEACN.SHP"})
                FileSystem::LoadFile(name, false);
        } catch (const std::bad_alloc&) {
            ++shp.failed;
            budget.remaining = 0;
        }
    }
    WarmShapes(budget, shp);
    const auto art = GetTickCount64();
    if (auto* bank = AudioIDXData::Instance) WarmSounds(*bank, budget, bag, loose);
    const auto audio = GetTickCount64();
    Counts depth;
#if defined(YR_X64_DX11)
    if (budget.remaining) YR::Display::WarmBuildingDepth(budget, depth);
#endif
    const auto end = GetTickCount64();
    DebugLog::Write("battle-assets: enabled=1 limit_bytes=%zu added_bytes=%zu elapsed_ms=%llu art_ms=%llu audio_ms=%llu depth_ms=%llu "
        "shp=%u shp_ready=%u shp_bytes=%zu shp_skipped=%u shp_failed=%u "
        "bag=%u bag_ready=%u bag_bytes=%zu bag_skipped=%u bag_failed=%u "
        "loose=%u loose_ready=%u loose_bytes=%zu loose_skipped=%u loose_failed=%u "
        "depth_bytes=%zu depth_skipped=%u depth_failed=%u",
        limit, shp.bytes + bag.bytes + loose.bytes + depth.bytes, end-start, art-start, audio-art, end-audio,
        shp.loaded, shp.resident, shp.bytes, shp.skipped, shp.failed,
        bag.loaded, bag.resident, bag.bytes, bag.skipped, bag.failed,
        loose.loaded, loose.resident, loose.bytes, loose.skipped, loose.failed,
        depth.bytes, depth.skipped, depth.failed);
}

void Clear() noexcept
{
    // Delete_All_Objects calls SHPUnloadAll at this same boundary.
    if (auto* bank = AudioIDXData::Instance) ReleaseSounds(*bank);
}
}
