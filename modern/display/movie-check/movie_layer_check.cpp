// SPDX-License-Identifier: GPL-3.0-or-later
#include "../dx11_frame_renderer.h"
#include "../dx11_movie_layer.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

extern "C" {
#include <libavutil/cpu.h>
#include <libavutil/frame.h>
#include <libswscale/swscale.h>
}

namespace {
using namespace YR::Display;
using Microsoft::WRL::ComPtr;
constexpr SIZE Logical{800, 600};
constexpr int Width = 632, Height = 570;
constexpr unsigned short Base = 0x39e7;
constexpr RECT Clear[2]{}, Cover[2]{{0, 39, 93, 176}, {500, 220, 760, 521}};

void Check(bool ok, const char* what)
{
    if (ok) return;
    std::fprintf(stderr, "Movie layer: %s failed\n", what);
    std::exit(1);
}

unsigned Rgba(unsigned color)
{
    const auto r = color >> 11, g = (color >> 5) & 63, b = color & 31;
    return 0xff000000u | (r << 3 | r >> 2) | ((g << 2 | g >> 4) << 8) | ((b << 3 | b >> 2) << 16);
}

struct Source {
    AVFrame* yuv = av_frame_alloc();
    AVFrame* rgb = av_frame_alloc();
    SwsContext* scaler = nullptr;

    Source()
    {
        Check(yuv && rgb, "allocate frames");
        yuv->width = rgb->width = Width;
        yuv->height = rgb->height = Height;
        yuv->format = AV_PIX_FMT_YUV420P;
        rgb->format = AV_PIX_FMT_RGB565LE;
        Check(av_frame_get_buffer(yuv, 32) >= 0 && av_frame_get_buffer(rgb, 32) >= 0, "allocate planes");
        Check(yuv->linesize[0] == 640 && yuv->linesize[1] == 320 && yuv->linesize[2] == 320, "menu pitch");
        scaler = sws_getCachedContext(nullptr, Width, Height, AV_PIX_FMT_YUV420P,
            Width, Height, AV_PIX_FMT_RGB565LE, SWS_BILINEAR, nullptr, nullptr, nullptr);
        Check(scaler != nullptr, "create scaler");
    }

    ~Source()
    {
        sws_freeContext(scaler);
        av_frame_free(&yuv);
        av_frame_free(&rgb);
    }

