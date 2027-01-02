// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
class Surface;
struct YR_ControlSkinV1;

namespace GameExtensions {
const void* Service(const char* name, uint32_t version, uint32_t minimum);
uint64_t ServiceRevision();
int YardSkin(int fallback);
bool ProtocolStatus(int* points, int* progress);
bool OpenProtocol();
bool ProtocolPanelOpen();
bool TogglePlatformMenu();
bool PlatformMenuOpen();
bool PlatformMenuKey(unsigned key);

Surface* HudSurface();
int HudWidth();
int HudHeight();
bool SeparateHud();
void PublishHud(int x, int y, int width, int height, unsigned slot);
void DrawUI();
bool CheckControlSkin(const YR_ControlSkinV1&);
bool UIShortcut(unsigned key);
bool UIInteractive();
bool UIModalShown() noexcept;
// Read only: panels with local hit geometry from the current HUD draw.
bool UIBlocksBattleTip(int x, int y);
void ResetUI();
void SelectionChanged();
void SupersChanged();
void CancelUIInput();
bool UIWheel(int x, int y, bool up);
// Only a hover resolved to the super weapon bar can request edge scrolling.
bool UIInput(unsigned key, int x, int y, bool* overSWBar = nullptr);
}
