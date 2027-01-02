// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <windows.h>
#include "frame_damage.h"
#include "screenshot_frame.h"
#include "window_resource.h"
#include "scene_motion.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11ShaderResourceView;
struct IDXGIAdapter;

namespace YR::Display {

struct Rgb565FrameView {
    const void* pixels;
    std::uint32_t width;
    std::uint32_t height;
    std::size_t pitch;
};

struct SpriteRasterInput;
struct BattleHudView;
struct ScenePresentation;
struct WaterView;
struct PendingSceneComposition;
class SceneColors888;
struct CursorView;

enum class Dx11Driver {
    HardwareThenWarp,
    HardwareOnly,
    BattleHardware, // Require FL11 before attaching a swap chain to the game window.
    WarpOnly,
};

enum class GpuPreference { HighPerformance, MinimumPower };

// Construct, use and destroy on the HWND's window thread. The caller owns the HWND
// and must release the presenter before destroying it.
class Dx11Presenter {
public:
    Dx11Presenter();
    ~Dx11Presenter();

    Dx11Presenter(const Dx11Presenter&) = delete;
    Dx11Presenter& operator=(const Dx11Presenter&) = delete;

    HRESULT Initialize(HWND window, Dx11Driver driver = Dx11Driver::HardwareThenWarp,
        GpuPreference preference = GpuPreference::HighPerformance);
    // Zero client size suspends presentation and preserves the last frame.
    HRESULT Resize(std::uint32_t clientWidth, std::uint32_t clientHeight);

    // The source is native-endian RGB565, top down, and borrowed only for the call.
    HRESULT Submit(Rgb565FrameView frame, FrameDamage damage = FrameDamage::Full());
    // Only this failure permits resubmitting with the retained bar attached.
    static constexpr HRESULT MissingSpriteOutput = MAKE_HRESULT(SEVERITY_ERROR, FACILITY_ITF, 0x601);
    HRESULT Submit_Sprite_Scene(const SpriteRasterInput& scene, const SceneColors888* colors = nullptr,
        const ScenePresentation* snapshot = nullptr, PendingSceneComposition* pending = nullptr);
    // Consume once in draw(), after source release and before HUD/cursor.
    // Unused claims expire on leaving that draw, including failed release.
    HRESULT Compose_Scene(PendingSceneComposition& pending);
    // One sealed, immutable world loan. Begin is inside draw(), Finish is on
    // the window thread before the next draw(). No source span survives Finish.
    bool Begin_World_Raster(const SpriteRasterInput& scene, const SceneColors888* colors,
        const ScenePresentation& settings) noexcept;
    HRESULT Finish_World_Raster(PendingSceneComposition& out, bool cancel = false) noexcept;
    bool World_Raster_Active() const noexcept;
    // A scheduling hint only. Finish_World_Raster still joins the callback
    // before reading its output, even after the ready flag is published.
    bool World_Raster_Busy() const noexcept;
    static bool World_Raster_Enabled() noexcept;
    HRESULT Submit_Page(ID3D11ShaderResourceView& pixels, SIZE logical,
        ID3D11ShaderResourceView* colors = nullptr);
    // Overlay the borrowed cursor after a successful submission inside Draw_Then_Present.
    HRESULT Draw_Cursor(const CursorView& cursor, SIZE logical);
    HRESULT Draw_Battle_Hud(const BattleHudView& hud);
    // Only during a successful Draw_Then_Present draw, after overlays and before cursor.
    bool Capture_Screenshot(const ScreenshotConsumer& consume);
    void Allow_Upscale(bool allow) noexcept;
    bool Retains_Sprite_Scene() const noexcept;
    bool Can_Stage_Bins(unsigned width, unsigned height, std::size_t commands, std::size_t rows) const noexcept;
    void Update_Clouds(float time, float opacity) noexcept;

    // Additional display-only samples may only use an acknowledged hardware
    // scene. A busy flip is dropped, never converted to a queued or sync flip.
    struct SampleSource {
        std::uint64_t device{}, scene{};
        float waves{}, clouds{};
        WaterView At(const WaterView& from, float fraction) const noexcept;
        explicit operator bool() const noexcept { return device && scene; }
    };
    SampleSource Sample_Source(unsigned tick) const noexcept;
    HRESULT Present_Sample(SampleSource, float fraction, const BattleHudView&, const CursorView&, SIZE,
        SceneMotion poses = {}, MotionResult* result = nullptr, bool force = true);
    bool Uses_Warp() const noexcept;
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
    bool Calibrate(unsigned width,unsigned height);
#endif
    static HRESULT Probe_Hardware() noexcept;
    // Submit/Redraw inside draw issue rendering commands. The swap-chain
    // Present runs after draw returns S_OK and has released its source.
    // Only an explicitly eligible local battle may leave one complete flip
    // buffer pending. Finish it on this thread before drawing or resizing.
    static constexpr HRESULT Queued = MAKE_HRESULT(SEVERITY_SUCCESS, FACILITY_ITF, 0x602);
    HRESULT Draw_Then_Present(const std::function<HRESULT()>& draw, bool allowQueue = false);
    bool Has_Queued_Present() const noexcept;
    std::uint64_t Queued_Ticket() const noexcept;
    bool Presenting() const noexcept;
    bool Queued_Frame_Current() const noexcept;
    HRESULT Finish_Queued_Present(bool discard = false) noexcept;
    // S_FALSE indicates a suspended window or no uploaded frame.
    HRESULT Redraw();
    // A value-only capability, never an immediate-context borrow. Independent
    // work owns its inputs and may overlap a submitted raster.
    std::uint64_t Sprite_Capture_Device(bool independent) const noexcept;
    bool Get_Device(ID3D11Device*& device, ID3D11DeviceContext*& context) const noexcept;
    // Stop accepting borrows now. The enclosing display operation releases
    // dependent pages, menus and the presenter together on its final Reset.
    void Suspend_For_Stop() noexcept;
    void Reset() noexcept;

private:
    // Checked before reading any mutable presenter or D3D state.
    bool Owner_Thread() const noexcept;
    class Operation;
    const DWORD ownerThread = GetCurrentThreadId();
    unsigned operations{};
    bool resetRequested{};
    bool heldForStop{};
    // Per owner, survives device replacement. Zero denotes no pending flip.
    std::uint64_t flipSerial{};
    bool rasterBorrowed{}; // Owner-only gate; callback never reads the presenter.
    HRESULT Redraw_Scene(const ScenePresentation& settings, const WaterView* sample = nullptr,
        MotionTiles tiles = {});
    HRESULT Present_Frame(bool allowQueue, bool retry, bool sample = false) noexcept;
    template<class Draw>
    HRESULT Draw_Frame(const Draw& draw, bool allowQueue, bool sample);
    HRESULT InitializeAdapter(HWND window, RECT client, IDXGIAdapter* adapter, bool warp, bool requireBattle = false);
    struct State;
    WindowResource<State> state;
    bool* deferredPresent = nullptr;
    bool allowUpscale = true;
};

} // namespace YR::Display
