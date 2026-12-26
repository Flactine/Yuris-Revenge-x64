// SPDX-License-Identifier: GPL-3.0-or-later
// Included in GameExtensions::TechnoRefs. No native borrow survives the call.
namespace {
uint32_t HouseFlags(const HouseClass* observer, const HouseClass* subject) noexcept
{
    namespace House = YR::Common::House;
    if (!observer || !observer->Class || !subject || !subject->Class) return 0;
    const auto relation = House::Between(*observer, subject);
    if (relation == House::Relation::Unknown) return 0;
    uint32_t flags = YR_HOUSE_KNOWN;
    if (relation == House::Relation::Self) flags |= YR_HOUSE_SELF;
    if (relation == House::Relation::Ally) flags |= YR_HOUSE_ALLY;
    if (subject->Class->IsMultiplayPassive) flags |= YR_HOUSE_PASSIVE;
    // FindSpecial looks up the country named Special. Testing this subject's
    // own type also covers duplicate houses without searching the house list.
    const auto* name = subject->Class->Name();
    if (!_stricmp(name, "Special")) flags |= YR_HOUSE_SPECIAL_ID;
    if (!_stricmp(name, "Neutral")) flags |= YR_HOUSE_NEUTRAL_ID;
    return flags;
}
}

int32_t __cdecl ReadRelation(const YR_TechnoRefV1* observer, const YR_TechnoRefV1* subject,
    YR_HouseRelationV1* out) noexcept
{
    if (!out) return YR_TECHNO_INVALID;
    *out = {};
    const TechnoClass *a{}, *b{};
    const auto first = ResolveRef(observer, YR_TECHNO_ANY_TYPE, a);
    if (first != YR_TECHNO_OK) return first;
    if (!(OfflineSession() || Modules::Coordinated())) return YR_TECHNO_WRONG_PHASE;
    if (observer == subject) b = a;
    else {
        const auto second = ResolveRef(subject, YR_TECHNO_ANY_TYPE, b);
        if (second != YR_TECHNO_OK) return second;
    }
    const auto flags = HouseFlags(a->House, b->House);
    if (!flags) return YR_TECHNO_INVALID;
    *out = {a->House->Fetch_ID(), b->House->Fetch_ID(), b->House->Fetch_Heap_ID(), flags};
    return YR_TECHNO_OK;
}

namespace {
int32_t ObserverOwner(const YR_TechnoRefV1* observer, const HouseClass*& owner) noexcept
{
    owner = nullptr;
    if (!observer) return YR_TECHNO_OK;
    const TechnoClass* actor{};
    const auto status = ResolveRef(observer, YR_TECHNO_ANY_TYPE, actor);
    if (status != YR_TECHNO_OK) return status;
    owner = actor->House;
    return owner && owner->Class ? YR_TECHNO_OK : YR_TECHNO_INVALID;
}

template<class Emit>
int32_t VisitOccupants(const CellClass& tile, int32_t layer, Emit&& emit) noexcept
{
    // A later occupant can veto the result. A repeated chain node implies a
    // cycle, so the chain cap rejects cycles even when objects are deduplicated.
    unsigned nodes = 0;
    for (auto* item = tile.Cell_Occupier(layer == YR_CELL_DECK); item; item = item->Next) {
        if (++nodes > YR_CELL_LIMIT) return YR_CELL_OVERFLOW;
        if (!item->Is_Techno()) continue;
        const auto& actor = *static_cast<const TechnoClass*>(item);
        if (!actor.IsActive || actor.DestructionSettled || actor.Strength <= 0)
            return YR_TECHNO_INACTIVE;
        if (actor.IsInLimbo) return YR_TECHNO_LIMBO;
        const auto ref = Make(actor);
        if (!ref.registration) return YR_TECHNO_EXPIRED;
        if (!emit(actor, ref)) return YR_CELL_OVERFLOW;
    }
    return YR_TECHNO_OK;
}

YR_CellOccupantV1 Occupant(const TechnoClass& actor, const YR_TechnoRefV1& ref,
    const HouseClass* owner) noexcept
{
    const uint32_t flags = ref.kind == YR_TECHNO_BUILDING && actor.IsStrange() ? YR_CELL_STRANGE : 0;
    return {ref, flags, HouseFlags(owner, actor.House)};
}

uint32_t TerrainFlags(const CellClass& tile) noexcept
{
    uint32_t flags = 0;
    if (tile.Land_Type() == LAND_WATER) flags |= YR_CELL_WATER;
    if (tile.IsUnderBridge) flags |= YR_CELL_HAS_BRIDGE;
    return flags;
}
uint32_t CellFlags(const CellClass& tile) noexcept
{
    auto flags=TerrainFlags(tile);
    const auto* top = tile.Cell_Occupier(tile.IsUnderBridge);
    if (top && top->Is_Techno()) flags |= YR_CELL_TOP_TECHNO;
    return flags;
}
}

