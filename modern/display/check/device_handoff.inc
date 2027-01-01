// SPDX-License-Identifier: GPL-3.0-or-later
// Include globally with YR_DEVICE_HANDOFF_FACTORY before dx11_presenter.cpp;
// undef YR_CHECK_CREATE_DEVICE immediately after that cpp. Include again inside
// CheckWorldOverlap's viewportOnly branch, after seed/begin/released exist.
#if defined(YR_DEVICE_HANDOFF_FACTORY)
#include "local_device.h"
#include <memory>
#include <new>

namespace ViewportDeviceHandoff {
inline std::unique_ptr<YR::Check::LocalDevice> local;

HRESULT Create(IDXGIAdapter* adapter, D3D_DRIVER_TYPE driver, HMODULE software, UINT flags,
    const D3D_FEATURE_LEVEL* levels, UINT count, UINT sdk, ID3D11Device** device,
    D3D_FEATURE_LEVEL* level, ID3D11DeviceContext** context)
{
    char enabled[2]{};
    const bool isolated = GetEnvironmentVariableA("YR_X64_VIEWPORT_DEVICE", enabled, sizeof enabled) == 1 &&
        enabled[0] == '1';
    if (isolated && !local) {
        local.reset(new (std::nothrow) YR::Check::LocalDevice);
        if (!local) return E_OUTOFMEMORY;
        // The caller runs this branch in a dedicated hardware process.
        // Never substitute a synthetic HRESULT or silently certify WARP.
        return local->setup = local->Create(adapter, flags, levels, count, device, level, context);
    }
    return D3D11CreateDevice(adapter, driver, software, flags, levels, count, sdk, device, level, context);
}
} // namespace ViewportDeviceHandoff

