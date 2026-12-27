// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "game/gpu_panel.h"
#include "game/gpu_radar.h"
#include "game/gpu_radar_overlays.h"
#include "game/gpu_radar_gradient.h"

#include <array>
#include <algorithm>
#include <cstring>
#include <memory>
#include <new>
#include <optional>
#include <utility>
#include <vector>

namespace YR::Display {

// Source pixels and palette can be discarded or changed as soon as Draw_It returns.
// Camera movement can keep this snapshot without copying its SHP data.
struct SidebarHudShapes {
    Rect bounds{0, 0, 0, 0};
    bool hasButtons = false;
    Rect meter{0, 0, 0, 0};
    Rect buttons{0, 0, 0, 0};
    // Buttons submitted after the meter form a single, independently
    // shareable suffix. Button-only and other HUD records have no suffix.
    std::shared_ptr<SidebarHudShapes> buttonArt;

    bool Separate_Buttons() const
    {
        return buttonArt && !meter.Is_Overlapping(buttons);
    }

    bool Hits_Controls(const Rect& area) const
    {
        return (meter.Is_Valid() && meter.Is_Overlapping(area)) ||
            (buttons.Is_Valid() && buttons.Is_Overlapping(area));
    }
    SidebarPanelScope::Part part = SidebarPanelScope::Count;
    std::vector<unsigned> tables;
    HudPalette888 palette888;
    std::vector<SpriteRasterCommand> commands;
    std::vector<SpriteRasterRow> rows;
    std::vector<unsigned> bytes;

    // Copy only visible rows. Palette offsets are local until publication.
    // Adjacent SHPs usually share a drawer, but the same drawer can change
    // contents while a previous frame is still pending.
    unsigned Palette(const unsigned short* colors)
    {
        if (!colors) return 0;
        palette888.Complete(tables);
        const auto high = HudPalette888::Lookup(colors);
        if (tables.empty() || !std::equal(colors,colors+256,tables.end()-256) ||
            !palette888.Same_Last(colors,high)) {
            palette888.Append(colors,high);
            tables.insert(tables.end(),colors,colors+256);
        }
        return static_cast<unsigned>(tables.size()-256);
    }

    bool Append(const HudShapeDraw& draw, const SidebarHudShapes* replaceMeter = nullptr)
    {
        const auto firstRow = static_cast<unsigned>(rows.size());
        const auto firstWord = bytes.size();
        const auto firstTable = tables.size();
        // Only raw meter indices have one byte per clipped pixel. Pair commands
        // in drawing order and check each row while taking the new snapshot.
        const SpriteRasterRow* prior = nullptr;
        if (replaceMeter) {
            if (commands.size() >= replaceMeter->commands.size()) return false;
            const auto& c = replaceMeter->commands[commands.size()];
            if (c.mode != SceneRasterMode::IndexedSprite || draw.mode != c.mode ||
                draw.dest != Rect(c.x, c.y, c.width, c.height)) return false;
            prior = replaceMeter->rows.data() + c.firstRow;
        }
        bool matches = true;
        const auto store = [&](const unsigned char* data, unsigned size) {
            if (prior) {
                const auto* old = reinterpret_cast<const unsigned char*>(replaceMeter->bytes.data()) + prior->rleOffset;
                // Identical indices preserve any holes. For changed colors
                // require both rows to be entirely opaque (index zero skips).
                if (size != prior->rleSize || (std::memcmp(old, data, size) &&
                    (std::memchr(old, 0, size) || std::memchr(data, 0, size)))) matches = false;
                ++prior;
            }
            const auto offset = static_cast<unsigned>(bytes.size() * sizeof(unsigned));
            bytes.resize(bytes.size() + (size + 3) / 4);
            std::memcpy(reinterpret_cast<unsigned char*>(bytes.data()) + offset, data, size);
            return offset;
        };
        try {
            if (Append_Hud_Shape_Rows(draw, store, [&](auto row) { rows.push_back(row); }) && matches) {
                // Sidebar artwork has no world lighting. Reuse the unlit
                // scene path even while a deferred shroud owns the A plane.
                const auto shade = draw.palette ? SpriteRasterCommand::NoShade : 0u;
                commands.push_back(Hud_Shape_Command(draw, firstRow, shade, Palette(draw.palette)));
                bounds = Hud_Union(bounds, draw.dest);
                return true;
            }
        } catch (const std::bad_alloc&) {
        }
        rows.resize(firstRow);
        bytes.resize(firstWord);
        tables.resize(firstTable);
        palette888.Trim(firstTable);
        return false;
    }

