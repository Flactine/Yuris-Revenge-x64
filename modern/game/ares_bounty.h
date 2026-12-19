// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once

class RulesClass;
class CCINIClass;
class TechnoClass;
class Tactical;
class Coord;

namespace AresBounty {
void Read(RulesClass &rules, CCINIClass const &ini);
void Award(TechnoClass &victim, TechnoClass const &killer);
void Draw(Tactical &view);
void Clear();
void ResourceAt(const Coord&,const wchar_t*,unsigned,int dx,int dy);
void Resource(TechnoClass*,const wchar_t*,unsigned,int dx=0,int dy=0);
}
