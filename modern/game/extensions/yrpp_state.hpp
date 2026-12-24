// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <memory>
#include <utility>

namespace YRpp {
// Borrow an existing per-owner slot. No global address-keyed map, extra
// ownership or binary layout. All operations are local to the owning module.
template<class T>
class ExtensionSlot final {
    std::unique_ptr<T>& slot_;
public:
    explicit ExtensionSlot(std::unique_ptr<T>& slot) noexcept : slot_(slot) {}
    T* Find() const noexcept { return slot_.get(); }
    T& Ensure() {
        if (!slot_) slot_=std::make_unique<T>();
        return *slot_;
    }
    void Clear() noexcept { slot_.reset(); }
    template<class Load>
    bool Restore(Load&& load) {
        if (slot_) return false;
        auto staged=std::make_unique<T>();
        if (!load(*staged)) return false;
        slot_=std::move(staged);
        return true;
    }
};

// Existing streams choose the field order and encode each record. Never
// dump a container, process-local reference, pointer or SDK wrapper.
template<class Rows, class Put>
bool SaveRecords(const Rows& rows,uint32_t limit,Put&& put) {
    if (rows.size()>limit) return false;
    for (const auto& row:rows) if (!put(row)) return false;
    return true;
}

template<class Rows, class Get>
bool LoadRecords(Rows& rows,uint32_t count,uint32_t limit,Get&& get) {
    if (!rows.empty() || count>limit) return false;
    Rows staged;
    for (uint32_t i=0; i<count; ++i)
        if (!get(staged) || staged.size()!=i+1) return false;
    rows.swap(staged);
    return true;
}
} // namespace YRpp