    LegacyBink::VideoPlanes Prepare(unsigned seed, unsigned serial, bool full)
    {
        LegacyBink::VideoPlanes frame{};
        frame.width = Width;
        frame.height = Height;
        frame.serial = serial;
        frame.fullRange = full;
        for (int i = 0; i < 3; ++i) {
            frame.data[i] = yuv->data[i];
            frame.pitch[i] = yuv->linesize[i];
            for (int n = 0; n < frame.pitch[i] * (i ? Height / 2 : Height); ++n) {
                seed = 1664525u * seed + 1013904223u;
                yuv->data[i][n] = static_cast<unsigned char>(seed >> 24);
            }
        }
        const int* matrix = sws_getCoefficients(SWS_CS_ITU601);
        Check(sws_setColorspaceDetails(scaler, matrix, full, matrix, 1, 0, 1 << 16, 1 << 16) >= 0 &&
            sws_scale(scaler, yuv->data, yuv->linesize, 0, Height, rgb->data, rgb->linesize) == Height, "reference");
        return frame;
    }
};

void Compare(ID3D11Device& device, ID3D11DeviceContext& context, Dx11FrameRenderer& base,
    const Dx11MovieLayer& layer, const AVFrame* movie, SIZE client, POINT origin, const RECT (&cover)[2],
    const unsigned* high = nullptr, bool roundedYuv = false)
{
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = client.cx;
    desc.Height = client.cy;
    desc.ArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> target, staging;
    ComPtr<ID3D11RenderTargetView> view;
    Check(SUCCEEDED(device.CreateTexture2D(&desc, nullptr, &target))
        && SUCCEEDED(device.CreateRenderTargetView(target.Get(), nullptr, &view)), "create target");
    desc.BindFlags = 0;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    Check(SUCCEEDED(device.CreateTexture2D(&desc, nullptr, &staging)), "create readback");
    Check(base.Draw(context, *view.Get(), desc.Width, desc.Height), "draw menu");
    Check(layer.Draw(context, client, Logical, cover) == (movie != nullptr), "draw movie");
    const auto viewport = WindowPresentation::Fit_Viewport(client, Logical);
    D3D11_VIEWPORT restored{};
    UINT count = 1;
    context.RSGetViewports(&count, &restored);
    Check(count == 1 && restored.TopLeftX == viewport.left && restored.TopLeftY == viewport.top &&
        restored.Width == viewport.right - viewport.left && restored.Height == viewport.bottom - viewport.top,
        "restore viewport");
    context.OMSetRenderTargets(0, nullptr, nullptr);
    context.CopyResource(staging.Get(), target.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    Check(SUCCEEDED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)), "read result");
    for (LONG y = 0; y < client.cy; ++y) {
        const auto* row = reinterpret_cast<const unsigned*>(static_cast<const unsigned char*>(mapped.pData)
            + y * mapped.RowPitch);
        for (LONG x = 0; x < client.cx; ++x) {
            const auto point = WindowPresentation::Map_Viewport_Point(viewport, Logical, {x, y});
            unsigned expected = Rgba(point.inside ? Base : 0);
            bool allowRounding = false;
            const auto sx = point.logical.x - origin.x, sy = point.logical.y - origin.y;
            if (movie && point.inside && sx >= 0 && sx < Width && sy >= 0 && sy < Height
                && !PtInRect(&cover[0], point.logical) && !PtInRect(&cover[1], point.logical)) {
                expected = high ? high[sy * Width + sx]
                                : Rgba(reinterpret_cast<const unsigned short*>(movie->data[0] + sy * movie->linesize[0])[sx]);
                allowRounding = roundedYuv;
            }
            if (row[x] != expected) {
                if (allowRounding && (row[x] >> 24) == 255) {
                    bool close = true;
                    for (unsigned shift : {0, 8, 16})
                        close &= std::abs(int((row[x] >> shift) & 255) - int((expected >> shift) & 255)) <= 1;
                    if (close) continue;
                }
                std::fprintf(stderr, "%ldx%ld (%ld,%ld) source (%ld,%ld) got %08X expected %08X\n",
                    client.cx, client.cy, x, y, sx, sy, row[x], expected);
                std::exit(1);
            }
        }
    }
    context.Unmap(staging.Get(), 0);
}

