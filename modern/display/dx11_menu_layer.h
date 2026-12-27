// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "display_program.h"
#include "game_menu.h"
#include "dx11_menu_paint.h"
#include "trackbar_layout.h"
#include "window_viewport.h"

#include <d3d11.h>
#include <wrl/client.h>

#include <array>
#include <bit>
#include <utility>

namespace YR::Display {

// Composes source artwork over the current RGB565 frame, before the cursor.
// The frame renderer has already set a vertex shader and full-screen triangle.
class Dx11MenuLayer {
public:
    HWND Owner() const noexcept { return owner; }
    bool Has_Items() const noexcept { return visible != 0 || !paint.Empty(); }
    bool Has_Backdrop(HWND dialog) const noexcept { return owner == dialog && paint.Has_Backdrop(); }

    unsigned Draw_Backdrop(ID3D11DeviceContext& context, HWND dialog, SIZE client, SIZE logical,
        const RECT (&occlusion)[2]) const
    {
        // A transient strip sits above the shell and below movies, panels
        // and controls. It must never suppress the dialog's normal blits.
        if (owner != dialog || (!paint.Has_Backdrop() && !paint.Has_Transition())) return 0;
        const RECT viewport = WindowPresentation::Fit_Viewport(client, logical);
        if (IsRectEmpty(&viewport)) return 0;
        return paint.Draw(context, logical, viewport, occlusion, true);
    }

    bool Set_Paint(ID3D11DeviceContext& context, HWND dialog, HWND window,
        const MenuPaint& list, MenuPlane plane = MenuPlane::Control)
    {
        if (!dialog || !window || list.failed || (plane == MenuPlane::Backdrop && dialog != window)) return false;
        if (list.finish && (plane != MenuPlane::Transition || list.finish->dialog != dialog)) return false;
        if (dialog == owner) return paint.Set(context, window, list, plane);
        if (list.quads.empty()) return plane != MenuPlane::Transition;
        // Commit an owner change only after its first upload succeeds.
        // The old owner can remain visible if setup of a modal dialog fails.
        if (!paint.Replace(context, window, list, plane)) return false;
        owner = dialog;
        visible = 0;
        gripSize = {};
        numberFont = 0;
        return true;
    }

    void Select(HWND dialog) noexcept
    {
        if (owner == dialog) return;
        owner = dialog;
        paint.Clear();
        visible = 0;
        gripSize = {};
        numberFont = 0;
    }

    bool Has_Grip(HWND dialog) const noexcept { return owner == dialog && gripSize.cx > 0; }

    bool Remove(HWND window) noexcept
    {
        const unsigned before = visible;
        if (window == owner) {
            const bool hadItems = Has_Items();
            Select(nullptr);
            return hadItems;
        }
        // Hide/destroy and software fallback only provide an HWND. Check
        // at most nine visible slots on those events instead of maintaining
        // a second HWND index on every paint.
        for (unsigned pending = visible; pending; pending &= pending - 1) {
            const unsigned slot = std::countr_zero(pending);
            if (items[slot].window == window) visible &= ~(1u << slot);
        }
        return paint.Remove(window) || before != visible;
    }

    bool Upload_Grip(ID3D11DeviceContext& context, HWND dialog, SIZE size,
        const void* pixels, unsigned pitch)
    {
        if (!dialog || !pixels || !Valid_Size(size) || pitch < unsigned(size.cx) * 2
            || !Initialize(context) || !grip.Upload(context, size, DXGI_FORMAT_R16_UINT, pixels, pitch)) return false;
        Select(dialog);
        gripSize = size;
        return true;
    }

    bool Set_Grip(HWND dialog, HWND window, MenuItem item, RECT rect, int disabledAlpha) noexcept
    {
        const unsigned slot = static_cast<unsigned>(item);
        const SIZE size{rect.right - rect.left, rect.bottom - rect.top};
        if (!Has_Grip(dialog) || slot == 0 || slot >= items.size() || !Valid_Size(size)
            || size.cx > gripSize.cx || size.cy > gripSize.cy
            || disabledAlpha < -1 || disabledAlpha > 255) return false;
        Store(slot, window, rect, disabledAlpha);
        return true;
    }

    bool Has_Number_Art(HWND dialog, const void* bitmaps) const noexcept
    {
        return owner == dialog && numberFont && numberFont == reinterpret_cast<std::uintptr_t>(bitmaps);
    }

