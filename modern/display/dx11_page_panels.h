// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "display_program.h"
#include "dx11_page.h"
#include "window_viewport.h"
#include <array>

namespace YR::Display {

template<size_t Capacity, bool Retained = (Capacity == 1)>
class PagePanelSet {
public:
    HWND Owner() const { return visible ? owner : nullptr; }

    PageCommands* Begin(HWND dialog, HWND control, PanelSlot slot, RECT rect, const void* source)
    {
        if (!dialog || !control || unsigned(slot) >= items.size() || IsRectEmpty(&rect)
            || rect.right - rect.left > 2048 || rect.bottom - rect.top > 2048) return nullptr;
        if (owner != dialog) {
            items = {};
            if constexpr (Retained) lists = {};
            visible = 0;
            owner = dialog;
        }
        selected = unsigned(slot);
        auto& item = items[selected];
        visible &= ~(1ull << selected);
        item.control = control;
        item.rect = rect;
        item.source = source;
        auto& commands = lists[Retained ? selected : 0];
        commands.Clear();
        commands.origin = {rect.left, rect.top};
        return &commands;
    }

    bool Commit(ID3D11Device& device, ID3D11DeviceContext& context)
    {
        if (!owner || !Initialize(device)) return false;
        auto& item = items[selected];
        const auto& r = item.rect;
        if (!item.control || !item.image.Panel(device, context, {r.right - r.left, r.bottom - r.top},
                lists[Retained ? selected : 0], shared)) return false;
        visible |= 1ull << selected;
        return true;
    }

    // The pause panel and each of its independently repainted children own
    // their commands. A child may paint before its dialog becomes the top HWND.
    PageCommands* Begin_Control(HWND dialog, HWND control, PanelSlot slot, RECT rect) requires Retained
    {
        if (owner != dialog || !(visible & 1) || !unsigned(slot) || control == dialog) return nullptr;
        return Begin(dialog, control, slot, rect, nullptr);
    }

    PageCommands* Begin_Field(HWND dialog, HWND control, PanelSlot slot, RECT outer, RECT field) requires Retained
    {
        if (slot != PanelSlot::PauseEditFrame && slot != PanelSlot::PauseListFrame) return nullptr;
        auto* list = Begin_Control(dialog, control, slot, outer);
        return list && list->Pause_Patch_From(lists[0], field) ? list : nullptr;
    }

    bool Field_Ready(HWND dialog, HWND control, PanelSlot slot, RECT outer) const requires Retained
    {
        const auto i = unsigned(slot);
        return owner == dialog && i < Capacity && (visible & (1ull << i)) && items[i].control == control
            && EqualRect(&items[i].rect, &outer);
    }

    RECT Field_Bounds(PanelSlot slot) const requires Retained
    {
        const auto i = unsigned(slot);
        return i < Capacity && (visible & (1ull << i)) ? items[i].rect : RECT{};
    }

    bool Recover_Field(void* pixels, unsigned pitch, SIZE size, RECT& field) const requires Retained
    {
        if (!(visible & 1) || !pixels || IsRectEmpty(&field) || field.left < 0 || field.top < 0
            || field.right > size.cx || field.bottom > size.cy || pitch < size.cx * 2u) return false;
        // Begin_Field verified the first two commands. Use the undecorated
        // source even after a child move has discarded both of its images.
        auto* dest = static_cast<unsigned char*>(pixels) + field.top * pitch + field.left * 2;
        lists[0].Replay(dest, pitch, field.right - field.left, field.bottom - field.top,
            {field.left, field.top}, 2);
        field = {};
        return true;
    }

    void Replay_Controls(void* pixels, unsigned pitch, RECT area) const requires Retained
    {
        // Only a modal capture needs CPU pixels. Skip the art (bit zero)
        // and replay only occupied children intersecting its local surface.
        for (auto bits = visible & ~1ull; bits; bits &= bits - 1) {
            const unsigned i = std::countr_zero(bits);
            RECT part{};
            if (IntersectRect(&part, &items[i].rect, &area)) {
                // Mirror the panel viewport, including the edge hidden by a
                // sibling scrollbar. The modal surface can have a wider pitch.
                auto* dest = static_cast<unsigned char*>(pixels) + (part.top - area.top) * pitch
                    + (part.left - area.left) * 2;
                lists[i].Replay(dest, pitch, part.right - part.left, part.bottom - part.top, {part.left, part.top});
            }
        }
    }

    void Release_Device() noexcept requires Retained
    {
        shared = {};
        shader.Reset();
        geometry.Reset();
        // Release even an incomplete upload on device loss.
        for (auto& item : items) item.image = {};
    }

    bool Recreate(ID3D11Device& device, ID3D11DeviceContext& context) requires Retained
    {
        Release_Device();
        // Rebuild just the visible images, without re-entering owner draw
        // or depending on the font or MIX resources still being loaded.
        for (auto bits = visible; bits; bits &= bits - 1) {
            selected = std::countr_zero(bits);
            if (!Commit(device, context)) return false;
        }
        return true;
    }

