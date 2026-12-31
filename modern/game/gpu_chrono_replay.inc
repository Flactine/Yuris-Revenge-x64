// SPDX-License-Identifier: GPL-3.0-or-later
// Inside the scene queue's SpriteDetail namespace.

bool Replay_Published(unsigned short* pixels, int pitch, const char* reason = "explicit",
    PublishedScene& scene = published, const GpuReplayAccess* access = nullptr);

void FrozenScene::Release_Device() noexcept
{
    view.Reset();
    view888.Reset();
    owner = nullptr;
    scene.shroud.Release_Device();
}

ChronoView FrozenScene::Resolve(Dx11Presenter& presenter)
{
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    return presenter.Get_Device(device, context) ? Resolve(*device, *context) : ChronoView{};
}

ChronoView FrozenScene::Resolve(ID3D11Device& device, ID3D11DeviceContext& context)
{
    if (!scene.publication.Current()) return {};
    if (!view || &device != owner) {
        auto* mask = scene.shroud.Source();
        const SpriteRasterInput input{scene.width, scene.height, {}, {},
            scene.commands, scene.rows, scene.bytes, scene.tables, scene.projections,
            {scene.fallback.data(), scene.width * sizeof(unsigned short), scene.depth,
                mask ? std::span<const unsigned short>{} : std::span<const unsigned short>(scene.alpha),
                {}, mask, scene.depthContent, scene.World_Rect()}};
        // Only the resulting view must outlive this dispatch. Release
        // transient uploads, bins, UAVs and projection workspaces now.
        Dx11SpriteRaster raster;
        // Both SRVs must refer to this one immutable cut, including after
        // device replacement. A CPU-flattened cut has no source colors.
        RasterFailure failure{};
        ColorOutput888 extra{scene.indexed, ColorOutput888::DefaultBudget};
        view = raster.Render_Checked(device, context, input, failure,
            !replayed && scene.indexed.Matches(scene.tables) ? &extra : nullptr);
        view888 = view ? extra.view : nullptr;
        owner = view ? &device : nullptr;
    }
    return {view.Get(), {sin_tab, 10240}, scene.width, scene.height, view888.Get()};
}

const unsigned short* FrozenScene::Software()
{
    if (!scene.publication.Current()) return nullptr;
    if (!replayed) {
        // Only a CPU borrower or renderer failure needs a software image.
        // Flatten at most once. A replacement device can use the flattened
        // base with an identity blend, without applying the scene twice.
        if (!Replay_Published(scene.fallback.data(), int(scene.width), "frozen", scene)) return nullptr;
        scene.shroud.Reset();
        scene.voxels.clear();
        scene.projections.clear();
        scene.commands.resize(1);
        scene.commands[0] = SpriteRasterCommand::Base_Update(0, 0, 0);
        scene.rows.resize(1);
        scene.rows[0] = {};
        scene.bytes.clear();
        scene.tables.clear();
        scene.indexed.Reset();
        scene.depthContent = {0, 0, scene.width, scene.height};
        replayed = true;
    }
    return scene.fallback.data();
}

void Replay_Transition(const SpriteRasterCommand& cmd, const unsigned short* source, unsigned short* dest, int pitch)
{
    const bool rotate = cmd.mode == SceneRasterMode::Chrono;
    assert(!rotate || source);
    const auto saved = _mm_getcsr();
    if (rotate) _mm_setcsr((saved & ~_MM_ROUND_MASK) |
        (cmd.paletteOffset ? _MM_ROUND_TOWARD_ZERO : _MM_ROUND_NEAREST));
    const auto factor = std::bit_cast<float>(cmd.shadeOffset);
    const float cx = float(cmd.width / 2), cy = float(cmd.height / 2);
    const float radius = cx * cx + cy * cy;
    // A rejected frame or an explicit legacy surface access requires precisely
    // these overwritten pixels. Never wait on the device or read a GPU buffer.
    for (int y = 0; y < cmd.height; ++y) {
        for (int x = 0; x < cmd.width; ++x) {
            unsigned pixel;
            if (rotate) {
                const float u = x - cx, v = y - cy;
                const float falloff = radius ? (1.0f - (u * u + v * v) / radius) * 5.0f : 0;
                const float angle = factor * falloff * falloff;
                const float scaled = angle * std::bit_cast<float>(0x4522f983u);
                const unsigned tick = scaled < 2147483648.0f ? unsigned(scaled) : 0;
                const auto index = (std::min)(((tick >> 1) & 8191u) + (tick & 1), 8191u);
                const float s = sin_tab[index], c = sin_tab[index + 2048];
                const int sx = std::clamp(int(c * u + s * v + cx), 0, cmd.width - 1);
                const int sy = std::clamp(int(c * v - s * u + cy), 0, cmd.height - 1);
                pixel = source[sy * cmd.width + sx];
            } else {
                pixel = dest[y * pitch + x];
            }
            const auto blend = [&](int shift, unsigned limit) {
                const unsigned c = (pixel >> shift) & limit;
                return (c + (((limit - c) * cmd.tint) >> 8)) << shift;
            };
            dest[y * pitch + x] = static_cast<unsigned short>(blend(11, 31) | blend(5, 63) | blend(0, 31));
        }
    }
    if (rotate) _mm_setcsr(saved);
}