    bool Upload_Number_Art(ID3D11DeviceContext& context, HWND dialog, const MenuNumberArt& art)
    {
        auto valid = [](const MenuTrackImage& image) {
            return Valid_Size(image.size) && image.pixels && image.pitch >= unsigned(image.size.cx) * 2;
        };
        // Changing a live atlas would also change the other volume controls.
        if (!Has_Grip(dialog) || numberFont || !art.symbols || !art.bitmaps
            || art.stride <= 0 || art.stride > int(MenuTextureLimit)
            || art.height <= 0 || art.height > int(MenuTextureLimit)
            || art.symbolBytes < 1 + art.stride * art.height
            || !valid(art.left) || !valid(art.center) || !valid(art.right)
            || art.left.size.cx > TrackBarLayout::NumberWidth || art.right.size.cx > TrackBarLayout::NumberWidth
            || !digits.Ensure(context, {art.stride, 10 * art.height}, DXGI_FORMAT_R8_UINT)) return false;

        // Once per dialog/device, not per paint. The ten FNT symbols can be
        // non-contiguous. Upload their rows directly to fixed atlas slots to
        // avoid repacking a CPU image or transferring the entire font.
        for (unsigned i = 0; i < digitWidths.size(); ++i) {
            const unsigned index = art.symbols[L'0' + i];
            if (!index || int(index) > art.count) return false;
            const auto* glyph = art.bitmaps + std::size_t(index - 1) * art.symbolBytes;
            if (!*glyph || *glyph > art.stride * 8) return false;
            digitWidths[i] = *glyph;
            const D3D11_BOX box{0, i * art.height, 0, UINT(art.stride), (i + 1) * art.height, 1};
            context.UpdateSubresource(digits.texture.Get(), 0, &box, glyph + 1, art.stride, 0);
        }
        auto upload = [&](Image& image, const MenuTrackImage& source) {
            return image.Upload(context, source.size, DXGI_FORMAT_R16_UINT, source.pixels, source.pitch);
        };
        if (!upload(fieldLeft, art.left) || !upload(fieldCenter, art.center) || !upload(fieldRight, art.right)) return false;
        field = {art.left.size, art.center.size, art.right.size, art.height, TrackBarLayout::NumberWidth};
        fieldHeight = (std::max)(field.center.cy, (std::max)(field.left.cy, field.right.cy));
        numberFont = reinterpret_cast<std::uintptr_t>(art.bitmaps);
        return true;
    }

    bool Set_Track(ID3D11DeviceContext& context, HWND dialog, HWND window, MenuItem item,
        POINT position, const MenuTrack& track, int disabledAlpha, const void* pixels = nullptr, unsigned pitch = 0)
    {
        const unsigned slot = static_cast<unsigned>(item);
        const unsigned index = slot - static_cast<unsigned>(MenuItem::Detail);
        const SIZE size = track.size;
        if (!Has_Grip(dialog) || !window || index >= backgrounds.size()
            || size.cx <= 0 || size.cx > 512 || size.cy <= 0 || size.cy > LONG(MenuTextureLimit)) return false;
        const bool numbered = track.number >= 0;
        const int travelEnd = size.cx - (numbered ? TrackBarLayout::NumberWidth : 0);
        if (track.gripWidth <= 0 || track.gripWidth > travelEnd
            || track.gripLeft < 1 || track.gripLeft > travelEnd - track.gripWidth
            || track.number < -1 || track.number > 10
            || track.backgroundAlpha < -1 || track.backgroundAlpha > 255
            || disabledAlpha < -1 || disabledAlpha > 255) return false;

        RECT rect{position.x - 2, position.y - 2, position.x + size.cx + 2, position.y + size.cy + 2};
        TextLayout text{};
        if (numbered) {
            if (!numberFont || track.spacing < 0 || track.spacing >= field.width
                || track.lineHeight <= 0 || track.lineHeight > int(MenuTextureLimit)) return false;
            // DrawWideText(style 5) centers the advance including the final
            // spacing, and uses the font's line height rather than bitmap height.
            text.firstWidth = digitWidths[track.number == 10 ? 1 : track.number];
            text.secondWidth = track.number == 10 ? digitWidths[0] : 0;
            const int advance = text.firstWidth + track.spacing
                + (text.secondWidth ? text.secondWidth + track.spacing : 0);
            if (advance > field.width - 1) return false; // Wrapped text uses the original renderer.
            text.left = travelEnd + 1 + (field.width - 1 - advance) / 2;
            text.top = (size.cy - track.lineHeight) / 2;
            // The three trof*.pcx pieces start at y = -1 and can extend
            // below the bottom bevel of a short control.
            rect.bottom = (std::max)(rect.bottom, position.y + fieldHeight - 1);
        }
        const auto& previous = items[slot];
        if (pixels) {
            if (pitch < unsigned(size.cx) * 2
                || !backgrounds[index].Upload(context, size, DXGI_FORMAT_R16_UINT, pixels, pitch)) return false;
        } else if (!(visible & (1u << slot)) || previous.window != window || !previous.track.gripLeft
            || previous.rect.left != rect.left || previous.rect.top != rect.top
            || previous.track.size.cx != size.cx || previous.track.size.cy != size.cy
            || previous.track.backgroundAlpha != track.backgroundAlpha) {
            return false;
        }
        Store(slot, window, rect, disabledAlpha, track, text);
        return true;
    }