void Check_Vqa(ID3D11Device& device, ID3D11DeviceContext& context, Dx11FrameRenderer& base, AVFrame& reference)
{
    constexpr int width = 119, height = 93, stride = 128;
    std::vector<unsigned> rgba(requestRgb888 ? Width * Height : 0);
    std::vector<unsigned short> words(stride * height);
    std::vector<unsigned char> indices(stride * height);
    unsigned char palette[768]{};
    for (unsigned i = 0; i < words.size(); ++i) {
        words[i] = static_cast<unsigned short>(i * 2119u);
        indices[i] = static_cast<unsigned char>(i * 67u);
    }
    for (unsigned i = 0; i < sizeof palette; ++i) palette[i] = (i * 17u + i / 19u) % 64u;

    using Format = VqaPlane::Format;
    Dx11MovieLayer layer;
    constexpr POINT origin{-61, 93};
    bool transparent = false;
    indices[49 * stride + 40] = indices[49 * stride + 41] = 0;
    palette[3] = palette[4] = palette[5] = 0; // ordinary opaque black
    for (auto format : {Format::Indexed, Format::Indexed, Format::RGB555, Format::RGB565}) {
        const bool indexed = format == Format::Indexed;
        palette[765] ^= 62;
        VqaPlane plane{format, indexed ? indices.data() : reinterpret_cast<unsigned char*>(words.data()),
            width, height, stride * (indexed ? 1 : 2), palette, true, transparent};
        Check(layer.Upload_Vqa(device, context, plane, origin, {Width, Height}), "VQA upload");
        plane.pitch = width - 1;
        Check(!layer.Upload_Vqa(device, context, plane, {}, {Width, Height}), "reject VQA pitch");
        unsigned short cue[3]{0, 0xffff, 0x1234};
        Check(layer.Set_Caption(device, context, {40, 49, 43, 50}, {3, 1}, cue, 6), "VQA caption");
        for (int y = 0; y < Height; ++y) {
            auto* dest = reinterpret_cast<unsigned short*>(reference.data[0] + reference.linesize[0] * y);
            for (int x = 0; x < Width; ++x) {
                const int u = x * width / Width, v = y * height / Height, i = v * stride + u;
                const auto word = words[i];
                const auto* rgb = palette + indices[i] * 3;
                if (indexed) dest[x] = ((rgb[0] / 2) << 11) | (rgb[1] << 5) | (rgb[2] / 2);
                else if (format == Format::RGB555) {
                    dest[x] = ((word >> 10 & 31) << 11) | ((word >> 5 & 31) << 6) | (word & 31);
                } else dest[x] = word;
                if (requestRgb888) {
                    auto& c = rgba[y * Width + x];
                    c = Rgba(dest[x]);
                    if (indexed) {
                        const auto expand = [](unsigned n) { return (n << 2) | (n >> 4); };
                        c = 0xff000000u | expand(rgb[0]) | (expand(rgb[1]) << 8) | (expand(rgb[2]) << 16);
                        if (transparent && !indices[i]) c = Rgba(Base);
                    } else if (format == Format::RGB555) {
                        const auto g = (word >> 5) & 31u;
                        c = (c & ~0xff00u) | (((g << 3) | (g >> 2)) << 8);
                    }
                    if (v == 49 && u > 40 && u < 43) c = Rgba(cue[u - 40]);
                }
                if (indexed && transparent && !indices[i]) dest[x] = Base;
                if (v == 49 && u > 40 && u < 43) dest[x] = cue[u - 40];
            }
        }
        const auto* high = rgba.empty() ? nullptr : rgba.data();
        Compare(device, context, base, layer, &reference, {1365, 769}, origin, Clear, high);
        if (high && indexed) {
            // A display change during a paused frame cannot depend on a fresh upload.
            requestRgb888 = false;
            Compare(device, context, base, layer, &reference, {517, 481}, origin, Cover);
            requestRgb888 = true;
        }
        Compare(device, context, base, layer, &reference, {517, 481}, origin, Cover, high);
        transparent = true;
    }
}

// Independent BT.601 reference. Only YUV conversion allows one channel LSB
// for Q16 vs floating-point rounding. VQA, 565 and occlusion stay exact.
void Check_Yuv888(ID3D11Device& device, ID3D11DeviceContext& context, Dx11FrameRenderer& base, Source& source)
{
    Dx11MovieLayer layer;
    std::vector<unsigned> rgba(Width * Height);
    for (bool full : {false, true}) {
        const auto frame = source.Prepare(17 + full, 11 + full, full);
        Check(layer.Upload(device, context, frame, {}), "RGB888 YUV frame");
        for (int y = 0; y < Height; ++y) {
            for (int x = 0; x < Width; ++x) {
                const double luma = (frame.data[0][y * frame.pitch[0] + x] - (full ? 0 : 16)) * (full ? 1.0 : 255.0 / 219);
                const auto chroma = [&](int i) {
                    return (frame.data[i][y / 2 * frame.pitch[i] + x / 2] - 128) * (full ? 1.0 : 255.0 / 224);
                };
                const auto channel = [](double n) { return unsigned(std::clamp(n + 0.5, 0.0, 255.0)); };
                const double red = 1.402 * chroma(2), blue = 1.772 * chroma(1);
                const double green = -(0.299 * red + 0.114 * blue) / 0.587;
                rgba[y * Width + x] = 0xff000000u | channel(luma + red) |
                    (channel(luma + green) << 8) | (channel(luma + blue) << 16);
            }
        }
        Compare(device, context, base, layer, source.rgb, Logical, {}, Clear, rgba.data(), true);
        // Repeated serial must reuse the uploaded planes, including the range.
        std::memset(source.yuv->data[0], 0, Height * frame.pitch[0]);
        Check(layer.Upload(device, context, frame, {-37, -19}), "RGB888 retained YUV");
        const unsigned short ink[]{0, 0x1234, 0xffff};
        Check(layer.Set_Caption(device, context, {231, 89, 234, 90}, {3, 1}, ink, 6), "RGB888 cue");
        rgba[89 * Width + 232] = Rgba(ink[1]);
        rgba[89 * Width + 233] = Rgba(ink[2]);
        Compare(device, context, base, layer, source.rgb, {1365, 769}, {-37, -19}, Cover, rgba.data(), true);
        layer.Clear_Caption();
    }
}

