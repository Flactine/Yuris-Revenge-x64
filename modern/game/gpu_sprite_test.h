// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// White-box checks link a separately compiled queue. Never define a second
// copy of its TLS, surface registry or publication snapshot in a fixture.
#include "game/gpu_sprite_state.h"

namespace YR::Display {
namespace SpriteDetail {
extern thread_local const SidebarInputScope* sidebarInput;
extern thread_local bool copyingSidebarHud, sidebarHudUsed;
extern PublishedScene published;
extern thread_local const SpriteLockScope* lockScope;
extern thread_local std::optional<SidebarHudPass> sidebarPips;
extern thread_local RadarGradientSource radarSource;
extern SidebarHudCopy sidebarCopy;
extern thread_local ChronoCue chronoCue;

void Clear_Batch(bool keepCleanBase = false);
bool Contains(const Rect& outer, const Rect& inner);
Rect Bounds(const SpriteRasterCommand& command);
Coverage<SpriteRasterRow> Rect_Coverage(const Rect& area);
Coverage<SpriteRasterRow> Coverage_On(const PendingDraw& pending, const Surface* surface);
bool Acquire_Mouse_Mutex(void*& mutex, DWORD timeout);
unsigned Store_Diamond(const void* pixels);
unsigned Store_Table(const unsigned short* values, int size, SceneColors888::Role role = SceneColors888::Role::Palette);
int Clear_Depth_Rows(RasterBufferAddress first, const Rect& planes);
void Publish_Alpha(PublishedScene& scene, RasterBufferAddress first, const Rect& planes);
bool Replay(const PendingDraw& pending);
bool Replay_Selected(ReplayRange range, const char* reason, const GpuReplayAccess* access = nullptr);
std::size_t Select_Predecessors(std::size_t selected, std::size_t& first, std::size_t last);
bool Materialize(const Surface* surface, const Rect* region, const char* caller);
template<class Row>
bool Materialize_Published(const Surface* surface, const Coverage<Row>* region, const char* caller);
void Publish(Surface* dest, const Rect& destRect, const Surface* source, const Rect& sourceRect,
    bool trackedColor, PublishedScene& scene);
bool Replay_Published(unsigned short* pixels, int pitch, const char* reason = "explicit",
    PublishedScene& scene = published, const GpuReplayAccess* access = nullptr);
bool Queue_Radar_Part(Surface& target, ConvertClass& convert, const ShapeSet* shape,
    int frame, Point2D position, bool header);
bool Resolve_Sidebar_Area(const Rect& region);
bool Refresh_Published_Sidebar();
bool Replay_Sidebar_Hud(const SidebarHudPass& pass, const Surface& surface, const Point2D& shift);
} // namespace SpriteDetail

using namespace SpriteDetail;
extern std::atomic<bool> pendingDeviceReset;
bool Requires_Access(const Surface* surface);
bool Queue_Scene_Art(Surface& target, const HudShapeDraw& art);
bool Copy_Visible_Rows(Surface* dest, const Rect& destRect, const Surface* source, const Rect& sourceRect,
    bool world = false);
bool Clip_For_Pan(PendingDraw& pending, const Rect& source);
bool Clip_Pan_Row(SpriteRasterRow& row, SceneRasterMode mode, unsigned left, unsigned width);
void Append_Solid(Surface& dest, const Rect& bounds, unsigned short color, unsigned mix = 0);
} // namespace YR::Display
