// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
#include "armor.hh"
#include "typelist.h"

class CCINIClass;
class WarheadTypeClass;

namespace AresArmor {
enum : unsigned char { Force = 1, Retaliate = 2, Passive = 4, All = 7, Damage = 8 };
struct Entry {
    // Never turn a resolved value into an explicit override on the next
    // INI layer. A later registered parent can mask an earlier declaration.
    double Value, DeclaredValue;
    unsigned char Flags, Overrides, DeclaredFlags;
    bool operator==(Entry const &) const = default;
};

struct Definition {
    char Name[128];
    int Parent;
    double Value;
    bool operator==(Definition const &) const = default;
};

// IDs are stable across INI layers. Only the definitions are persisted.
class Registry {
public:
    void Clear();
    int Find(char const *name) const;
    void Read(CCINIClass const &ini);
    HRESULT Save(IStream *stream) const;
    HRESULT Load(IStream *stream);
    TypeList<Definition> Types;
    TypeList<int> Order;
private:
    TypeList<int> Names;
    int Position(char const *name) const;
    bool Sort(bool loading);
};

int Lookup(char const *name);
void Read(WarheadTypeClass &warhead, CCINIClass const *ini);
HRESULT Load(WarheadTypeClass &warhead, IStream *stream);
}