#define YR_CHECK_CREATE_DEVICE ViewportDeviceHandoff::Create
#else
    auto* const removed = ViewportDeviceHandoff::local.get();
    CHECK(removed && removed->setup == S_OK && removed->pid == GetCurrentProcessId());
    CHECK(!p.Uses_Warp() && display.overlap.crossTick && !RasterStart::pending);
    DWORD ownerProcess{};
    CHECK(GetWindowThreadProcessId(window, &ownerProcess) == GetCurrentThreadId() &&
        ownerProcess == removed->pid && !IsWindowVisible(window));
    ID3D11Device* originalDevice{};
    ID3D11DeviceContext* originalContext{};
    CHECK(p.Get_Device(originalDevice, originalContext) && originalDevice == removed->wrapped.Get());
    Microsoft::WRL::ComPtr<IUnknown> underlying, created;
    CHECK(SUCCEEDED(removed->bridge->GetD3D12Device(IID_PPV_ARGS(&underlying))) &&
        SUCCEEDED(removed->owner.As(&created)) && underlying.Get() == created.Get());
    CHECK(removed->owner->GetDeviceRemovedReason() == S_OK && originalDevice->GetDeviceRemovedReason() == S_OK);
    const auto originalPublication = RenderDevicePublication::Read().generation;
    const auto producer = SpriteDetail::ProducerCapture::Read(false);
    CHECK(producer.Current() && producer.device == originalPublication);
    CHECK(originalPublication);

    const bool wasHeld = RasterStart::hold;
    struct RestoreDeviceHandoff {
        bool hold;
        ~RestoreDeviceHandoff() { RasterStart::hold = hold; }
    } restoreDeviceHandoff{wasHeld};
    RasterStart::hold = true;
    CHECK(begin() && RasterStart::pending && p.World_Raster_Busy() && tail.CanContinue());
    CHECK(published.depth.empty() && published.alpha.empty());
    const auto failedTicket = Pending_Battle_Work();
    const auto beforeFailure = accepted;
    const auto oldLogical = display.presentedLogical;
    const auto oldClient = display.presentedClient;
    WindowPresentation::MappedPoint beforePoint{};
    constexpr POINT clientPoint{X, Y};
    CHECK(WindowPresentation::GameWindow.Map_Client_Point(window, clientPoint, beforePoint));
    BattlePresentTail next;
    CHECK(tail.PassTo(next) && !tail && next && Pending_Battle_Work() == failedTicket);
    {
        BattlePresentScope input(true, &next);
        CHECK(input.Local() && next.HasPreparationTime() && RasterStart::pending &&
            p.World_Raster_Busy() && Sprite_Raster_In_Flight() && published.publication.Detached());
        CHECK(!source.Is_Locked() && !borrowed && accepted == beforeFailure);
        CHECK(producer.Current(true) && !producer.Current());
        // Remove only the D3D12 device created in this fixture process.
        // The genuine worker is still held; its join below submits it on
        // the removed device, rather than replacing output with a fake failure.
        removed->owner->RemoveDevice();
        CHECK(removed->owner->GetDeviceRemovedReason() == DXGI_ERROR_DEVICE_REMOVED &&
            originalDevice->GetDeviceRemovedReason() == DXGI_ERROR_DEVICE_REMOVED);
        next.Finish();
        // The input scope suppresses immediate reentrant recovery. Inspect
        // the failed return before a lock/read/paint can hide a leaked loan.
        CHECK(!next && !RasterStart::pending && !Pending_Battle_Work());
        CHECK(!p.World_Raster_Active() && !Sprite_Raster_In_Flight() &&
            !published.publication.Detached() && !display.overlayFrame.Active());
        CHECK(!source.Is_Locked() && !borrowed && accepted == beforeFailure &&
            display.lastFailure == DXGI_ERROR_DEVICE_REMOVED && display.recovery.rebuild);
        // No replacement yet. The generation is still published, but this
        // device must already refuse both kinds of CPU recording.
        CHECK(RenderDevicePublication::Read().generation == originalPublication &&
            !producer.Current() && !producer.Current(true) && !Game_Sprite_Capture_Device(true));
        CHECK(!published.uploaded && !published.changes.previousRevision &&
            published.depth.size() == Width * Height && published.alpha.size() == Width * Height &&
            published.depth[Sample] == 0xffff && published.alpha[Sample] == 17);
        CHECK(display.presentedLogical.cx == oldLogical.cx && display.presentedLogical.cy == oldLogical.cy &&
            display.presentedClient.cx == oldClient.cx && display.presentedClient.cy == oldClient.cy);
        WindowPresentation::MappedPoint afterPoint{};
        CHECK(WindowPresentation::GameWindow.Map_Client_Point(window, clientPoint, afterPoint) &&
            afterPoint.client.x == beforePoint.client.x && afterPoint.client.y == beforePoint.client.y &&
            afterPoint.logical.x == beforePoint.logical.x && afterPoint.logical.y == beforePoint.logical.y &&
            afterPoint.inside == beforePoint.inside);
    }
    // No seed(): reconstruct the returned commands, depth/alpha and HUD on
    // the replacement device, using the normal window paint/recovery path.
    Request_Game_Present();
    CHECK(Paint() && released() && accepted == beforeFailure + 1 && !bad && !mismatches);
    ID3D11Device* replacementDevice{};
    ID3D11DeviceContext* replacementContext{};
    CHECK(p.Get_Device(replacementDevice, replacementContext) && replacementDevice != originalDevice &&
        replacementDevice->GetDeviceRemovedReason() == S_OK &&
        RenderDevicePublication::Read().generation != originalPublication);
    CHECK(display.lastFailure == S_OK && !display.recovery.rebuild && !display.recovery.retryAt &&
        published.uploaded && published.changes.previousRevision);
    const auto replacement = SpriteDetail::ProducerCapture::Read(false);
    CHECK(!producer.Current(true) && !producer.Current() &&
        replacement.device == (p.Uses_Warp() ? 0 : RenderDevicePublication::Read().generation));
    CHECK(published.depth[Sample] == 0xffff && published.alpha[Sample] == 17);
    // Match() reads the real swap buffer and checks the lit pixel, its raw
    // neighbor and the retained HUD. Sparse followups prove that restored
    // alpha and depth are functional, not merely returned vector sizes.
    const auto redrawDeviceHandoff = [&](unsigned color) -> bool {
        expected = color;
        published.uploaded = false;
        Request_Game_Present();
        const auto before = accepted;
        Battle(&tail);
        tail.Finish();
        CHECK(released() && !RasterStart::pending && accepted == before + 1 &&
            !bad && !mismatches && display.lastFailure == S_OK && published.uploaded);
        return true;
    };
    constexpr ScenePlaneRect sprite{X, Y, X + 1, Y + 1};
    published.alpha[Sample] = 127;
    published.alphaPatches.Add(published.changes.alpha, sprite);
    CHECK(redrawDeviceHandoff(Blue));
    published.depth[Sample] = 99;
    published.depthPatches.Add(published.changes.depth, sprite);
    CHECK(redrawDeviceHandoff(Red));
    published.depth[Sample] = 0xffff;
    published.depthPatches.Add(published.changes.depth, sprite);
    CHECK(redrawDeviceHandoff(Blue));
    End_Battle_Work(failedTicket, BattleEnd::Complete);
    CHECK(!Pending_Battle_Work() && released() && !bad && !mismatches);
    std::puts("PASS process-local runtime device removal after cross-input handoff: failed loan returned, mapping preserved, replacement pixels/HUD/alpha/Z rebuilt.");
    return true;
#endif
