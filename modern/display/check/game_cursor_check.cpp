// SPDX-License-Identifier: GPL-3.0-or-later
// Run check_battlefield_anim.ps1 -Fixture game_cursor_check with the Release x64 game objects.
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "_convert.h"
#include "_rect.h"
#include "_surface.h"
#include "bsurface.h"
#include "convert.h"
#include "dsurface.h"
#include "globals.h"
#include "goptions.h"
#include "wwmous.h"

#include "../dx11_cursor.h"
#include "../cursor_frame.h"
#include "../cursor_motion.h"
#include "../dx11_frame_renderer.h"
#include "../cpu_presenter.h"
#include "game/ui_tutorial_paint.h"
#include "../game_display.h"
#include "../window_presentation.h"
#include <d3d11.h>
#include <wrl/client.h>
#include <cstdio>
#include <cstring>
#include <memory>
#include <thread>
#include "game/frame_cost.h"

extern HWND MainWindow;
extern HANDLE DAT_00B78168;
bool Replace_Window_Surface(DSurface* surface);

namespace {
using namespace YR::Display;
using Microsoft::WRL::ComPtr;

constexpr unsigned short Background = 0x634d;

bool TestCursorOwnership()
{
    CursorFrame captured;
    unsigned char indices[]{1, 2, 3, 255};
    unsigned short palette[256]{};
    BGRA8 high[256]{};
    palette[255] = 0x0e33;
    high[255].word = 0xff223344;
    const CursorView live{-3, 2, 2, 2, indices, palette, high};
    if (!captured.Capture(live)) return false;
    indices[3] = 0;
    palette[255] = 0;
    high[255].word = 0;
    const auto& copy = captured.View();
    if (copy.x != -3 || copy.y != 2 || copy.indices[3] != 255 ||
        copy.palette[255] != 0x0e33 || copy.colors.size() != 256 || copy.colors[255].word != 0xff223344)
        return false;
    CursorMotion latch, nested;
    auto moved = copy;
    if (CursorMotion::Publish(0, 0) || !latch.Open(0, 5) || nested.Open(0, 0)) return false;
    bool ok = false;
    std::thread producer([&] { ok = CursorMotion::Publish(11, 12) && CursorMotion::Publish(7, -2); });
    producer.join();
    if (!ok || !latch.Take(moved) || moved.x != 4 || moved.y != -5 || moved.indices != copy.indices ||
        moved.palette != copy.palette || moved.colors.data() != copy.colors.data() || copy.x != -3 ||
        latch.Take(moved) || CursorMotion::Publish(1, 1)) return false;
    if (!latch.Open(7, 8) || !CursorMotion::Publish(1, 1)) return false;
    CursorMotion::Revoke();
    if (nested.Open(1, 1) || CursorMotion::Publish(2, 2) || latch.Take(moved)) return false;
    if (latch.Open(32768, 0) || !latch.Open(0, 0) || CursorMotion::Publish(0, -32769) ||
        latch.Take(moved)) return false;
    {
        CursorMotion refused;
        if (!refused.Open(0, 0) || !CursorMotion::Publish(1, 1)) return false;
    }
    if (CursorMotion::Publish(2, 2) || !nested.Open(4, 5) || nested.Take(moved)) return false;
    if (captured.Capture({0, 0, UINT_MAX, 256, indices, palette}) || captured.View().indices) return false;
    return captured.Capture({}) && !captured.View().palette && captured.View().colors.empty();
}

// Two uncompressed frames with different offsets within the SHP canvas.
struct Frames {
    SHPFile file{};
    SHPFrame second{};
    unsigned char firstPixels[12]{1, 0, 2, 255, 0, 2, 1, 0, 255, 2, 0, 1};
    unsigned char nextPixels[6]{2, 255, 0, 1, 0, 2};

