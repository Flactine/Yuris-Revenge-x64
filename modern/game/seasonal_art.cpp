// SPDX-License-Identifier: GPL-3.0-or-later
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "game/seasonal_frame.h"
#include "display/render_budget.h"
#include "game/common_scenario.h"
#include "building.h"
#include "fog.h"
#include "animtype.h"
#include "scenario.h"
#include "ccfile.h"
#include "ccini.h"
#include "_rules.h"
#include "msanim.h"
#include <array>
#include <string>
#include <map>
#include <tuple>

namespace YR::Display {
namespace {
using namespace Seasonal;
static_assert(offsetof(FoggedObjectClass, ArtCompletion) == offsetof(FoggedObjectClass, CanDraw)+1);
static_assert(sizeof(FoggedObjectClass) == offsetof(FoggedObjectClass, CanDraw)+8);
static_assert(offsetof(BuildingClass, ArtCompletion) == offsetof(BuildingClass, RequiresDamageFires)+1);
static_assert(offsetof(BuildingClass, Upgrades) == offsetof(BuildingClass, RequiresDamageFires)+8);

enum class Part { Body, Bib, Make, Door, Under, Roof, RoofUnder, Deploy, Animation };
using SheetKey = std::pair<std::uintptr_t, Part>;
struct Sheet {
    std::vector<Byte> warm, snow;
    std::size_t Size() const noexcept { return warm.capacity() + snow.capacity(); }
};
struct Variant {
    std::shared_ptr<const SeasonalFrame> data;
    std::size_t Size() const noexcept { return data ? data->rle.capacity() : 0; }
};

// Share one decoded result across all instances at the same stage. Bound
// both large allocations and negative entries for missing/incompatible art.
template<class K, class V, unsigned Limit>
struct Cache {
    struct Entry { V value; std::uint64_t used; };
    std::map<K, Entry> entries;
    std::size_t bytes{};
    std::uint64_t now{};
    template<class Create>
    const V& Get(const K& key, Create make) {
        if (const auto found = entries.find(key); found != entries.end()) {
            found->second.used = ++now;
            return found->second.value;
        }
        V next = make();
        const auto size = next.Size();
        while (!entries.empty() && (entries.size() >= Limit || bytes + size > 16u*1024*1024)) {
            const auto oldest = std::min_element(entries.begin(), entries.end(),
                [](const auto& a, const auto& b) { return a.second.used < b.second.used; });
            bytes -= oldest->second.value.Size();
            entries.erase(oldest);
        }
        auto added = entries.emplace(key, Entry{std::move(next), ++now});
        bytes += size;
        return added.first->second.value;
    }
};
thread_local Cache<SheetKey,Sheet,256> sheets;
thread_local Cache<std::tuple<SheetKey,int,unsigned>,Variant,512> variants;

std::vector<Byte> ReadArt(const std::string& name) {
    CCFileClass file(name.c_str());
    if (!file.Is_Available() || !file.Open()) return {};
    const int size = file.Size();
    if (size < 32 || size > MaxAsset) return {};
    std::vector<Byte> bytes(size);
    if (file.Read(bytes.data(),size) != size) return {};
    return bytes;
}

Sheet LoadSheet(const BuildingTypeClass& type, const AnimTypeClass* anim, Part part, unsigned count) {
    std::string name;
    if (part == Part::Body) {
        const auto n = strnlen(type.TheaterImageFile, sizeof(type.TheaterImageFile));
        if (n == sizeof(type.TheaterImageFile)) return {};
        if (!n && type.IsTheater) name = std::string(type.Graphic_Name()) + ".SNO";
        else name.assign(type.TheaterImageFile,n);
    } else if (part == Part::Animation) {
        if (!anim || (!anim->IsNewTheater && !anim->IsTheater)) return {};
        if (anim->IsTheater) name = std::string(anim->Name()) + ".SNO";
        else name = std::string(*anim->GraphicName ? anim->Graphic_Name() : anim->Name()) + ".SHP";
    } else if (part == Part::Make) {
        name = std::string(static_cast<const char*>(type.BuildupFilename)) + ".SHP";
    } else {
        const auto key = part == Part::Bib ? "BibShape" : part == Part::Door ? "DoorAnim" :
            part == Part::Under ? "UnderDoorAnim" : part == Part::Roof ? "RoofDeployingAnim" :
            part == Part::RoofUnder ? "UnderRoofDoorAnim" : "DeployingAnim";
        char value[64]{};
        ArtINI.Get_String(type.Graphic_Name(),key,"",value,sizeof(value));
        if (!*value) return {};
        name = std::string(value) + ".SHP";
    }
    if (name.size() < 6 || name.size() > 68 || name.find_first_of("/\\:") != std::string::npos) return {};
    for (char& c : name) if (c >= 'a' && c <= 'z') c -= 'a'-'A';
    const bool suffix = name.ends_with(".SNO");
    if (!suffix) {
        if (!name.ends_with(".SHP") || (name[1]!='A' && name[1]!='T')) return {};
        name[1] = 'A';
    }
    Sheet pair;
    pair.snow = ReadArt(name);
    if (!Header(pair.snow,count)) return {};
    if (suffix) name.replace(name.size()-3,3,"TEM");
    else name[1] = 'T';
    pair.warm = ReadArt(name);
    if (!suffix && pair.warm.empty()) {
        name[1] = 'G';
        pair.warm = ReadArt(name);
    }
    if (!Header(pair.warm,count) || pair.snow == pair.warm) return {};
    return pair;
}

bool Enabled() noexcept {
    return seasonalClock.owner && YR::Display::renderBudget.Enhancements() && Scen && Scen->Theater == THEATER_SNOW &&
        YR::Common::Scenario().phase == YR::Common::Phase::Running;
}
}

void Clear_Seasonal_Art() noexcept {
    variants = {};
    sheets = {};
}

SeasonalScope::SeasonalScope(const BuildingClass* owner, const AnimTypeClass* animation) noexcept {
    if (owner && Enabled()) {
        type = owner->Class;
        anim = animation;
        stage = seasonalClock.Stage(owner->ArtCompletion, Frame, !owner->ActuallyPlacedOnMap);
    }
    current = type && stage < SeasonalClock::Native ? this : nullptr;
}

SeasonalScope::SeasonalScope(const BuildingTypeClass* building, const CompletionStamp& stamp,
                             const AnimTypeClass* animation, bool buildup) noexcept
    : type(building), anim(animation), frozenBuildup(buildup) {
    if (type && Enabled()) stage = seasonalClock.Stage(stamp, Frame);
    current = type && stage < SeasonalClock::Native ? this : nullptr;
}

std::shared_ptr<const SeasonalFrame> SeasonalScope::Select(const void* image,
        const SHPStruct& native, int frame) const noexcept {
    if (!image || frame < 0 || frame >= native.Count) return {};
    Part part;
    if (anim) {
        if (image != anim->ImageData) return {};
        part = Part::Animation;
    } else if (frozenBuildup) part = Part::Make;
    else if (image == type->ImageData) part = Part::Body;
    else if (image == type->BibShape) part = Part::Bib;
    else if (image == type->BuildupData) part = Part::Make;
    else if (image == type->DoorAnim) part = Part::Door;
    else if (image == type->UnderDoorAnim) part = Part::Under;
    else if (image == type->RoofDeployingAnim) part = Part::Roof;
    else if (image == type->UnderRoofDoorAnim) part = Part::RoofUnder;
    else if (image == type->DeployingAnim) part = Part::Deploy;
    else return {};
    const SheetKey key{anim ? reinterpret_cast<std::uintptr_t>(anim) :
                              reinterpret_cast<std::uintptr_t>(type),part};
    try {
        const auto& pair = sheets.Get(key,[&] { return LoadSheet(*type,anim,part,native.Count); });
        if (pair.warm.empty() || Word(pair.snow,2) != unsigned(native.Width) ||
            Word(pair.snow,4) != unsigned(native.Height) || Word(pair.snow,6) != unsigned(native.Count)) return {};
        const auto at = 8 + 24*frame;
        const auto bounds = native.GetFrameBounds(frame);
        if (Word(pair.snow,at) != unsigned(bounds.X) || Word(pair.snow,at+2) != unsigned(bounds.Y) ||
            Word(pair.snow,at+4) != unsigned(bounds.Width) || Word(pair.snow,at+6) != unsigned(bounds.Height)) return {};
        return variants.Get({key,frame,stage},[&] {
            return Variant{Blend(pair.warm,pair.snow,native.Count,frame,stage)};
        }).data;
    } catch (...) {
        return {};
    }
}
} // namespace YR::Display
