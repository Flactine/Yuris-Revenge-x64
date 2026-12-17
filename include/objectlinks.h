// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "vector.h"
#include <cstddef>

class AbstractClass;
namespace ObjectLinks {
class Collector;
void Link(Collector& links, const void* target);
// Borrowed registered owner, or null for a detached collection / pending fixups.
AbstractClass* EmbeddedChanged(const void* member, std::size_t offset);
void Changed(const AbstractClass* receiver);
bool IsPassenger(const AbstractClass* object);
void EditList(const AbstractClass* receiver, const void* previous, const void* value,
    unsigned roster, unsigned removed = 1);
unsigned BuildingRosters(const AbstractClass* receiver, const void* site);
void ListsChanged(const AbstractClass* receiver);
void Restoring(AbstractClass* receiver, bool factoryOwned = false);
bool Unresolved(const AbstractClass* receiver);
bool OrderRestoring(AbstractClass* receiver);
void Register(AbstractClass* receiver);
void Unregister(AbstractClass* receiver);
unsigned Dispatch(const AbstractClass* target, bool all);

// Composition keeps the native vector image, but exposes neither writable
// slots nor a cast to its untracked insertion/assignment interface.
template<class T, class Derived, class Owner>
class List {
    // Owner::Load restores directly into the final allocation before fixups.
    friend Owner;
    DynamicVectorClass<T*> data;
    Owner* Receiver() { return static_cast<Derived*>(this)->OwnerOfList(); }
public:
    explicit List(unsigned n = 0, std::nullptr_t = nullptr) : data(n) {}
    explicit List(NoInitClass const& x) : data(x) {}
    List(const List&) = delete;
    List& operator=(const List&) = delete;
    int Count() const { return data.Count(); }
    int Length() const { return data.Length(); }
    T* const& operator[](int i) const { return data[i]; }
    bool Replace(int i, T* value) {
        if (unsigned(i) >= unsigned(Count())) return false;
        auto* old = data[i];
        if (old != value) {
            data[i] = value;
            EditList(Receiver(), old, value, Derived::Roster);
        }
        return true;
    }
    bool Add(T* value) {
        if (!data.Add(value)) return false;
        if (value) EditList(Receiver(), nullptr, value, Derived::Roster);
        return true;
    }
    bool Add_Head(T* value) {
        if (!data.Add_Head(value)) return false;
        if (value) EditList(Receiver(), nullptr, value, Derived::Roster);
        return true;
    }
    bool Delete(T* value) { return Delete_Index(data.ID(value)); }
    bool Delete_Index(int i) {
        if (unsigned(i) >= unsigned(Count())) return false;
        auto* old = data[i];
        data.Delete_Index(i);
        if (old) EditList(Receiver(), old, nullptr, Derived::Roster);
        return true;
    }
    // Stable compaction visits each slot once; repeated Delete_Index would
    // shift the same suffix for every duplicate. Preserve paired threat order.
    int RemoveAll(const T* value, DynamicVectorClass<int>* threats = nullptr) {
        const int n = Count();
        int kept = 0;
        for (int i = 0; i < n; ++i) {
            if (data[i] == value) continue;
            if (kept != i) {
                data[kept] = data[i];
                if (threats && i < threats->Count()) (*threats)[kept] = (*threats)[i];
            }
            ++kept;
        }
        if (kept != n) {
            data.Set_Active(kept);
            if (threats && threats->Count() > kept) threats->Set_Active(kept);
            if (value) EditList(Receiver(), value, nullptr, Derived::Roster, n - kept);
        }
        return n - kept;
    }
    void Clear() {
        if (Count()) ListsChanged(Receiver());
        data.Clear();
    }
    void Delete_All() { Reset_Active(); }
    void Reset_Active() { Set_Active(0); }
    bool Set_Active(int n) {
        if (unsigned(n) > unsigned(Count())) return false;
        if (n != Count()) {
            data.Set_Active(n);
            ListsChanged(Receiver());
        }
        return true;
    }
    bool Resize(int n, std::nullptr_t = nullptr) {
        const int before = Count();
        if (n < 0 || !data.Resize(n)) return false;
        if (Count() != before) ListsChanged(Receiver());
        return true;
    }
};
}

// The raw member occupies the original pointer slot. Only initialization
// and swizzling bypass the property. MSVC rejects taking its address.
#define YR_LINKS_CHANGED(owner) ObjectLinks::Changed(owner)
#define YR_RAW_LINK(name) link_##name
#define YR_OBJECT_LINK(type, name) \
    type* link_##name; \
    type* Read_##name() const { return link_##name; } \
    type* Write_##name(type* value) { \
        if (link_##name != value) { link_##name = value; ObjectLinks::Changed(this); } \
        return value; \
    } \
    __declspec(property(get=Read_##name, put=Write_##name)) type* name
#define YR_LINK_LIST(owner, type, name, qualifier) \
    YR_LINK_LIST_IMPL(owner, type, name, qualifier, 0u)
#define YR_BUILDING_ROSTER(name, index) \
    YR_LINK_LIST_IMPL(HouseClass, BuildingClass, name, , (1u << index))
#define YR_LINK_LIST_IMPL(owner, type, name, qualifier, mask) \
    struct name##List final : ObjectLinks::List<type, name##List, owner> { \
        using ObjectLinks::List<type, name##List, owner>::List; \
        static constexpr unsigned Roster = mask; \
        owner* OwnerOfList() { \
            return reinterpret_cast<owner*>(reinterpret_cast<char*>(this) - offsetof(owner, name)); \
        } \
    }; \
    static_assert(sizeof(name##List) == sizeof(DynamicVectorClass<type*>)); \
    qualifier name##List name
#define YR_COLLECT_LINKS void Collect_Object_Links(ObjectLinks::Collector&) const override
#else
#define YR_OBJECT_LINK(type, name) type* name
#define YR_LINKS_CHANGED(owner) ((void)0)
#define YR_RAW_LINK(name) name
#define YR_LINK_LIST(owner, type, name, qualifier) qualifier DynamicVectorClass<type*> name
#define YR_BUILDING_ROSTER(name, index) DynamicVectorClass<BuildingClass*> name
#define YR_LOAD_SLOT(list, index) (&list[index])
#define YR_COLLECT_LINKS
#endif