    bool Set_Decoration(ID3D11DeviceContext& context, HWND dialog, HWND window, RECT rect,
        const std::uint8_t* indices, const std::uint16_t* colors)
    {
        const SIZE size{rect.right - rect.left, rect.bottom - rect.top};
        if (!dialog || !indices || !colors || !Valid_Size(size) || !Initialize(context)
            || !decoration.Upload(context, size, DXGI_FORMAT_R8_UINT, indices, size.cx)) return false;
        context.UpdateSubresource(palette.Get(), 0, nullptr, colors, 0, 0);
        Select(dialog);
        const auto original = UiPalette888(colors);
        decoration888 = false;
        if (!original.empty()) {
            if (!palette888) {
                DevicePtr device;
                context.GetDevice(device.GetAddressOf());
                D3D11_BUFFER_DESC desc{};
                desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
                desc.ByteWidth = 256 * sizeof(BGRA8);
                device->CreateBuffer(&desc, nullptr, palette888.GetAddressOf());
            }
            if (palette888) {
                context.UpdateSubresource(palette888.Get(), 0, nullptr, original.data(), 0, 0);
                decoration888 = true;
            }
        }
        Store(0, window, rect, -1);
        return true;
    }

    unsigned Draw(ID3D11DeviceContext& context, HWND dialog, SIZE client, SIZE logical,
        const RECT (&occlusion)[2]) const
    {
        if (!Has_Items() || owner != dialog || (paint.Has_Transition() && MenuStripOnly::current == dialog)) return 0;
        const RECT viewport = WindowPresentation::Fit_Viewport(client, logical);
        if (IsRectEmpty(&viewport)) return 0;
        if (!visible) return paint.Draw(context, logical, viewport, occlusion);
        const SIZE extent{viewport.right - viewport.left, viewport.bottom - viewport.top};
        unsigned submitted = 0;
        context.PSSetShader(shader.Get(), nullptr, 0);
        const bool detailed = decoration888 && requestRgb888 && (visible & 1u);
        ID3D11Buffer* buffers[]{constants.Get(), palette.Get(), detailed ? palette888.Get() : nullptr};
        context.PSSetConstantBuffers(0, detailed ? 3 : 2, buffers);
        if (numberFont) {
            ID3D11ShaderResourceView* art[]{fieldLeft.view.Get(), fieldCenter.view.Get(),
                fieldRight.view.Get(), digits.view.Get()};
            context.PSSetShaderResources(2, 4, art);
        }
        // One draw per visible piece. The viewport limits GPU work to the
        // piece's covered pixels, even at non-integer scaling factors.
        for (unsigned pending = visible; pending; pending &= pending - 1) {
            const unsigned slot = std::countr_zero(pending);
            const auto& item = items[slot];
            const LONG left = viewport.left + Edge(item.rect.left, extent.cx, logical.cx);
            const LONG top = viewport.top + Edge(item.rect.top, extent.cy, logical.cy);
            const LONG right = viewport.left + Edge(item.rect.right, extent.cx, logical.cx);
            const LONG bottom = viewport.top + Edge(item.rect.bottom, extent.cy, logical.cy);
            if (left >= right || top >= bottom) continue;
            const D3D11_VIEWPORT area{float(left), float(top), float(right - left), float(bottom - top), 0, 1};
            context.RSSetViewports(1, &area);
            const Constants data{logical, {viewport.left, viewport.top}, extent,
                {item.rect.left, item.rect.top}, slot ? 0u : detailed ? 2u : 1u, item.disabledAlpha, gripSize,
                {occlusion[0], occlusion[1]}, item.track, field, item.text};
            context.UpdateSubresource(constants.Get(), 0, nullptr, &data, 0, 0);
            ID3D11ShaderResourceView* views[]{slot == 0 ? decoration.view.Get() : grip.view.Get(), nullptr};
            if (item.track.gripLeft) {
                views[1] = backgrounds[slot - static_cast<unsigned>(MenuItem::Detail)].view.Get();
                submitted |= MenuTrackDrawn;
            }
            context.PSSetShaderResources(0, 2, views);
            context.Draw(3, 0);
            submitted |= 1u << slot;
        }
        const D3D11_VIEWPORT restore{float(viewport.left), float(viewport.top),
            float(extent.cx), float(extent.cy), 0, 1};
        context.RSSetViewports(1, &restore);
        ID3D11ShaderResourceView* noViews[6]{};
        context.PSSetShaderResources(0, numberFont ? 6 : 2, noViews);
        ID3D11Buffer* noBuffers[3]{};
        context.PSSetConstantBuffers(0, detailed ? 3 : 2, noBuffers);
        return submitted | paint.Draw(context, logical, viewport, occlusion);
    }

private:
    using DevicePtr = Microsoft::WRL::ComPtr<ID3D11Device>;

