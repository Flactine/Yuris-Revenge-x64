// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <memory>
#include <string>
class BitFont;
class Surface;

namespace YR::Text {
struct Icon {
    std::string file, palette;
    int frame = 0, height = 16, width = 0;
    bool tried = false;
    std::shared_ptr<Surface> image;
};
void LoadTextIcon(Icon& icon);
void ResetIcons();
void PaintIcon(BitFont& face, const Icon& icon, int x, int y);
}