    Frames()
    {
        file.Width = file.Height = 8;
        file.Count = 2;
        auto& first = file.Frames[0];
        first.Left = 1;
        first.Top = 2;
        first.Width = 4;
        first.Height = 3;
        first.Flags = 1;
        first.Offset = static_cast<int>(firstPixels - reinterpret_cast<unsigned char*>(&file));
        second.Left = 2;
        second.Top = 1;
        second.Width = 3;
        second.Height = 2;
        second.Flags = 1;
        second.Offset = static_cast<int>(nextPixels - reinterpret_cast<unsigned char*>(&file));
    }
};

bool Replace(int width, int height)
{
    std::unique_ptr<DSurface> next(DSurface::Create_Memory_Surface(width, height));
    if (!next || !next->Fill(Background) || !Replace_Window_Surface(next.get())) return false;
    next.release(); // The game's VisibleSurface now owns it.
    return true;
}

struct Fixture {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    Dx11FrameRenderer renderer;
    Dx11Cursor cursor;

    bool Draw(WWMouseClass& mouse, bool shown)
    {
        const SIZE size{VisibleSurface->Get_Width(), VisibleSurface->Get_Height()};
        std::unique_ptr<DSurface> reference(DSurface::Create_Memory_Surface(size.cx, size.cy));
        if (!reference || !reference->Fill(Background)) return false;
        const Rect expected = shown ? mouse.Matching_Rect() : RECT_NONE;
        if (shown) {
            // Use the original CPU draw on a private reference surface, never the window surface.
            const Rect saved = mouse.Rect1;
            mouse.Rect1 = expected;
            mouse.Raw_Draw_Mouse(reference.get(), 0, 0);
            mouse.Rect1 = saved;
        }

        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = size.cx;
        desc.Height = size.cy;
        desc.ArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
        desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        desc.BindFlags = D3D11_BIND_RENDER_TARGET;
        ComPtr<ID3D11Texture2D> output, staging;
        ComPtr<ID3D11RenderTargetView> target;
        if (FAILED(device->CreateTexture2D(&desc, nullptr, output.GetAddressOf())) ||
            FAILED(device->CreateRenderTargetView(output.Get(), nullptr, target.GetAddressOf()))) return false;

        bool drawn = false;
        CursorFrame captured;
        if (!Read_Window_Frame([&](const WindowPresentation::FrameView& frame) {
                const auto image = Get_Game_Cursor();
                if (frame.width != size.cx || frame.height != size.cy || bool(image.indices) != shown ||
                    bool(image.palette) != shown || image.x != expected.X || image.y != expected.Y ||
                    image.width != static_cast<unsigned>(expected.Width) ||
                    image.height != static_cast<unsigned>(expected.Height)) return;
                if (FAILED(renderer.Upload(*device.Get(), *context.Get(),
                        {frame.pixels, desc.Width, desc.Height, frame.pitch}))) return;
                drawn = renderer.Draw(*context.Get(), *target.Get(), desc.Width, desc.Height)
                    && captured.Capture(image);
            }) || !drawn) return false;
        if (VisibleSurface->Is_Locked() ||
            cursor.Draw(*context.Get(), *target.Get(), size, size, captured.View()) != S_OK) return false;

        desc.BindFlags = 0;
        desc.Usage = D3D11_USAGE_STAGING;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        if (FAILED(device->CreateTexture2D(&desc, nullptr, staging.GetAddressOf()))) return false;
        context->OMSetRenderTargets(0, nullptr, nullptr);
        context->CopyResource(staging.Get(), output.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return false;
        // Compare the entire tiny fixture, including pixels that must remain uncovered.
        const auto* cpu = static_cast<const unsigned short*>(reference->Lock());
        const auto* base = static_cast<const unsigned short*>(VisibleSurface->Lock());
        bool matched = cpu && base;
        bool visible = false;
        for (int y = 0; matched && y < size.cy; ++y) {
            const auto* row = reinterpret_cast<const unsigned*>(static_cast<const char*>(mapped.pData) + y * mapped.RowPitch);
            for (int x = 0; x < size.cx; ++x) {
                const unsigned pixel = cpu[y * (reference->Stride() / 2) + x];
                const unsigned r = pixel >> 11, g = pixel >> 5 & 63, b = pixel & 31;
                const unsigned color = 0xff000000u | ((r * 8 + r / 4) << 16) | ((g * 4 + g / 16) << 8) | (b * 8 + b / 4);
                visible |= pixel != Background;
                if (row[x] != color || base[y * (VisibleSurface->Stride() / 2) + x] != Background) {
                    std::fprintf(stderr, "Cursor mismatch (%d,%d), CPU %08X GPU %08X\n", x, y, color, row[x]);
                    matched = false;
                    break;
                }
            }
        }
        if (cpu) reference->Unlock();
        if (base) VisibleSurface->Unlock();
        context->Unmap(staging.Get(), 0);
        return matched && visible == shown;
    }

    // A lesson uses a separate keyed layer, even in a dialog. The game
    // pointer must remain above both the callout and the outlined control.
    bool GuidePixels()
    {
        constexpr SIZE size{640,480};
        constexpr YR::Tutorial::Box screen{0,0,640,480};
        YR::Tutorial::Canvas canvas;
        if (!canvas.paint(screen,{470,138,96,38},
                {L"Tutorial   1 / 2",L"Repair",L"Select the wrench.",L"Next",L"Exit",L"More"},
                YR::Tutorial::Shape::Ellipse,true,0)) return false;
        std::vector<unsigned short> src(size.cx*size.cy,Background);
        const WindowPresentation::FrameView base{src.data(),size.cx,size.cy,size.cx*2u};
        if (FAILED(renderer.Upload(*device.Get(),*context.Get(),
                {src.data(),size.cx,size.cy,size.cx*2u}))) return false;
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width=size.cx;desc.Height=size.cy;
        desc.ArraySize=desc.MipLevels=desc.SampleDesc.Count=1;
        desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;
        desc.BindFlags=D3D11_BIND_RENDER_TARGET;
        ComPtr<ID3D11Texture2D> output,staging;
        ComPtr<ID3D11RenderTargetView> target;
        if (FAILED(device->CreateTexture2D(&desc,nullptr,output.GetAddressOf())) ||
            FAILED(device->CreateRenderTargetView(output.Get(),nullptr,target.GetAddressOf()))) return false;
        desc.BindFlags=0;desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        if (FAILED(device->CreateTexture2D(&desc,nullptr,staging.GetAddressOf()))) return false;
        CpuFrame cpu;
        unsigned char indices[]{1,1,0,1};
        unsigned short palette[256]{0,0xf800};
        for (int pass=0;pass<3;++pass) {
            if (pass==1 && !canvas.translate(screen,{489,175,96,38})) return false;
            const auto overlay=pass==2?BattleHudView{}:canvas.view(screen);
            const CursorView mouse{canvas.next.x+2,canvas.next.y+2,2,2,indices,palette};
            if (FAILED(cpu.Compose(base,size,{}, {},pass==0?FrameDamage::Full():FrameDamage{},true))) return false;
            cpu.Overlay_Guide(overlay);
            cpu.Overlay_Cursor(mouse);
            if (!renderer.Draw(*context.Get(),*target.Get(),size.cx,size.cy) ||
                (overlay.mask && FAILED(renderer.Draw_Battle_Hud(*device.Get(),*context.Get(),*target.Get(),
                    size.cx,size.cy,overlay))) ||
                cursor.Draw(*context.Get(),*target.Get(),size,size,mouse)!=S_OK) return false;
            context->OMSetRenderTargets(0,nullptr,nullptr);
            context->CopyResource(staging.Get(),output.Get());
            D3D11_MAPPED_SUBRESOURCE mapped{};
            if (FAILED(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped))) return false;
            bool match=true;
            const auto* expected=static_cast<const unsigned*>(cpu.View().pixels);
            for (int y=0;match && y<size.cy;++y) {
                auto* row=reinterpret_cast<const unsigned*>(static_cast<const char*>(mapped.pData)+mapped.RowPitch*y);
                for (int x=0;x<size.cx;++x) if (row[x]!=expected[y*size.cx+x]) {
                    std::fprintf(stderr,"Guide pass %d at (%d,%d): CPU %08x, GPU %08x\n",
                        pass,x,y,expected[y*size.cx+x],row[x]);
                    match=false;break;
                }
            }
            context->Unmap(staging.Get(),0);
            if (!match || expected[mouse.y*size.cx+mouse.x]!=0xffff0000u) return false;
        }
        return true;
    }