    // A later opaque image can retire an entire earlier slot, including its
    // text. SHP does not store an opacity bit. Check for transparent runs
    // only when replacing a slot, stopping at the first uncertain row.
    bool Covers(const Rect& old) const
    {
        const auto& c = commands.front();
        if (c.x > old.X || c.y > old.Y || old.X + old.Width > c.x + c.width ||
            old.Y + old.Height > c.y + c.height) return false;
        if (c.mode == SceneRasterMode::HudImage) return !c.tint;
        if (c.mode == SceneRasterMode::Solid) return true;
        if (c.mode != SceneRasterMode::LitSprite && c.mode != SceneRasterMode::IndexedSprite) return false;
        for (int y = old.Y - c.y; y < old.Y - c.y + old.Height; ++y) {
            const auto& row = rows[c.firstRow + y];
            const auto count = static_cast<unsigned>(row.leadSkip + old.X - c.x + old.Width);
            if (row.rleSize < count || std::memchr(
                    reinterpret_cast<const unsigned char*>(bytes.data()) + row.rleOffset, 0, count)) return false;
        }
        return true;
    }

    void Publish(const Point2D& shift, std::vector<SpriteRasterCommand>& outCommands,
        std::vector<SpriteRasterRow>& outRows, std::vector<unsigned>& outBytes, std::vector<unsigned>& tables,
        SceneColors888* high = nullptr) const
    {
        // Rebase once per publication since the preceding tactical packet can change size.
        const auto rowOffset = static_cast<unsigned>(outRows.size());
        const auto byteOffset = static_cast<unsigned>(outBytes.size() * sizeof(unsigned));
        const auto tableOffset = static_cast<unsigned>(tables.size());
        tables.insert(tables.end(), this->tables.begin(), this->tables.end());
        if (high) high->AppendHud(tables,tableOffset,palette888.pixels);
        outBytes.insert(outBytes.end(), bytes.begin(), bytes.end());
        for (auto row : rows) {
            if (row.rleSize) row.rleOffset += byteOffset;
            outRows.push_back(row);
        }
        for (auto command : commands) {
            command.x += shift.X;
            command.y += shift.Y;
            command.firstRow += rowOffset;
            // The first palette starts at zero. Solid rectangles keep their opacity.
            if (command.shadeOffset == SpriteRasterCommand::NoShade) command.paletteOffset += tableOffset;
            outCommands.push_back(command);
        }
    }
};

// An update copies the small list of references only if the last successful
// blit still owns it. Preserve insertion order even for overlapping skins.
struct SidebarPanels {
    static constexpr unsigned Limit = SidebarPanelScope::Count + 16;
    std::vector<std::shared_ptr<SidebarHudShapes>> runs;
    std::array<unsigned, SidebarPanelScope::Count> latest{}; // one-based
    Rect bounds{0, 0, 0, 0};

    // For a partial blit every run outside the copy must retain the same
    // identity and order. Only inspect the list if a panel update detached it.
    static bool Same_Outside(const SidebarPanels* a, const SidebarPanels* b, const Rect& area)
    {
        if (a == b) return true;
        auto next = [&](const SidebarPanels* panels, unsigned& i) -> const SidebarHudShapes* {
            while (panels && i < panels->runs.size()) {
                const auto* run = panels->runs[i++].get();
                if (run && Intersect(area, run->bounds) != run->bounds) return run;
            }
            return nullptr;
        };
        unsigned i = 0, j = 0;
        for (;;) {
            const auto* left = next(a, i);
            if (left != next(b, j)) return false;
            if (!left) return true;
        }
    }

    void Compact()
    {
        latest.fill(0);
        bounds = Rect(0, 0, 0, 0);
        unsigned n = 0;
        for (auto& run : runs) {
            if (!run) continue;
            bounds = Hud_Union(bounds, run->bounds);
            latest[run->part] = n + 1;
            if (&runs[n] != &run) runs[n] = std::move(run);
            ++n;
        }
        runs.resize(n);
    }
};

// Keep both view positions inline. Only SHP storage is shared so moving the
// camera neither allocates a new pass nor changes the last successful copy.
struct SidebarHudPass {
    Surface* target = nullptr;
    Rect bounds{0, 0, 0, 0};
    std::shared_ptr<SidebarHudShapes> shapes;
    std::shared_ptr<SidebarPanels> panels;
    std::shared_ptr<RadarPanel> header, animation;
    RadarMap radar;
    std::shared_ptr<const RadarOverlays> overlays;
    std::shared_ptr<const RadarGradients> gradients;
    Point2D radarOrigin{0, 0};
    Rect map{0, 0, 0, 0};
    Rect view{0, 0, 0, 0};
    unsigned short ink = 0;

