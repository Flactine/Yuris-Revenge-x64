// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <type_traits>

#include <climits>
#include <cstdint>
#include <type_traits>
#include <vector>

namespace TeamProduction {

// A failed infantry/aircraft search has already examined every eligible
// type of that category. Vehicles, in contrast, search for one exact type.
// A successful addition (including transfers and cargo) invalidates all misses.
class RecruitPass {
    unsigned Missing = 0;
public:
    enum Category : unsigned { ExactType = 0, Soldiers = 1, Planes = 2 };

    template<class Search>
    void Try(Category category, Search search)
    {
        if (Missing & category) return;
        if (search()) Missing = 0;
        else Missing |= category;
    }
};

enum class TaskStatus { Needed, Foreign, Inactive, MissingForce };

template<class Team, class Owner>
TaskStatus Task(Team const &team, Owner const *owner)
{
    if (team.House != owner) return TaskStatus::Foreign;
    if (!team.Class || !team.Class->TaskForce) return TaskStatus::MissingForce;
    if (!(team.Class->IsReinforcable && !team.IsFullStrength)
        && (team.IsForcedActive || team.IsHasBeen)) return TaskStatus::Inactive;
    return TaskStatus::Needed;
}

template<class Object, class Owner>
bool Recruitable(Object &object, Owner const *owner)
{
    return object.House == owner && object.Is_Recruitable(owner);
}

// Each admission has charged exactly one requested row or none. Reuse
// those six counters so overlapping aliases and later conversions cannot
// reassign demand. No member list, pair queries or temporary type expansion.
template<class TeamList, class Owner, class Emit>
void Collect(TeamList const & teams, Owner const * owner, Emit emit)
{
    for (int i = 0; i < teams.Count(); ++i) {
        auto const * team = teams[i];
        if (!team || Task(*team, owner) != TaskStatus::Needed) continue;

        auto const & force = *team->Class->TaskForce;
        constexpr int capacity = std::extent<decltype(force.Members)>::value;
        if (force.ClassCount <= 0 || force.ClassCount > capacity) continue;
        for (int row = 0; row < force.ClassCount; ++row) {
            const auto& need=force.Members[row];
            if (need.Class && need.Quantity>team->Quantity[row])
                emit(need.Class,need.Quantity-team->Quantity[row],team->CreationFrame);
        }
    }
}

class Demand {
    struct Entry {
        std::int64_t Count = 0;
        int Frame = INT_MAX;
    };
    std::vector<Entry> Entries;
    int First = INT_MAX;
    int Last = -1;
    int Outstanding = 0;

public:
    void Reset()
    {
        Entries.clear();
        First = INT_MAX;
        Last = -1;
        Outstanding = 0;
    }

    void Add(int id, int quantity, int frame, int typeCount)
    {
        if (id < 0 || id >= typeCount) return;
        if (Entries.empty()) Entries.resize(typeCount);
        auto & e = Entries[id];
        if (!e.Count) ++Outstanding;
        e.Count += quantity;
        if (frame < e.Frame) e.Frame = frame;
        if (id < First) First = id;
        if (id > Last) Last = id;
    }

    // Is_Recruitable is a pure predicate. Stop once no type needs a recruit.
    template<class List, class Owner, class Observe=std::nullptr_t>
    void Cover(List const & objects, Owner const * owner, Observe observe=nullptr)
    {
        for (int i = 0; Outstanding && i < objects.Count(); ++i) {
            auto * object = objects[i];
            if (!object || object->House != owner) continue;
            if constexpr (!std::is_same_v<Observe,std::nullptr_t>) observe(*object);
            const int id = object->Class->HeapID;
            if (id < First || id > Last) continue;
            auto & e = Entries[id];
            if (e.Count && Recruitable(*object, owner)) {
                if (--e.Count == 0) --Outstanding;
            }
        }
    }

    template<class CanBuild>
    int Candidates(std::vector<int> & choices, CanBuild canBuild) const
    {
        choices.clear();
        int earliest = -1;
        int oldest = INT_MAX;
        std::int64_t best = -1;
        if (!Outstanding) return earliest;
        for (int i = First; i <= Last; ++i) {
            auto const & e = Entries[i];
            if (!e.Count || !canBuild(i)) continue;
            // The original resets on a new maximum but also appends later
            // smaller deficits. Preserve the resulting random-pick sequence.
            if (best < e.Count) {
                best = e.Count;
                choices.clear();
            }
            choices.push_back(i);
            if (earliest == -1 || e.Frame < oldest) {
                earliest = i;
                oldest = e.Frame;
            }
        }
        return earliest;
    }
};

} // namespace TeamProduction