    bool Run()
    {
        if (!Replace(24, 18)) return false;
        // Hold the lock on a different thread across a timer paint and a
        // battle paint. Neither may sample pixels or leave the permit set.
        if (WaitForSingleObject(DAT_00B78168, 0) != WAIT_OBJECT_0) return false;
        bool refused = false;
        std::thread borrower([&] {
            FrameCost::Begin(1);
            bool touched = false;
            const auto consume = [&](const auto&) { touched = true; };
            const bool timer = Read_Window_Frame(consume);
            const bool immediate = FrameCost::metrics[FrameCost::BorrowTimeout] == 0;
            allowBattleBorrowRetry = true;
            const bool battle = Read_Window_Frame(consume);
            refused = !timer && !battle && immediate && !touched && !allowBattleBorrowRetry &&
                FrameCost::metrics[FrameCost::BorrowBusy] == 2 &&
                FrameCost::metrics[FrameCost::BorrowTimeout] == 1;
            FrameCost::Finish();
        });
        borrower.join();
        ReleaseMutex(DAT_00B78168);
        if (!refused) return false;
        const auto available=[] {
            bool got=false;
            std::thread poll([&] { got=bool(WindowPresentation::FrameMutex(DAT_00B78168)); });
            poll.join();
            return got;
        };
        if (BattleMouseHandoff::Offer(DAT_00B78168)) return false;
        for (bool paint : {false,true}) {
            {
                BattleMouseHandoff local(true);
                if (WaitForSingleObject(DAT_00B78168,0)!=WAIT_OBJECT_0 ||
                    !BattleMouseHandoff::Offer(DAT_00B78168) || available()) return false;
                if (paint) {
                    allowBattleBorrowRetry=true;
                    bool locked=false;
                    if (!Read_Window_Frame([&](const auto&) { locked=!available(); }) ||
                        !locked || !available()) return false;
                }
            }
            if (!available()) return false;
        }
        allowBattleBorrowRetry = true;
        if (!Read_Window_Frame([](const auto&) {}) || allowBattleBorrowRetry) return false;
        PaletteClass palette(RGBClass(0, 0, 0));
        palette[1] = RGBClass(220, 70, 30);
        palette[2] = RGBClass(20, 190, 110);
        palette[255] = RGBClass(100, 10, 250);
        ConvertClass drawer(palette, palette, *VisibleSurface, 1, false);
        MouseDrawer = &drawer;
        Frames frames;
        const auto* shape = reinterpret_cast<const ShapeSet*>(&frames.file);
        WWMouseClass mouse(static_cast<DSurface*>(VisibleSurface), MainWindow);
        Set_Mouse_Focus(true);
        mouse.Set_Cursor({3, 3}, shape, 0);
        mouse.Capture_Mouse();
        mouse.Update_Mouse_Position(12, 8, true);
        if (!Draw(mouse, false)) return false;
        mouse.Show_Mouse();
        if (!Draw(mouse, true)) return false;
        // Exercise the actual polling publication with the source lock
        // released, including a nonzero hotspot and SHP frame offset.
        CursorMotion latch;
        CursorFrame copy;
        if (!Read_Window_Frame([&](const auto&) {
            POINT origin{};
            const auto cursor = Get_Game_Cursor(&origin);
            if (cursor.indices && copy.Capture(cursor)) latch.Open(origin.x, origin.y);
        }) || !latch.Opened()) return false;
        std::thread poll([&] {
            mouse.Update_Mouse_Position(13, 9, false);
            mouse.Update_Mouse_Position(1, 0, false);
        });
        poll.join();
        auto moved = copy.View();
        if (!latch.Take(moved) || moved.x != copy.View().x - 11 || moved.y != copy.View().y - 8)
            return false;
        if (!Draw(mouse, true)) return false;
        if (!latch.Open(1, 0) || !CursorMotion::Publish(2, 3)) return false;
        mouse.Hide_Mouse();
        if (latch.Take(moved)) return false;
        mouse.Hide_Mouse();
        mouse.Show_Mouse();
        if (!Draw(mouse, false)) return false;
        mouse.Show_Mouse();
        mouse.Set_Cursor({2, 1}, shape, 1);
        mouse.Update_Mouse_Position(23, 17, false);
        if (!Draw(mouse, true)) return false;
        if (!latch.Open(23, 17) || !CursorMotion::Publish(6, 2)) return false;
        Set_Mouse_Focus(false);
        if (latch.Take(moved)) return false;
        if (!Draw(mouse, false)) return false;
        // The message-only test window cannot own the foreground. Simulate
        // losing activation as well as the interval before its message arrives.
        const auto saved = mouse.Get_Mouse_Point();
        mouse.Set_Mouse_Point(-71, -83);
        mouse.Process_Mouse();
        if (mouse.Get_Mouse_X() != -71 || mouse.Get_Mouse_Y() != -83) return false;
        Set_Mouse_Focus(true);
        mouse.Process_Mouse();
        if (mouse.Get_Mouse_X() != -71 || mouse.Get_Mouse_Y() != -83) return false;
        mouse.Set_Mouse_Point(saved.X, saved.Y);
        mouse.Update_Mouse_Position(7, 5, false);
        if (!Draw(mouse, true)) return false;
        auto* colors = static_cast<unsigned short*>(const_cast<void*>(drawer.Get_Translate_Table()));
        colors[1] = 0xffff;
        frames.nextPixels[0] = 1;
        if (!Draw(mouse, true)) return false;
        frames.second.Flags |= 2; // Encoded rows cannot be uploaded as raw indices.
        if (!Draw(mouse, false)) return false;
        frames.second.Flags = 1;

        if (!VisibleSurface->Lock()) return false;
        const bool replacedWhileLocked = Replace(14, 10);
        VisibleSurface->Unlock();
        if (replacedWhileLocked || !Replace(14, 10) || mouse.Surface != VisibleSurface || !Draw(mouse, true)) return false;
        // Enter and leave the pause dialog without any mouse motion. The
        // thread may have no active image when the EXE lacks cursor 104.
        // The synthetic HWND lives on this thread, not on the desktop.
        const HCURSOR previous = ::SetCursor(nullptr);
        const auto visibleNative=[] {
            // Balanced query on this hidden test thread. A valid bitmap alone
            // cannot make a negative Win32 display counter visible.
            ::ShowCursor(TRUE);
            return ::ShowCursor(FALSE)>=0;
        };
        for (int i=0; i<3; ++i) {
            if (i==1) mouse.Hide_Mouse();
            mouse.Release_Mouse();
            if (i==1) mouse.Show_Mouse();
            if (!::GetCursor() || !visibleNative() || !Draw(mouse, false)) {
                std::fprintf(stderr, "Missing native pointer on pause handoff %d\n",i);
                return false;
            }
            mouse.Capture_Mouse();
            if (visibleNative() || !Draw(mouse, true)) return false;
            ::SetCursor(nullptr);
        }
        ::SetCursor(previous);
        if (!Draw(mouse, true) || mouse.field_44 || mouse.field_58 || mouse.field_6C) return false;

        // Even if old CPU background buffers still exist, neither the playfield
        // nor the sidebar may stamp a second cursor or erase part of the frame.
        std::unique_ptr<DSurface> playfield(DSurface::Create_Memory_Surface(14, 10));
        std::unique_ptr<DSurface> sidebar(DSurface::Create_Memory_Surface(7, 10));
        if (!playfield || !sidebar || !mouse.Validate_Copy_Buffer()) return false;
        // Loading blits can request a cursor even when the DX11 overlay owns it.
        if (Needs_Cursor_Blit(nullptr, playfield.get()) || Needs_Cursor_Blit(&mouse, nullptr) ||
            Needs_Cursor_Blit(&mouse, playfield.get())) return false;
        const auto softwareBlit = [&] {
            auto* displayed = mouse.Surface;
            mouse.Surface = sidebar.get();
            const bool needed = Needs_Cursor_Blit(&mouse, playfield.get());
            const bool same = Needs_Cursor_Blit(&mouse, sidebar.get());
            mouse.Surface = displayed;
            return needed && !same;
        };
        if (!softwareBlit()) return false;
        mouse.Hide_Mouse();
        if (softwareBlit()) return false;
        mouse.Show_Mouse();
        mouse.Release_Mouse();
        if (softwareBlit()) return false;
        mouse.Capture_Mouse();
        if (!softwareBlit()) return false;
        Options.IsSidebarOnRight = true;
        TacticalRect = Rect(0, 0, 7, 10);
        mouse.Rect1 = mouse.Rect2 = mouse.Matching_Rect();
        mouse.Rect3 = mouse.Rect1 - Point2D(7, 0);
        if (!playfield->Fill(Background) || !sidebar->Fill(Background) ||
            !mouse.field_58->Fill(0) || !mouse.field_6C->Fill(0)) return false;
        mouse.Erase_Mouse(playfield.get());
        mouse.Erase_Mouse(sidebar.get(), true);
        if (playfield->Get_Pixel({7, 5}) != Background || sidebar->Get_Pixel({0, 5}) != Background) return false;
        mouse.Draw_Mouse(playfield.get());
        mouse.Draw_Mouse(sidebar.get(), true);
        if (playfield->Get_Pixel({7, 5}) != Background || sidebar->Get_Pixel({0, 5}) != Background) return false;
        mouse.Release_Mouse();
        MouseDrawer = nullptr;
        return true;
    }
};
} // namespace

