// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
struct YR_SceneRulesDataV1;
namespace GameExtensions::LocalScene {
// Rendering installs an executable-owned cleanup. Headless rule consumers
// do not acquire a tactical renderer dependency.
inline bool (*keyRendering)(unsigned,bool,bool,bool,bool) noexcept{};
inline bool Key(unsigned key,bool ctrl,bool shift,bool down,bool repeat) noexcept {return keyRendering && keyRendering(key,ctrl,shift,down,repeat);}
inline void (*prepareRendering)(const YR_SceneRulesDataV1*) noexcept{};
inline void Prepare(const YR_SceneRulesDataV1* scene) noexcept {if(prepareRendering)prepareRendering(scene);}
inline void (*stopRendering)() noexcept{};
inline void Stop() noexcept {if (stopRendering) stopRendering();}
}