    Rect Radar_Bounds() const
    {
        if (map.Is_Valid()) return Rect(map.X - 1, map.Y - 1, map.Width + 2, map.Height + 2);
        return gradients ? Hud_Union(view, gradients->bounds + radarOrigin) : view;
    }
    bool Hits_Radar_Art(const Rect& area) const
    {
        return (header && area.Is_Overlapping(header->bounds)) ||
            (animation && area.Is_Overlapping(animation->bounds));
    }
    void Update_Bounds()
    {
        bounds = shapes ? Hud_Union(shapes->bounds, Radar_Bounds()) : Radar_Bounds();
        if (header) bounds = Hud_Union(bounds, header->bounds);
        if (animation) bounds = Hud_Union(bounds, animation->bounds);
        if (panels) bounds = Hud_Union(bounds, panels->bounds);
    }

    bool Append(const HudShapeDraw& draw, bool button)
    {
        if (!shapes) {
            try {
                shapes = std::make_shared<SidebarHudShapes>();
            } catch (const std::bad_alloc&) {
                return false;
            }
        }
        if (shapes.use_count() != 1) return false;
        if (button && shapes->meter.Is_Valid() && (!shapes->hasButtons || shapes->buttonArt)) {
            auto& art = shapes->buttonArt;
            if (!art) {
                try {
                    art = std::make_shared<SidebarHudShapes>();
                } catch (const std::bad_alloc&) {
                    return false;
                }
            }
            if (art.use_count() != 1 || !art->Append(draw)) {
                if (art->commands.empty()) art.reset();
                return false;
            }
            shapes->bounds = Hud_Union(shapes->bounds, draw.dest);
        } else if (shapes->buttonArt || !shapes->Append(draw)) {
            if (shapes->commands.empty()) shapes.reset();
            return false;
        }
        Update_Bounds();
        return true;
    }

    // Match Draw_Rect's inclusive endpoints without submitting duplicate corners.
    template<class Paint>
    static void Edges(const Rect& rect, Paint paint)
    {
        paint(Rect(rect.X, rect.Y, rect.Width, 1));
        if (rect.Height > 1) paint(Rect(rect.Bottom_Left(), rect.Width, 1));
        if (rect.Height > 2) {
            paint(Rect(rect.X, rect.Y + 1, 1, rect.Height - 2));
            if (rect.Width > 1) paint(Rect(rect.X + rect.Width - 1, rect.Y + 1, 1, rect.Height - 2));
        }
    }

    template<class Paint>
    void View_Edges(Paint paint) const
    {
        Edges(view, paint);
        if (map.Is_Valid()) Edges(Radar_Bounds(), paint);
    }

    void Publish(const Point2D& shift, std::vector<SpriteRasterCommand>& outCommands,
        std::vector<SpriteRasterRow>& outRows, std::vector<unsigned>& outBytes, std::vector<unsigned>& tables,
        SceneColors888* high = nullptr) const
    {
        if (panels) {
            for (const auto& run : panels->runs)
                if (run) run->Publish(shift, outCommands, outRows, outBytes, tables, high);
        }
        if (shapes) shapes->Publish(shift, outCommands, outRows, outBytes, tables, high);
        if (shapes && shapes->buttonArt)
            shapes->buttonArt->Publish(shift, outCommands, outRows, outBytes, tables, high);
        if (header) header->Publish(shift, outCommands, outRows, outBytes, tables, high);
        if (animation) animation->Publish(shift, outCommands, outRows, outBytes, tables, high);
        if (gradients) gradients->Publish(shift + radarOrigin, outCommands, outRows);
        if (!view.Is_Valid()) return;
        // All solid edges share a single empty row, even after a nonempty tactical packet.
        const auto row = static_cast<unsigned>(outRows.size());
        outRows.push_back({0, 0, SpriteRasterRow::FlatDepth});
        if (map.Is_Valid()) {
            outCommands.push_back({map.X + shift.X, map.Y + shift.Y, map.Width, map.Height,
                row, 0, 0, 0, 0, SceneRasterMode::Radar, 0});
            if (overlays) overlays->Publish(shift + map.Top_Left(), outCommands, outRows, outBytes, tables, high);
        }
        View_Edges([&](const Rect& edge) {
            outCommands.push_back({edge.X + shift.X, edge.Y + shift.Y, edge.Width, edge.Height,
                row, 0, 0, 0, ink, SceneRasterMode::Solid, 0});
        });
    }
};

struct SidebarHudCopy {
    std::optional<SidebarHudPass> pass;
    Surface* target = nullptr;
    Point2D shift{0, 0};
    bool pending = false;
    // The opaque placement includes gaps outside all deferred HUD shapes.
    // A CPU access there does not retire this pass, but can change its base.
    Rect copied{0, 0, 0, 0};
    Rect changed{0, 0, 0, 0};

