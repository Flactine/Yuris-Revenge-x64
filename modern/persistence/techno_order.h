// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "geometry.h"
#include "foot.h"
#include "objectlinks.h"
#include "persiststream.h"
#include <unordered_map>
#include <vector>

namespace NativeSave {

// OLE groups units, buildings, aircraft and infantry by type. Their original
// mixed order breaks targeting ties and assigns random delays during Detach.
inline bool SaveTechnoOrder(IStream *stream, const DynamicVectorClass<TechnoClass *> &objects)
{
    const int count = objects.Count();
    if (count < 0 || unsigned(count) > ULONG_MAX / sizeof(int) ||
        FAILED(Write_Exact(stream, &count, sizeof(count)))) return false;
    try {
        std::vector<int> ids;
        ids.reserve(count);
        for (int i = 0; i < count; ++i) ids.push_back(objects[i]->Fetch_ID());
        return !count || SUCCEEDED(Write_Exact(stream, ids.data(), count * sizeof(int)));
    } catch (const std::bad_alloc &) {
        return false;
    }
}

inline bool LoadTechnoOrder(IStream *stream, DynamicVectorClass<TechnoClass *> &objects,
    DynamicVectorClass<FootClass *> &mobile)
{
    int count;
    if (FAILED(Read_Exact(stream, &count, sizeof(count))) || count != objects.Count() || count < 0 ||
        unsigned(count) > ULONG_MAX / sizeof(int)) return false;
    if (!count) return !mobile.Count();
    try {
        std::vector<int> ids(count);
        if (FAILED(Read_Exact(stream, ids.data(), count * sizeof(int)))) return false;
        // Validate the whole permutation before replacing any registry slots.
        // A bad record must still leave every object reachable for cleanup.
        std::unordered_map<int, TechnoClass *> byId;
        byId.reserve(count);
        int feet = 0;
        for (int i = 0; i < count; ++i) {
            auto *object = objects[i];
            if (!byId.emplace(object->Fetch_ID(), object).second) return false;
            if (object->Is_Foot()) ++feet;
        }
        if (feet != mobile.Count()) return false;
        std::vector<TechnoClass *> ordered;
        ordered.reserve(count);
        for (int id : ids) {
            auto it = byId.find(id);
            if (it == byId.end() || !it->second || !ObjectLinks::OrderRestoring(it->second)) return false;
            ordered.push_back(it->second);
            it->second = nullptr;
        }
        feet = 0;
        for (int i = 0; i < count; ++i) {
            auto *object = objects[i] = ordered[i];
            if (object->Is_Foot()) mobile[feet++] = static_cast<FootClass *>(object);
        }
        return true;
    } catch (const std::bad_alloc &) {
        return false;
    }
}
}