int32_t __cdecl ReadGround(int32_t x,int32_t y,int32_t layer,YR_GroundInfoV1* out) noexcept
{
    if (!out) return YR_TECHNO_INVALID;
    *out={};
    if (YR::Common::Scenario().phase!=YR::Common::Phase::Running || !OfflineSession())
        return YR_TECHNO_WRONG_PHASE;
    if (unsigned(x)>=MAP_CELL_W || unsigned(y)>=MAP_CELL_H || unsigned(layer)>YR_CELL_DECK)
        return YR_TECHNO_INVALID;
    const Cell at(x,y);
    const auto* tile=YR::Common::Space::Lookup(Map,at);
    if (!tile || !Map.In_Radar(at) || (layer==YR_CELL_DECK && !tile->IsUnderBridge))
        return YR_TECHNO_INVALID;
    *out={tile->Height,TerrainFlags(*tile)};
    return YR_TECHNO_OK;
}

int32_t __cdecl ReadCell(const YR_TechnoRefV1* observer, int32_t x, int32_t y, int32_t layer,
    YR_CellSnapshotV1* out) noexcept
{
    if (!out) return YR_TECHNO_INVALID;
    *out = {};
    if (YR::Common::Scenario().phase != YR::Common::Phase::Running || !OfflineSession())
        return YR_TECHNO_WRONG_PHASE;
    if (unsigned(x) >= MAP_CELL_W || unsigned(y) >= MAP_CELL_H || unsigned(layer) > YR_CELL_DECK)
        return YR_TECHNO_INVALID;
    const Cell at(x,y);
    const auto* tile = YR::Common::Space::Lookup(Map, at);
    if (!tile || !Map.In_Radar(at) || (layer == YR_CELL_DECK && !tile->IsUnderBridge))
        return YR_TECHNO_INVALID;
    const HouseClass* owner{};
    const auto status = ObserverOwner(observer, owner);
    if (status != YR_TECHNO_OK) return status;
    const auto result = VisitOccupants(*tile, layer, [&](const auto& actor, const auto& ref) {
        out->objects[out->count++] = Occupant(actor, ref, owner);
        return true;
    });
    if (result != YR_TECHNO_OK) { *out = {}; return result; }
    out->height = tile->Height;
    out->flags = CellFlags(*tile);
    return YR_TECHNO_OK;
}

int32_t __cdecl ReadArea(const YR_TechnoRefV1* observer, int32_t x, int32_t y, int32_t radius,
    int32_t layer, YR_AreaSnapshotV1* out) noexcept
{
    if (!out) return YR_TECHNO_INVALID;
    *out = {};
    if (YR::Common::Scenario().phase != YR::Common::Phase::Running || !OfflineSession())
        return YR_TECHNO_WRONG_PHASE;
    if (unsigned(x) >= MAP_CELL_W || unsigned(y) >= MAP_CELL_H ||
        unsigned(radius) > YR_AREA_RADIUS || unsigned(layer) > YR_CELL_DECK)
        return YR_TECHNO_INVALID;
    const Cell center(x,y);
    const auto* origin = YR::Common::Space::Lookup(Map,center);
    if (!origin || !Map.In_Radar(center)) return YR_TECHNO_INVALID;
    const HouseClass* owner{};
    int32_t status = ObserverOwner(observer,owner);
    if (status != YR_TECHNO_OK) return status;

    // Only the requested square and layer. Half-full at worst, no allocation,
    // no persistent index. The table selects an output slot, never output order.
    uint8_t slots[128]{};
    static_assert(YR_AREA_LIMIT * 2 == sizeof(slots) && YR_AREA_CELLS <= 64);
    const bool complete = YRpp::Space::VisitSquare({x,y},radius,[&](YRpp::CellStruct pos, unsigned i) {
        const Cell at(short(pos.X),short(pos.Y));
        const bool middle = pos.X == x && pos.Y == y;
        const auto* tile = middle ? origin : YR::Common::Space::Lookup(Map,at);
        if (!tile || (!middle && !Map.In_Radar(at)) ||
            (layer == YR_CELL_DECK && !tile->IsUnderBridge)) return true;
        const auto mask = uint64_t(1) << i;
        const auto flags = CellFlags(*tile);
        out->valid |= mask;
        out->height[i] = tile->Height;
        if (flags & YR_CELL_WATER) out->water |= mask;
        if (flags & YR_CELL_HAS_BRIDGE) out->bridge |= mask;
        if (flags & YR_CELL_TOP_TECHNO) out->top_techno |= mask;
        status = VisitOccupants(*tile,layer,[&](const auto& actor, const auto& ref) {
            unsigned slot = (uint32_t(ref.id) * 2654435761u) >> 25;
            while (slots[slot]) {
                auto& entry = out->objects[slots[slot]-1];
                const auto& prior = entry.object.ref;
                if (prior.id == ref.id && prior.registration == ref.registration &&
                    prior.generation == ref.generation && prior.kind == ref.kind) {
                    entry.cells |= mask;
                    return true;
                }
                slot = (slot + 1) & 127;
            }
            if (out->count == YR_AREA_LIMIT) return false;
            out->objects[out->count++] = {Occupant(actor,ref,owner),mask};
            slots[slot] = uint8_t(out->count);
            return true;
        });
        return status == YR_TECHNO_OK;
    });
    if (!complete) { *out = {}; return status == YR_TECHNO_OK ? YR_TECHNO_INVALID : status; }
    return out->valid ? YR_TECHNO_OK : YR_TECHNO_INVALID;
}