void Run(ID3D11Device& device, ID3D11DeviceContext& context)
{
    Source source;
    Dx11MovieLayer layer;
    Dx11FrameRenderer base;
    std::vector<unsigned short> backdrop(Logical.cx * Logical.cy, Base);
    Check(SUCCEEDED(base.Initialize(device)) && SUCCEEDED(base.Upload(device, context, {
        backdrop.data(), Logical.cx, Logical.cy, Logical.cx * sizeof(unsigned short)})), "upload menu");
    Check_Vqa(device, context, base, *source.rgb);
    for (unsigned session = 1; session <= 2; ++session) {
        auto movie = source.Prepare(session, 1, false);
        Check(layer.Upload(device, context, movie, {0, 0}), "first frame");
        Compare(device, context, base, layer, source.rgb, Logical, {0, 0}, Clear);
        // Partial, pitched glyph upload. The first two columns fall outside
        // the movie. A zero pixel must expose the exact dithered frame.
        constexpr RECT cue{-2, 33, 3, 35};
        constexpr SIZE canvas{640, 255};
        unsigned short ink[2][7]{{1, 2, 0, 0xffe0, 0, 1, 1}, {3, 4, 0x001f, 0, 0xf800, 1, 1}};
        auto* row = reinterpret_cast<unsigned short*>(source.rgb->data[0] + 33 * source.rgb->linesize[0]);
        auto* next = reinterpret_cast<unsigned short*>(source.rgb->data[0] + 34 * source.rgb->linesize[0]);
        const auto a = row[1], b = next[0], c = next[2];
        Check(!layer.Set_Caption(device, context, cue, canvas, ink, 8), "reject short cue row");
        for (unsigned short color : {0xffe0, 0x07e0}) {
            row[1] = ink[0][3] = color;
            next[0] = ink[1][2];
            next[2] = ink[1][4];
            Check(layer.Set_Caption(device, context, cue, canvas, ink, sizeof ink[0]), "replace cue");
            Compare(device, context, base, layer, source.rgb, {1365, 769}, {0, 0}, Cover);
        }
        layer.Clear_Caption();
        row[1] = a;
        next[0] = b;
        next[2] = c;
        Compare(device, context, base, layer, source.rgb, Logical, {0, 0}, Clear);
        // A repeated serial relocates the existing frame, even after the decoder reuses its memory.
        std::memset(source.yuv->data[0], 0, Height * movie.pitch[0]);
        Check(layer.Upload(device, context, movie, {-37, -19}), "same serial");
        Compare(device, context, base, layer, source.rgb, {1365, 769}, {-37, -19}, Cover);
        movie = source.Prepare(session + 8, 2, true);
        Check(layer.Upload(device, context, movie, {219, 77}), "next frame");
        movie.pitch[1] = Width / 2 - 1;
        Check(!layer.Upload(device, context, movie, {0, 0}), "reject truncated UV pitch");
        Compare(device, context, base, layer, source.rgb, {517, 481}, {219, 77}, Cover);
        layer = {};
        Compare(device, context, base, layer, nullptr, {691, 395}, {}, Clear);
    }
    requestRgb888 = true;
    Check_Vqa(device, context, base, *source.rgb);
    Check_Yuv888(device, context, base, source);
    requestRgb888 = false;
}
} // namespace

int main(int argc, char** argv)
{
    if (argc != 2 || (std::strcmp(argv[1], "hardware") && std::strcmp(argv[1], "warp"))) return 2;
    if (!(av_get_cpu_flags() & AV_CPU_FLAG_SSSE3)) return 77;
    const bool hardware = !std::strcmp(argv[1], "hardware");
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    const auto result = D3D11CreateDevice(nullptr, hardware ? D3D_DRIVER_TYPE_HARDWARE : D3D_DRIVER_TYPE_WARP,
        nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &context);
    if (hardware && FAILED(result)) return 77;
    Check(SUCCEEDED(result), "create device");
    Run(*device.Get(), *context.Get());
    std::printf("PASS %s: RGB565 + RGB888 BIK YUV420P (limited/full), VQA indexed/RGB555/RGB565, captions, scaling, clipping and reset.\n", argv[1]);
    return 0;
}
