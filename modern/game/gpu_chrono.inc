// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside YR::Display after the scene publication helpers.

namespace SpriteDetail {
thread_local ChronoCue chronoCue;

bool Queue_Transition(Surface& dest, SpriteRasterCommand cmd, const std::shared_ptr<FrozenScene>& source,
    bool restore = false)
{
    if ((!restore && !Can_Queue_Primitive(&dest)) || !Contains(dest.Get_Rect(), Bounds(cmd))) return false;
    BatchAppend append;
    try {
        cmd.firstRow = append.firstRow;
        batch.rows.push_back({});
        batch.Queue({cmd, {&dest}});
        if (source) batch.chrono = source;
        append.committed = true;
        return true;
    } catch (const std::bad_alloc&) {
        return false;
    }
}
} // namespace

void Reset_Chrono()
{
    chronoCue = {};
}

bool Freeze_Chrono(Surface& source, int reservedRows)
{
    Sync_Producer_World();
    const auto bounds = source.Get_Rect();
    if (!Sprites_Enabled() || &source != CompositeSurface || !DepthBuffer || !AlphaBuffer ||
        reservedRows < 0 || reservedRows >= bounds.Height || source.Bytes_Per_Pixel() != 2 ||
        source.Stride() != bounds.Width * 2 || DSurface::Get_Primary_Color_Mode() != COLORMODE_565) return false;
    const SpritePresentScope guard(&source);
    if (!guard || (!batch.frameActive && (!Get_Game_D3D11_Device(batch.device, batch.context) ||
        batch.device->GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0 || !Hardware_Device()))) return false;
    if (batch.chrono) {
        // A failed flush still references the previous cut. Never freeze
        // that suffix into a second scene with nested replay dependencies.
        Flush_Sprite_Batch();
        if (!batch.pending.empty()) return false;
    }
    try {
        auto frozen = std::make_shared<FrozenScene>();
        auto& image = frozen->scene;
        // Freeze on each of the two cuts only. Preserve the raw underlay plus
        // the original ordered commands, depth, shroud and projection owners.
        // A CPU lock without this scope would first paint every pending sprite.
        Publish(&source, bounds, &source, bounds, false, image);
        const auto count = std::size_t(bounds.Width) * bounds.Height;
        // Unlike a borrowed paint view, a frozen cut always owns its underlay.
        image.fallback.resize(count);
        if (image.commands.empty()) {
            image.width = bounds.Width;
            image.height = bounds.Height;
            image.depth.assign(count, 0xffff);
            image.alpha.assign(count, 127);
            image.Dispatch_Base(0, 0);
            if (PaletteBank888::Active()) image.indexed.BindBase(image.tables);
        }
        image.surface = nullptr; // The temporary surface may be destroyed before presentation.
        const SpriteLockScope suppress(&source);
        const auto* pixels = source.Lock();
        if (!pixels) return false;
        std::memcpy(image.fallback.data(), pixels, count * sizeof(unsigned short));
        source.Unlock();
        if (!image.publication.Current()) return false;
        chronoCue.frozen = std::move(frozen);
        chronoCue.height = bounds.Height - reservedRows;
        return true;
    } catch (const std::bad_alloc&) {
        return false;
    }
}

static bool Current_Chrono() noexcept
{
    if (!chronoCue.frozen) return false;
    if (chronoCue.frozen->scene.publication.Current()) return true;
    Reset_Chrono();
    return false;
}

bool Set_Chrono_Rotation(float factor, unsigned alpha)
{
    if (!Current_Chrono()) return false;
    chronoCue.white = false;
    chronoCue.factor = factor;
    chronoCue.alpha = alpha;
    chronoCue.chop = _MM_GET_ROUNDING_MODE() == _MM_ROUND_TOWARD_ZERO;
    return true;
}

bool Set_Chrono_White()
{
    if (!Current_Chrono()) return false;
    chronoCue.white = true;
    return true;
}

static bool Render_Chrono(Surface& dest, const SpriteRasterCommand& command,
    const std::shared_ptr<FrozenScene>& frozen, bool restore)
{
    if (Queue_Transition(dest, command, frozen, restore)) return true;
    if (!Contains(dest.Get_Rect(), Bounds(command))) return false;
    const auto* source = frozen->Software();
    if (!source) return false;
    auto* pixels = static_cast<unsigned short*>(dest.Lock());
    if (!pixels) return false;
    Replay_Transition(command, source, pixels, dest.Stride() / 2);
    dest.Unlock();
    return true;
}

void Draw_Chrono(Surface& dest, const Rect& tactical)
{
    if (!Current_Chrono()) return;
    if (chronoCue.white) {
        dest.Fill_Rect(tactical, tactical, 0xffff);
        return;
    }
    const auto& frozen = chronoCue.frozen;
    const SpriteRasterCommand command{0, 0, int(frozen->scene.width), chronoCue.height, 0,
        std::bit_cast<unsigned>(chronoCue.factor), unsigned(chronoCue.chop), 0, chronoCue.alpha,
        SceneRasterMode::Chrono, 0};
    Render_Chrono(dest, command, frozen, false);
}

bool Restore_Chrono(Surface& dest)
{
    if (!Current_Chrono()) return false;
    const auto& frozen = chronoCue.frozen;
    // The next full tactical render replaces this copy. Keep an identity
    // command for a legacy surface borrower between the tick and the redraw.
    const SpriteRasterCommand command{0, 0, int(frozen->scene.width), int(frozen->scene.height),
        0, 0, 0, 0, 0, SceneRasterMode::Chrono, 0};
    return Render_Chrono(dest, command, frozen, true);
}

bool Try_Queue_White_Blend(Surface& dest, int height, unsigned alpha)
{
    return alpha <= 255 && Queue_Transition(dest,
        {0, 0, dest.Get_Width(), height, 0, 0, 0, 0, alpha, SceneRasterMode::WhiteBlend, 0}, {});
}