int main(int argc, char** argv)
{
    if (argc != 2 || (std::strcmp(argv[1], "warp") && std::strcmp(argv[1], "hardware"))) return 2;
    const bool warp = !std::strcmp(argv[1], "warp");
    if (!SetEnvironmentVariableW(L"YR_X64_FRAME_COST", L"NUL")) return 1;
    Fixture test;
    if (FAILED(D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE,
            nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, test.device.GetAddressOf(), nullptr, test.context.GetAddressOf())))
        return warp ? 1 : 77;
    if (FAILED(test.renderer.Initialize(*test.device.Get())) || FAILED(test.cursor.Initialize(*test.device.Get()))) return 1;
    // No polling thread, foreground window, desktop movement or game resources.
    MainWindow = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 24, 18, HWND_MESSAGE, nullptr, nullptr, nullptr);
    DAT_00B78168 = CreateMutexW(nullptr, FALSE, nullptr);
    const bool ok = MainWindow && DAT_00B78168 && TestCursorOwnership() && test.Run() && test.GuidePixels();
    delete VisibleSurface;
    VisibleSurface = nullptr;
    if (DAT_00B78168) CloseHandle(DAT_00B78168);
    DAT_00B78168 = nullptr;
    if (MainWindow) DestroyWindow(MainWindow);
    MainWindow = nullptr;
    if (!ok) return 1;
    std::printf("PASS: CPU and %s agree across cursor handoffs, animation, clipping, focus, surface changes and tutorial movement/removal.\n", argv[1]);
    return 0;
}