    void Damage(const Rect& region)
    {
        const auto hit = Intersect(region, copied);
        if (hit.Is_Valid()) changed = Hud_Union(changed, hit);
    }

    Rect Bounds() const { return pass ? pass->bounds + shift : Rect(0, 0, 0, 0); }
    const RadarMap* Radar() const { return pass && pass->map.Is_Valid() ? &pass->radar : nullptr; }

    bool Can_Publish(const Surface* dest, const Rect& world) const
    {
        return target == dest && pass && !Bounds().Is_Overlapping(world);
    }

    void Publish(std::vector<SpriteRasterCommand>& commands, std::vector<SpriteRasterRow>& rows,
        std::vector<unsigned>& bytes, std::vector<unsigned>& tables, SceneColors888* high = nullptr)
    {
        // A failed append leaves the placement pending for software recovery.
        pass->Publish(shift, commands, rows, bytes, tables, high);
        pending = false;
    }

    bool Covers_Update(const SidebarHudPass& nextPass, const Surface* visible,
        const Rect& destRect, const Rect& sourceRect) const
    {
        const auto contains = [](const Rect& outer, const Rect& inner) {
            return outer.Is_Valid() && inner.Is_Valid() && inner.X >= outer.X && inner.Y >= outer.Y &&
                inner.Width <= outer.Width - (inner.X - outer.X) &&
                inner.Height <= outer.Height - (inner.Y - outer.Y);
        };
        if (contains(sourceRect, nextPass.bounds) &&
            (!pass || contains(destRect, Bounds()))) return true;

        // A map patch can cross an unchanged edge. Moving the view must replace
        // both positions. Retained SHPs must be the very same immutable snapshot.
        const auto& prior = pass;
        if (prior) {
            const auto covered = [&](const auto& before, const auto& after) {
                return before == after || ((!before || contains(sourceRect, before->bounds)) &&
                    (!after || contains(sourceRect, after->bounds)));
            };
            if (!covered(prior->header, nextPass.header) || !covered(prior->animation, nextPass.animation))
                return false;
        }
        if (prior && prior->map != nextPass.map) {
            // Activation and shutdown replace the framed map, not the header.
            if ((prior->map.Is_Valid() && !contains(sourceRect, prior->Radar_Bounds())) ||
                (nextPass.map.Is_Valid() && !contains(sourceRect, nextPass.Radar_Bounds()))) return false;
        } else if (prior && prior->map.Is_Valid()) {
            if (nextPass.ink != prior->ink && !contains(sourceRect, nextPass.Radar_Bounds())) return false;
            if (prior->overlays != nextPass.overlays) {
                const auto origin = nextPass.map.Top_Left();
                if ((prior->overlays && !contains(sourceRect, prior->overlays->bounds + origin)) ||
                    (nextPass.overlays && !contains(sourceRect, nextPass.overlays->bounds + origin))) return false;
            }
            const auto covered = [&](const auto& oldLayer, const auto& next) {
                if (oldLayer == next || contains(sourceRect, nextPass.map)) return true;
                if (oldLayer->revision != next->previous) return false;
                const Rect changed(next->left, next->top, next->right - next->left, next->bottom - next->top);
                return contains(sourceRect, changed + nextPass.map.Top_Left());
            };
            if (!covered(prior->radar.terrain, nextPass.radar.terrain) ||
                !covered(prior->radar.dots, nextPass.radar.dots)) return false;
        }
        return prior && target == visible && prior->target == nextPass.target &&
            shift == destRect.Top_Left() - sourceRect.Top_Left() &&
            ((prior->gradients == nextPass.gradients && prior->radarOrigin == nextPass.radarOrigin) ||
                ((!prior->gradients || contains(sourceRect, prior->gradients->bounds + prior->radarOrigin)) &&
                 (!nextPass.gradients || contains(sourceRect, nextPass.gradients->bounds + nextPass.radarOrigin)))) &&
            prior->shapes == nextPass.shapes &&
            (nextPass.view.Is_Valid() || nextPass.header || nextPass.animation ||
                nextPass.panels || prior->panels) &&
            SidebarPanels::Same_Outside(prior->panels.get(), nextPass.panels.get(), sourceRect) &&
            ((prior->view == nextPass.view && prior->ink == nextPass.ink) ||
                ((!prior->view.Is_Valid() || contains(sourceRect, prior->view)) &&
                 (!nextPass.view.Is_Valid() || contains(sourceRect, nextPass.view))));
    }
};

} // namespace YR::Display
