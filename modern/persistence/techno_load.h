// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "geometry.h"
#include "foot.h"
#include "index.h"
#include "persistence/load_reference.h"
#include "target.h"
#include <type_traits>

namespace NativeSave {
// Called once by each concrete loader. Even an unsuccessful base read can
// install a complete foreign object image before its trailing fields fail.
// Reconstruct the local virtual tables exactly once on both paths.
template<class T>
HRESULT LoadTechnoImage(T &object, IStream *stream, RTTIType definition)
{
    // Factory objects have no ID yet. Only an in-place destination can own
    // an old registration, and a stale ID must not remove someone else's.
    if (object.ID != -1 && TargetTracker[object.ID] == &object)
        TargetTracker.Remove_Index(object.ID);
    using Base = std::conditional_t<std::is_base_of_v<FootClass, T>, FootClass, TechnoClass>;
    HRESULT result = object.Base::Load(stream);
    if constexpr (std::is_same_v<Base, FootClass>) {
        auto *drive = object.Locomotion.Detach();
        new (&object) T(NoInitClass());
        object.Locomotion.Attach(drive);
    } else {
        new (&object) T(NoInitClass());
    }
    if (SUCCEEDED(result)) result = RequestReference(object.Class, definition);
    if (FAILED(result)) {
        object.Class = nullptr;
        object.IsSubmittedToLayer = false;
        return Swizzler.Fail(result);
    }
    return S_OK;
}

// Only complete records enter the target index. An allocation failure
// must abort the entire swizzle batch, just like a failed field read.
inline HRESULT RegisterLoadedTechno(TechnoClass &object)
{
    try {
        return TargetTracker.Add_Index(object.Fetch_ID(), &object) ? S_OK : Swizzler.Fail(E_OUTOFMEMORY);
    } catch (const std::bad_alloc &) {
        return Swizzler.Fail(E_OUTOFMEMORY);
    }
}
}