    bool Remove(HWND window)
    {
        if (!window) return false;
        if (window == owner) {
            owner = nullptr;
            items = {};
            lists = {};
            return std::exchange(visible, 0) != 0;
        }
        // Only visible handles can require a repaint on hide, move or
        // destruction. This avoids a second HWND map on the paint path.
        bool removed = false;
        for (auto bits = visible; bits; bits &= bits - 1) {
            const unsigned slot = std::countr_zero(bits);
            if (items[slot].control == window) {
                items[slot] = {};
                if constexpr (Retained) lists[slot] = {};
                visible &= ~(1ull << slot);
                if constexpr (!Retained) return true;
                // A field owns both an immutable frame and a changing text layer.
                removed = true;
            }
        }
        return removed;
    }

    bool Has_Preview(HWND dialog, HWND control, const void* source) const noexcept
    {
        const auto& item = items[unsigned(PanelSlot::Preview)];
        return source && dialog == owner && (visible & (1ull << unsigned(PanelSlot::Preview)))
            && item.control == control && item.source == source;
    }

    bool Has_Map_Progress() const noexcept
    {
        constexpr unsigned slot = unsigned(PanelSlot::MapProgress);
        return (visible & (1ull << slot)) && items[slot].source == owner;
    }

    bool Remove_Preview(const void* source)
    {
        auto& item = items[unsigned(PanelSlot::Preview)];
        return source && item.source == source && Remove(item.control);
    }

    std::uint64_t Draw(ID3D11DeviceContext& context, HWND dialog, SIZE client, SIZE logical, const RECT (&cover)[2])
    {
        if (!visible || owner != dialog) return 0;
        const auto vp = WindowPresentation::Fit_Viewport(client, logical);
        if (IsRectEmpty(&vp)) return 0;
        const SIZE extent{vp.right - vp.left, vp.bottom - vp.top};
        context.PSSetShader(shader.Get(), nullptr, 0);
        context.PSSetConstantBuffers(0, 1, geometry.GetAddressOf());
        std::uint64_t drawn = 0;
        // One draw per visible image, restricted to its mapped screen area.
        for (auto bits = visible; bits; bits &= bits - 1) {
            const unsigned slot = std::countr_zero(bits);
            const auto& item = items[slot];
            const RECT r = item.rect;
            const LONG l = Edge(r.left, extent.cx, logical.cx), t = Edge(r.top, extent.cy, logical.cy);
            const LONG w = Edge(r.right, extent.cx, logical.cx) - l, h = Edge(r.bottom, extent.cy, logical.cy) - t;
            if (w <= 0 || h <= 0) continue;
            const D3D11_VIEWPORT area{float(vp.left + l), float(vp.top + t), float(w), float(h), 0, 1};
            context.RSSetViewports(1, &area);
            const Constants values{logical, {vp.left, vp.top}, extent, {r.left, r.top},
                {cover[0], cover[1]}, UINT(r.right - r.left),item.image.ColorView() ? 1u : 0u};
            context.UpdateSubresource(geometry.Get(), 0, nullptr, &values, 0, 0);
            ID3D11ShaderResourceView* input[]{item.image.View(),item.image.ColorView()};
            context.PSSetShaderResources(0,2,input);
            context.Draw(3, 0);
            drawn |= 1ull << slot;
        }
        ID3D11ShaderResourceView* empty[2]{};
        context.PSSetShaderResources(0,2,empty);
        ID3D11Buffer* none{};
        context.PSSetConstantBuffers(0, 1, &none);
        const D3D11_VIEWPORT restore{float(vp.left), float(vp.top), float(extent.cx), float(extent.cy), 0, 1};
        context.RSSetViewports(1, &restore);
        return drawn;
    }

private:
    static LONG Edge(LONG p, LONG display, LONG logical)
    {
        return LONG((2LL * (std::clamp)(p, 0L, logical) * display + logical - 1) / (2LL * logical));
    }

    struct Item {
        HWND control{};
        RECT rect{};
        const void* source{};
        Dx11Page image;
    };
    struct Constants {
        SIZE logical;
        POINT origin;
        SIZE extent;
        POINT position;
        RECT cover[2];
        UINT width,hasColors888,pad[2];
    };
    static_assert(sizeof(Constants) == 80);
    bool Initialize(ID3D11Device& device)
    {
        if (shader) return true;
        Programs::Code code;
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = sizeof(Constants);
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        return SUCCEEDED(code.Load(Programs::PanelPS))
            && SUCCEEDED(device.CreateBuffer(&desc, nullptr, geometry.ReleaseAndGetAddressOf()))
            && SUCCEEDED(device.CreatePixelShader(code.data(), code.size(), nullptr,
                shader.GetAddressOf()));
    }

    HWND owner{};
    static_assert(Capacity > 0 && Capacity <= 64);
    unsigned selected{};
    std::uint64_t visible{};
    std::array<PageCommands, Retained ? Capacity : 1> lists;
    Dx11Page shared;
    std::array<Item, Capacity> items{};
    Microsoft::WRL::ComPtr<ID3D11Buffer> geometry;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> shader;
};

using Dx11PagePanels = PagePanelSet<unsigned(PanelSlot::Count)>;
using Dx11PausePanels = PagePanelSet<unsigned(PanelSlot::PauseCount), true>;

} // namespace YR::Display
