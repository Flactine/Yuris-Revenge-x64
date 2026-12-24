// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class Surface;
template<class T> class TRect;
class CCINIClass;
class TActionClass;
namespace NativeSave { struct PolicyBlock; struct PolicyHeader; }
namespace GameExtensions::Banners {
bool Available();
void Clear();
void Configure(CCINIClass* map, NativeSave::PolicyBlock* snapshot);
void Measure(NativeSave::PolicyHeader& h);
void Capture(NativeSave::PolicyBlock& dest);
void Execute(const TActionClass& action);
TRect<int> Render(Surface& target,const TRect<int>& view,bool overlay);
void Draw();
}
