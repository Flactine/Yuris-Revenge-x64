// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "techno_policy.h"
#include "drop_crate.h"
#include "build_limits.h"
#include "map_rules.h"
#include "ai_conditions.h"
#include "script_lists.h"
#include "service_lookup.h"
#include "game/recording_rules.h"
#include "game/spawn.h"
#include "persistence/policy_block.h"
#include "session.h"
#include "infatype.h"
#include "unittype.h"
#include "airctype.h"
#include "builtype.h"
#include "game/common_counts.h"
#include "globals.h"
#include <vector>

namespace GameExtensions {
namespace {
struct Entry {
    int id;
    unsigned flags;
};
struct Catalog {
    std::vector<Entry> types[4];
    TechnoRuleSummary summary{};
    uint64_t revision{};
    bool building{}, ready{}, network{}, confirmed{}, playback{}, crates{};
};
Catalog rules;
bool Current() noexcept
{
    return rules.ready && rules.revision == GameModule().ServiceRevision();
}

bool Enabled() noexcept
{
    if (!Current()) return false;
    if (rules.network) return rules.confirmed && Session.Type == GAME_IPX && !Session.Play;
    if (Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH) return false;
    if (Session.Play || rules.playback) return Session.Play && rules.playback && YR::Recording::Accept(rules.summary);
    return !Session.Record || YR::Recording::Capturing();
}
constexpr uint32_t supported = PH_NO_MANUAL_MOVE | PH_NO_MANUAL_EJECT | PH_NO_AUTO_FIRE_AI |
    PH_DEPLOY_SKIP_PASSENGER_UNLOAD | PH_DEPLOY_NO_PASSENGER;

const PhobosTechnoPolicyV1* Api()
{
    return Lookup<PhobosTechnoPolicyV1>(PH_TECHNO_POLICY_SERVICE,1);
}

// Do not expose local UIMD/RA2MD, translated strings, player side or art to
// simulation rules. The original reader and its map live only for this pass.
int32_t __cdecl Read(void* context, uint32_t source, const char* section, const char* key,
    char* buffer, uint32_t length)
{
    if (buffer && length) buffer[0] = 0;
    if (source != YR_INI_RULES && source != YR_INI_MAP) return 0;
    const auto& cfg = *static_cast<const YR_SidebarConfigV2*>(context);
    return cfg.read(cfg.context,source,section,key,buffer,length);
}

// Canonical little-endian bytes, not struct padding, transient object IDs or
// pointers. TechnoTypes order is native registration order for a new match.
void Byte(uint8_t value)
{
    rules.summary.digest = (rules.summary.digest ^ value) * 1099511628211ull;
}
void Word(uint32_t value)
{
    Byte(uint8_t(value)); Byte(uint8_t(value >> 8)); Byte(uint8_t(value >> 16)); Byte(uint8_t(value >> 24));
}
}

namespace TechnoPolicy {
bool Available()
{
    const auto* api = Api();
    return api && api->semantics == 1 && api->configure_type;
}
bool Authorized() noexcept { return Enabled(); }
void Clear() { MapRules::Clear(); rules = {}; }

bool Begin()
{
    if (!Available()) return false;
    if (NativeSave::restoringPolicy && !NativeSave::restoringPolicy->header.semantics) return false;
    rules.network = Session.Type == GAME_IPX && YR::Spawn::NetworkConfig() && !Session.Play;
    if (!rules.network) {
        if (Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH) return false;
        rules.playback = Session.Play;
        if (Session.Play ? !YR::Recording::Preparing() : Session.Record && !YR::Recording::Capturing())
            return false;
    }
    rules.revision = GameModule().ServiceRevision();
    rules.types[YR_TECHNO_INFANTRY].resize(InfantryTypes.Count());
    rules.types[YR_TECHNO_UNIT].resize(UnitTypes.Count());
    rules.types[YR_TECHNO_AIRCRAFT].resize(AircraftTypes.Count());
    rules.types[YR_TECHNO_BUILDING].resize(BuildingTypes.Count());
    rules.summary = {Api()->semantics,0,0,14695981039346656037ull};
    Word(rules.summary.semantics);
    rules.crates = NativeSave::VariableVersion() >= 20;
    rules.building = true;
    return true;
}

void ConfirmNetwork() noexcept
{
    if (Current() && rules.network && Session.Type == GAME_IPX) rules.confirmed = true;
}

void Configure(const YR_SidebarConfigV2& config, const TechnoTypeClass& type)
{
    if (!rules.building) return;
    const auto key = YR::Common::TypeKey::From(type);
    const int slot = key.UnscoredIndex();
    if (slot < 0 || !config.read) return;
    const int kind = slot % 4;
    auto& list = rules.types[kind];
    if (unsigned(key.id) >= list.size()) return;
    auto view = config;
    const YR_SidebarConfigV2 input{"",&view,Read,nullptr};
    const auto* snapshot = NativeSave::restoringPolicy;
    auto flags = snapshot ? snapshot->data[snapshot->Offset(kind) + key.id].flags :
        Api()->configure_type(&input,kind,type.Name()) & supported;
    if (!snapshot && rules.crates) {
        char value[48]{};
        int drop = -1;
        if (input.read(input.context,YR_INI_MAP,type.Name(),"DropCrate",value,sizeof(value)) > 0)
            drop = DropCrate::Parse(value);
        if (drop < 0 && input.read(input.context,YR_INI_RULES,type.Name(),"DropCrate",value,sizeof(value)) > 0)
            drop = DropCrate::Parse(value);
        if (drop >= 0) flags |= unsigned(drop + 1) << NativeSave::DropShift;
    }
    BuildLimits::Register(type,slot);
    list[key.id] = {type.Fetch_ID(),flags};
    ++rules.summary.types;
    rules.summary.features |= flags & supported;
    if (flags & NativeSave::DropMask) rules.summary.features |= PH_HAS_DROP_CRATE;
    Word(uint32_t(slot));
    // One pass over each type ID during configuration only.
    for (const char* p = type.Name(); *p; ++p)
        Byte(uint8_t(*p >= 'a' && *p <= 'z' ? *p - 'a' + 'A' : *p));
    Byte(0);
    Word(flags);
}

void Finalize()
{
    if (!rules.building) return;
    if (const uint64_t groups=BuildLimits::Finalize()) {
        Word(uint32_t(groups));
        Word(uint32_t(groups>>32));
    }
    Word(rules.summary.types);
    const uint64_t digest = MapRules::Digest();
    Word(uint32_t(digest));
    Word(uint32_t(digest >> 32));
    rules.building = false;
    rules.ready = true;
}
}

static unsigned TypeFlags(const TechnoTypeClass* type, unsigned any) noexcept
{
    if (!type || !rules.ready || !(rules.summary.features & any) || !Enabled()) return 0;
    const auto key = YR::Common::TypeKey::From(*type);
    const int slot = key.UnscoredIndex();
    if (slot < 0) return 0;
    const auto& list = rules.types[slot % 4];
    if (unsigned(key.id) >= list.size()) return 0;
    const auto& entry = list[key.id];
    return entry.id == type->Fetch_ID() ? entry.flags : 0;
}

bool TechnoFlag(const TechnoTypeClass* type, unsigned any) noexcept
{
    return (TypeFlags(type,any) & any) != 0;
}

int DropCrate::Default(const TechnoTypeClass* type) noexcept
{
    return int((TypeFlags(type,PH_HAS_DROP_CRATE) & NativeSave::DropMask) >> NativeSave::DropShift) - 1;
}

TechnoRuleSummary TechnoRules() noexcept
{
    // Pending rules may be compared but cannot be executed until confirmed.
    return Current() ? rules.summary : TechnoRuleSummary{};
}
}
// The category arrays are the saved type registries. They can be restored
// in a different order from the combined TechnoTypes list.
namespace NativeSave {
uint32_t PolicyVersion()
{
    return GameExtensions::TechnoPolicy::Available() ? 1u : 0u;
}

namespace {
template<class F> bool VisitPolicyTypes(F&& visit)
{
    return visit(YR_TECHNO_INFANTRY,InfantryTypes) && visit(YR_TECHNO_UNIT,UnitTypes) &&
        visit(YR_TECHNO_AIRCRAFT,AircraftTypes) && visit(YR_TECHNO_BUILDING,BuildingTypes);
}
}

bool CapturePolicy(PolicyBlock& block)
{
    block = {};
    const auto& catalog = GameExtensions::rules;
    if (!catalog.ready) return true; // No rules were enabled for this scenario.
    if (!GameExtensions::Enabled()) return false;
    block.header.semantics = catalog.summary.semantics;
    for (unsigned i = 0; i < 4; ++i) block.header.counts[i] = uint32_t(catalog.types[i].size());
    if (!block.ValidHeader(PolicyVersion()) || block.Count() != catalog.summary.types) return false;
    try {
        GameExtensions::MapRules::Capture(block);
        if (!block.ValidHeader(PolicyVersion(),VariableVersion())) return false;
        block.data.resize(size_t(block.Count()));
    }
    catch (const std::bad_alloc&) { return false; }
    return VisitPolicyTypes([&](unsigned kind, const auto& list) {
        if (unsigned(list.Count()) != block.header.counts[kind]) return false;
        const size_t first = block.Offset(kind);
        for (int i = 0; i < list.Count(); ++i) {
            const auto* type = list[i];
            const auto& entry = catalog.types[kind][i];
            auto& saved = block.data[first+i];
            if (!type || type->Fetch_Heap_ID() != i || type->Fetch_ID() != entry.id) return false;
            // TStringID<24> has room for 24 characters plus its own NUL.
            memcpy(saved.name,type->Name(),strnlen(type->Name(),sizeof(saved.name)));
            saved.flags = entry.flags;
        }
        return true;
    });
}

bool MatchesPolicyTypes(const PolicyBlock& block)
{
    if (!block.header.semantics) return true;
    if (block.header.mapVersion && (!GameExtensions::ScriptLists::Matches(block) ||
        !GameExtensions::AIConditions::Matches(block))) return false;
    if (block.Count() != block.data.size() || block.Count() != uint64_t(TechnoTypes.Count())) return false;
    return VisitPolicyTypes([&](unsigned kind, const auto& list) {
        if (unsigned(list.Count()) != block.header.counts[kind]) return false;
        const size_t first = block.Offset(kind);
        for (int i = 0; i < list.Count(); ++i) {
            const auto* type = list[i];
            if (!type || type->Fetch_Heap_ID() != i ||
                strncmp(type->Name(),block.data[first+i].name,sizeof(PolicyEntry::name))) return false;
        }
        return true;
    });
}
}
