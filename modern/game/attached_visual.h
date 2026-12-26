// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class AnimClass;
class AnimTypeClass;
namespace YR::Visuals {
AnimClass* Attached(int id) noexcept;
bool SetAttachedOffset(int id,int x,int y) noexcept;
// On a restart the caller must run Start after completing the lease update.
bool PrepareAttachedType(int id,const AnimTypeClass* type,bool restart) noexcept;
}