    struct Image {
        Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
        UINT width{}, height{};

        bool Ensure(ID3D11DeviceContext& context, SIZE size, DXGI_FORMAT format)
        {
            if (UINT(size.cx) > width || UINT(size.cy) > height) {
                D3D11_TEXTURE2D_DESC desc{};
                desc.Width = (std::max)(width, std::bit_ceil(UINT(size.cx)));
                desc.Height = (std::max)(height, std::bit_ceil(UINT(size.cy)));
                desc.ArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
                desc.Format = format;
                desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                DevicePtr device;
                context.GetDevice(device.GetAddressOf());
                Image next;
                if (FAILED(device->CreateTexture2D(&desc, nullptr, next.texture.GetAddressOf()))
                    || FAILED(device->CreateShaderResourceView(next.texture.Get(), nullptr, next.view.GetAddressOf()))) return false;
                next.width = desc.Width;
                next.height = desc.Height;
                *this = std::move(next);
            }
            return true;
        }

        bool Upload(ID3D11DeviceContext& context, SIZE size, DXGI_FORMAT format,
            const void* data, UINT pitch)
        {
            if (!Ensure(context, size, format)) return false;
            const D3D11_BOX box{0, 0, 0, UINT(size.cx), UINT(size.cy), 1};
            context.UpdateSubresource(texture.Get(), 0, &box, data, pitch, 0);
            return true;
        }
    };

    struct FieldLayout {
        SIZE left, center, right;
        int glyphHeight, width;
    };
    struct TextLayout {
        int left, top, firstWidth, secondWidth;
    };
    struct Item {
        HWND window;
        RECT rect;
        int disabledAlpha;
        MenuTrack track{};
        TextLayout text{};
    };

    struct Constants {
        SIZE logical;
        POINT origin;
        SIZE extent;
        POINT position;
        UINT indexed;
        int disabledAlpha;
        SIZE gripSize;
        RECT occlusion[2];
        MenuTrack track;
        FieldLayout field;
        TextLayout text;
    };
    static_assert(sizeof(Constants) == 176);

    bool Initialize(ID3D11DeviceContext& context)
    {
        if (initialized) return shader != nullptr;
        initialized = true;
        DevicePtr device;
        context.GetDevice(device.GetAddressOf());
        Programs::Code code;
        if (FAILED(code.Load(Programs::MenuPS))) return false;
        D3D11_BUFFER_DESC desc{};
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        desc.ByteWidth = sizeof(Constants);
        if (FAILED(device->CreateBuffer(&desc, nullptr, constants.ReleaseAndGetAddressOf()))) return false;
        desc.ByteWidth = 256 * sizeof(std::uint16_t);
        return SUCCEEDED(device->CreateBuffer(&desc, nullptr, palette.ReleaseAndGetAddressOf()))
            && SUCCEEDED(device->CreatePixelShader(code.data(), code.size(),
                nullptr, shader.GetAddressOf()));
    }

    static bool Valid_Size(SIZE size) noexcept
    {
        return size.cx > 0 && size.cy > 0 && size.cx <= LONG(MenuTextureLimit) && size.cy <= LONG(MenuTextureLimit);
    }

    // First client pixel whose center maps to a given logical edge.
    static LONG Edge(LONG edge, LONG display, LONG source) noexcept
    {
        if (edge <= 0) return 0;
        if (edge >= source) return display;
        return LONG((2LL * edge * display + source - 1) / (2LL * source));
    }

    void Store(unsigned slot, HWND window, RECT rect, int disabledAlpha, const MenuTrack& track = {},
        TextLayout text = {}) noexcept
    {
        items[slot] = {window, rect, disabledAlpha, track, text};
        visible |= 1u << slot;
    }

    HWND owner{};
    Dx11MenuPaint paint;
    unsigned visible{};
    SIZE gripSize{};
    bool initialized{};
    std::array<Item, static_cast<unsigned>(MenuItem::Count)> items{};
    std::array<Image, static_cast<unsigned>(MenuItem::Count) - static_cast<unsigned>(MenuItem::Detail)> backgrounds{};
    std::uintptr_t numberFont{};
    std::array<int, 10> digitWidths{};
    FieldLayout field{};
    LONG fieldHeight{};
    Image fieldLeft, fieldCenter, fieldRight, digits;
    Image grip, decoration;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> shader;
    Microsoft::WRL::ComPtr<ID3D11Buffer> constants, palette, palette888;
    bool decoration888{};
};

} // namespace YR::Display
