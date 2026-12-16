// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "cameo_order.h"
#include "cameo_order_api.h"
#include "service_lookup.h"
#include "abstype.h"
#include "houstype.h"
#include <unordered_map>

namespace GameExtensions::CameoOrder {
namespace {
struct Ordering {
    uint64_t revision{};
    bool byName{};
    // Only non-default definitions consume entries. No game object is
    // exposed to the plugin or retained across a scenario clear.
    std::unordered_map<const AbstractTypeClass*,PhobosCameoKeyV1> keys;

    PhobosCameoKeyV1 Key(const AbstractTypeClass& type) const
    {
        const auto found = keys.find(&type);
        return found != keys.end() ? found->second : PhobosCameoKeyV1{};
    }
} ordering;

int32_t __cdecl Country(const char* token)
{
    // Use the engine's country lookup (ID or Name), which searches the
    // country definitions only for explicit CameoPriority.Houses entries.
    return token && *token ? int32_t(HouseTypeClass::From_Name(token)) : -1;
}

const PhobosCameoOrderV1* Service()
{
    return Lookup<PhobosCameoOrderV1>("Phobos.CameoOrder",1);
}
}

bool Available()
{
    const auto* service = Service();
    return service && service->by_name && service->read && service->priority && service->name;
}

void Clear() { ordering = {}; }

bool Begin(const YR_SidebarConfigV2& config)
{
    Clear();
    if (!Available()) return false;
    ordering.revision = GameModule().ServiceRevision();
    ordering.byName = Service()->by_name(&config) != 0;
    return true;
}

void Apply(const YR_SidebarConfigV2& config, const AbstractTypeClass& type)
{
    const auto* service = Service();
    if (!service || !service->read || ordering.revision != GameModule().ServiceRevision()) return;
    PhobosCameoKeyV1 key{};
    service->read(&config,type.Name(),Country,&key);
    if (key.houses || key.priority) ordering.keys[&type] = key;
}

int Priority(const AbstractTypeClass& left, const AbstractTypeClass& right, int country)
{
    if (ordering.keys.empty() || ordering.revision != GameModule().ServiceRevision()) return 0;
    return Service()->priority(ordering.Key(left),ordering.Key(right),country);
}

int Name(const AbstractTypeClass& left, const AbstractTypeClass& right)
{
    if (!ordering.byName || ordering.revision != GameModule().ServiceRevision()) return 0;
    return Service()->name(left.Full_Name(),right.Full_Name());
}
}
