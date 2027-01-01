// SPDX-License-Identifier: GPL-3.0-or-later
#define INCLUDE_COM
#include "always.h"
#include "display/dx11_page_panels.h"
#include "display/dx11_frame_renderer.h"
#include "bitfont.h"
#include "ccfile.h"
#include "cd.h"
#include "draw.h"
#include "dsurface.h"
#include "ini.h"
#include "mixfile.h"
#include "ownrdraw.h"
#include "palette.h"
#include "pk.h"
#include "progress.h"
#include "scheme.h"
#include "ramfile.h"
#include "srfcache.h"
#include "game/gpu_page_art.h"
#include "rgb888_page_check.h"
#include "simd/planes.h"
#include "display/battle_presentation.h"
#include "game/loading_bar.h"
#include "game/sidebar_modules.h"
#include "game/brief_format.h"
#include "game/gpu_pause_art.h"
#include "game/performance_hud.h"
#include "game/vector_font.h"
#include "game/text_icon.h"

#include <cstdio>
#include <cstdlib>
#include <string>

extern const char Keys[];
void ODInitMasks();
void __fastcall ODFillRectTrans(Rect*, Surface*, unsigned short, int);
extern bool GameInFocus;
extern int DAT_00AC48C8;
int ODColorToHiColor(COLORREF);
namespace OwnerDraw {
extern int BevelLightColor, BevelShadowColor, PrimaryTextColor, DisabledTextColor, DisabledOverlayAlpha;
extern int ScrollButtonBevelAlpha, DefaultBorderColor;
int __fastcall PrintTextFixedLength(unsigned, BitFont*, const Rect&, const wchar_t*, int, int, int, Surface*, int);
void DrawBeveledBorder(Surface&, const Rect&, int, int);
int __fastcall DrawWideText(Surface*, const wchar_t*, LTRBStruct*, BitFont*, unsigned, int, int, int, int, int);
}

#include "game/menu_controls.h"

namespace {
using namespace YR::Display;
using Microsoft::WRL::ComPtr;

void Check(bool value, const char* stage)
{
    if (value) return;
    std::fprintf(stderr, "FAIL %s\n", stage);
    std::exit(1);
}

struct Colors : DSurface {
    static void Init()
    {
        RedRight = 11;
        RedLeft = 3;
        GreenRight = 5;
        GreenLeft = 2;
        BlueRight = 0;
        BlueLeft = 3;
        PrimaryColorMode = COLORMODE_565;
        ODInitMasks();
        OwnerDraw::Initialize();
    }
};

std::vector<unsigned char> Load(const char* name)
{
    CCFileClass file(name);
    Check(file.Is_Available() && file.Size() > 0, name);
    std::vector<unsigned char> bytes(file.Size());
    Check(file.Read(bytes.data(), int(bytes.size())) == int(bytes.size()), name);
    return bytes;
}

void Compare(ID3D11Device& device, ID3D11DeviceContext& gpu, Dx11Page& layer,
    const GamePage& page, Surface& reference)
{
    Check(layer.Render(device, gpu, page), "record");
    ComPtr<ID3D11Resource> resource;
    layer.View()->GetResource(resource.GetAddressOf());
    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth = page.size.cx * page.size.cy * 4;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Buffer> staging;
    Check(SUCCEEDED(device.CreateBuffer(&desc, nullptr, staging.GetAddressOf())), "staging buffer");
    gpu.CopyResource(staging.Get(), resource.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    Check(SUCCEEDED(gpu.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)), "test readback");
    const auto* result = static_cast<const unsigned*>(mapped.pData);
    const auto* expected = static_cast<const unsigned short*>(reference.Lock());
    Check(expected != nullptr, "reference lock");
    std::vector<unsigned short> replay(page.size.cx * page.size.cy);
    page.background.Replay(replay.data(), page.size.cx * 2, page.size.cx, page.size.cy);
    page.overlay.Replay(replay.data(), page.size.cx * 2, page.size.cx, page.size.cy);
    for (int y = 0; y < page.size.cy; ++y) {
        for (int x = 0; x < page.size.cx; ++x) {
            const auto p = y * page.size.cx + x;
            const auto color = expected[y * (reference.Stride() / 2) + x];
            if (result[p] != color || (!page.scroll && replay[p] != color)) {
                std::fprintf(stderr, "at %d,%d original=%04x gpu=%04x fallback=%04x\n",
                    x, y, color, result[p], replay[p]);
                std::exit(2);
            }
        }
    }
    reference.Unlock();
    gpu.Unmap(staging.Get(), 0);
}

template<class Draw>
void Compare_Panels(ID3D11Device& device, ID3D11DeviceContext& gpu, Surface& expected,
    const unsigned short* base, const RECT (&cover)[2], Draw draw)
{
    Dx11FrameRenderer frame;
    constexpr SIZE logical{800, 600}, client{1251, 793};
    Check(SUCCEEDED(frame.Initialize(device)) && SUCCEEDED(frame.Upload(device, gpu, {base, 800, 600, 1600})),
        "panel frame");
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = client.cx;
    desc.Height = client.cy;
    desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BindFlags = D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> target, staging;
    ComPtr<ID3D11RenderTargetView> view;
    Check(SUCCEEDED(device.CreateTexture2D(&desc, nullptr, target.GetAddressOf()))
        && SUCCEEDED(device.CreateRenderTargetView(target.Get(), nullptr, view.GetAddressOf())), "target");
    Check(frame.Draw(gpu, *view.Get(), client.cx, client.cy) && draw(client, logical), "panel owner");
    desc.BindFlags = 0;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    Check(SUCCEEDED(device.CreateTexture2D(&desc, nullptr, staging.GetAddressOf())), "panel staging");
    gpu.OMSetRenderTargets(0, nullptr, nullptr);
    gpu.CopyResource(staging.Get(), target.Get());
    D3D11_MAPPED_SUBRESOURCE out{};
    Check(SUCCEEDED(gpu.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &out)), "panel readback");
    const auto* src = static_cast<const unsigned short*>(expected.Lock());
    const auto vp = WindowPresentation::Fit_Viewport(client, logical);
    for (int y = 0; y < client.cy; ++y) {
        const auto* row = reinterpret_cast<const unsigned*>(static_cast<const unsigned char*>(out.pData) + out.RowPitch * y);
        for (int x = 0; x < client.cx; ++x) {
            auto p = WindowPresentation::Map_Viewport_Point(vp, logical, {x, y});
            unsigned c = !p.inside ? 0 : PtInRect(cover, p.logical) || PtInRect(cover + 1, p.logical)
                ? 0x3926 : src[p.logical.y * 800 + p.logical.x];
            unsigned r = c >> 11, g = (c >> 5) & 63, b = c & 31;
            unsigned rgba = 0xff000000 | ((b << 3 | b >> 2) << 16) | ((g << 2 | g >> 4) << 8) | (r << 3 | r >> 2);
            if (row[x] != rgba) {
                std::fprintf(stderr, "panel %d,%d GPU %08x expected %08x\n", x, y, row[x], rgba);
                std::exit(3);
            }
        }
    }
    expected.Unlock();
    gpu.Unmap(staging.Get(), 0);
}

void Check_Pause_Bands()
{
    PauseControls fields;
    Add_Pause_Control(fields, 1036, {125, 81, 511, 118});
    Add_Pause_Control(fields, IDC_MISSION_LOAD_LIST, {125, 135, 511, 431});
    const RECT clip{129, 79, 517, 405};
    IntersectRect(&fields, &fields, &clip);
    const auto bands = Pause_Bands(fields);
    Check(bands.upper.left == clip.left && bands.upper.top == clip.top && bands.upper.bottom == 126
        && bands.lower.top == 127 && bands.lower.right == clip.right && bands.lower.bottom == clip.bottom,
        "load mask clipping and one uncovered row");
    fields = {};
    Add_Pause_Control(fields, IDC_MSGBOX_TEXT, {225, 193, 554, 353});
    Add_Pause_Control(fields, IDCANCEL, {484, 357, 606, 382});
    const auto merged = Pause_Bands(fields);
    Check(IsRectEmpty(&merged.lower) && EqualRect(&merged.upper, &fields), "overlapping prompt and buttons");
    fields = {};
    Add_Pause_Control(fields, 1036, {125, 125, 511, 180});
    Add_Pause_Control(fields, IDC_MISSION_DELETE_LIST, {125, 81, 511, 104});
    const auto reordered = Pause_Bands(fields);
    Check(IsRectEmpty(&reordered.lower), "reordered custom delete controls");
}

void Pause_Field_Cache(ID3D11Device& device, ID3D11DeviceContext& gpu, Dx11PausePanels& pause,
    HWND owner, const PauseRegion& region, ConvertClass& drawer, SHPStruct* bg)
{
    const HWND list = reinterpret_cast<HWND>(151), edit = reinterpret_cast<HWND>(152);
    auto bind = [&](HWND item, PanelSlot slot, RECT field) {
        auto* panel = pause.Begin_Field(owner, item, slot, Pause_Field_Frame(field), field);
        Check(panel && pause.Commit(device, gpu), "bind field cache");
    };
    bind(list, PanelSlot::PauseListFrame, {126, 135, 510, 362});
    bind(edit, PanelSlot::PauseEditFrame, {126, 395, 513, 432});
    PauseFields fields{pause.Field_Bounds(PanelSlot::PauseListFrame), pause.Field_Bounds(PanelSlot::PauseEditFrame)};
    DSurface patch(800, 600, true), reference(800, 600, true);
    patch.Fill(0);
    reference.Fill(0);
    Pause_Patch(reference, drawer, bg, {}, {}, region.controls);
    Pause_Control_Patches(patch, drawer, bg, region.controls, fields);
    auto* pixels = static_cast<unsigned short*>(patch.Lock());
    const auto* expected = static_cast<const unsigned short*>(reference.Lock());
    const auto pitch = patch.Stride();
    unsigned omitted = 0;
    // Test only. Compare every pixel of the two control bands before and
    // after fallback, including the caption, padded edges and uncovered gap.
    for (int y = region.controls.top; y < region.controls.bottom; ++y) {
        for (int x = region.controls.left; x < region.controls.right; ++x) {
            const bool skip = PtInRect(&fields.list, {x, y}) || PtInRect(&fields.edit, {x, y});
            const auto i = y * pitch / 2 + x;
            Check(pixels[i] == (skip ? 0 : expected[i]), "only published fields omitted");
            if (skip && expected[i]) ++omitted;
        }
    }
    Check(omitted > 0 && pause.Remove(list) && pause.Remove(edit), "no child surface needed");
    Check(!pause.Recover_Field(pixels, pitch, {200, 100}, fields.list) && !IsRectEmpty(&fields.list)
        && pause.Recover_Field(pixels, pitch, {800, 600}, fields.list)
        && !pause.Recover_Field(pixels, pitch, {800, 600}, fields.list)
        && pause.Recover_Field(pixels, pitch, {800, 600}, fields.edit)
        && IsRectEmpty(&fields.edit) && !std::memcmp(pixels, expected, pitch * 600),
        "rebuild original pixels exactly once, without the mask, selection or shade");
    reference.Unlock();
    patch.Unlock();
    std::printf("PASS lazy parent backing, %u nonblack pixels omitted, failed recovery, retry and child removal\n", omitted);
}

void Pause_Save_List(ID3D11Device& device, ID3D11DeviceContext& gpu, Dx11PausePanels& pause,
    HWND owner, Surface& cache, Surface& original, const PauseRegion& region, ConvertClass& drawer, SHPStruct* bg)
{
    Check(Pause_List_ID(IDD_MISSION_LOAD) == IDC_MISSION_LOAD_LIST
        && Pause_List_ID(IDD_MISSION_SAVE) == IDC_MISSION_SAVE_LIST
        && Pause_List_ID(IDD_MISSION_DELETE) == IDC_MISSION_DELETE_LIST
        && !Pause_List_ID(IDD_OPT_CTRL_SP), "three pause lists only");
    const HWND window = reinterpret_cast<HWND>(136);
    const RECT field{126, 135, 510, 362}, none[2]{};
    RECT outer = Pause_Field_Frame(field);
    const RECT scrollbar{509, 133, 517, 364};
    Check(!Clip_Pause_List(outer, {509, 194, 517, 364}) && Clip_Pause_List(outer, scrollbar)
        && outer.right == scrollbar.left, "crop only a matching list scrollbar");
    auto* frame = pause.Begin_Field(owner, window, PanelSlot::PauseListFrame, outer, field);
    const unsigned light = OwnerDraw::BevelLightColor, shadow = OwnerDraw::BevelShadowColor;
    const unsigned middle = (light & shadow) + (((light ^ shadow) & 0xfefefe) >> 1);
    Check(frame && frame->storage.size() * 4 == 384 * 227 + 512, "list index patch once");
    Record_Pause_Frame(*frame, field, 123, ODColorToHiColor(light), ODColorToHiColor(shadow), ODColorToHiColor(middle));
    Check(pause.Commit(device, gpu), "save list frame");
    DSurface cpu(800, 600, true), backing(800, 600, true), expected(800, 600, true);
    cpu.Blit_From(cache);
    cpu.Fill_Rect(Pause_Rect(outer), 0x5a18);
    cpu.Fill_Rect(Pause_Rect(scrollbar), 0x3452);
    backing.Blit_From(original);
    auto content = Pause_Rect(field);
    backing.Fill_Rect(content, 0);
    Pause_Patch(backing, drawer, bg, {}, {}, field);
    ODFillRectTrans(&content, &backing, 0, 123);
    OwnerDraw::DrawBeveledBorder(backing, content, 2, -1);
    auto& font = *BitFont::Instance;
    const int h = font.field_1C + 2;
    const bool oldFocus = GameInFocus;
    GameInFocus = true;
    const wchar_t* name = L"Mission 03 - a long description that will be truncated with an ellipsis";
    const int top = 1553;
    const auto vp = WindowPresentation::Fit_Viewport({1251, 793}, {800, 600});
    const POINT client{vp.left + (vp.right - vp.left) * 250 / 800,
        vp.top + (vp.bottom - vp.top) * (field.top + 2 * h + h / 2) / 600};
    const auto hit = WindowPresentation::Map_Viewport_Point(vp, {800, 600}, client);
    const int choice = top + (hit.logical.y - (field.top - 1)) / h;
    Check(hit.inside && choice == top + 2, "non-integral click inside third list item");
    auto draw = [&](int first, int count, int selected, bool enabled) {
        const unsigned color = enabled ? 0xffe1c7 : 0x776655;
        expected.Blit_From(backing);
        const int rows = (std::min)(count - first, content.Height / h);
        // Independent reference follows ListBoxHandler's original fitting rule.
        for (int i = 0; i < rows; ++i) {
            const int row = first + i, y = content.Y + i * h;
            if (row == selected) expected.Fill_Rect({content.X, y, content.Width, h}, 0x7125);
            auto cell = [&](int x, int width, const wchar_t* source) {
                wchar_t text[515];
                wcscpy(text, source);
                int length = int(wcslen(text));
                const int limit = (std::min)(width, content.Width - x);
                while (length && font.String_Pixel_Width(text, 0) > limit) wcscpy(text + --length, L"...");
                OwnerDraw::PrintTextFixedLength(color, &font, {content.X + x, y, width, h}, text,
                    int(wcslen(text)), 0, 0, &expected, 0);
            };
            cell(2, 249, row % 2 ? name : L"New save");
            cell(255, 56, L"12/12/26");
            cell(315, content.Width, L"22:35:52");
        }
        expected.Fill_Rect(Pause_Rect(scrollbar), 0x3452);
        auto* list = pause.Begin_Control(owner, window, PanelSlot::PauseRows, outer);
        int reads = 0;
        Check(list && PauseRows::Record(*list, cpu, font, field, h, first, count, 0x7125,
            [&](int index, PauseCell (&cells)[3], bool& picked) {
                Check(index == first + reads++, "direct visible row lookup");
                picked = index == selected;
                cells[0] = {index % 2 ? name : L"New save", color};
                cells[1] = {L"12/12/26", color};
                cells[2] = {L"22:35:52", color};
                return true;
            }) && reads == rows && pause.Commit(device, gpu), "visible list rows only");
        Compare_Panels(device, gpu, expected, static_cast<const unsigned short*>(cpu.Lock()), none,
            [&](SIZE clientSize, SIZE logical) { return pause.Draw(gpu, owner, clientSize, logical, none) != 0; });
        cpu.Unlock();
    };
    draw(top, 60000, top, true);
    draw(top, 60000, choice, true);
    pause.Release_Device();
    Check(pause.Recreate(device, gpu), "rebuild list with selected row");
    const RECT popup{200, 147, 604, 423}, cover[2]{popup, {}};
    const auto r = Pause_Rect(popup);
    DSurface local(r.Width, r.Height, true), composed(800, 600, true);
    local.Blit_From(local.Get_Rect(), cpu, r, false, true);
    Pause_Modal_Base(local, drawer, bg, region, popup);
    pause.Replay_Controls(local.Lock(), local.Stride(), popup);
    local.Unlock();
    composed.Blit_From(cpu);
    composed.Blit_From(r, local, local.Get_Rect(), false, true);
    Compare_Panels(device, gpu, expected, static_cast<const unsigned short*>(composed.Lock()), none,
        [&](SIZE clientSize, SIZE logical) { return pause.Draw(gpu, owner, clientSize, logical, cover) != 0; });
    composed.Unlock();
    draw(top + 1, 60000, choice, false);
    draw(0, 1, -1, true);
    draw(0, 0, -1, true);
    GameInFocus = oldFocus;
    Check(pause.Remove(window) && !pause.Remove(window) && pause.Owner() == owner, "clear list and frame");
    std::printf("PASS save/load/delete rows, scaled hit, selection, clipping, popup, disabled, empty, %d of 60000 rows read\n",
        content.Height / h);
}

void Pause_Edit(ID3D11Device& device, ID3D11DeviceContext& gpu, Dx11PausePanels& pause, HWND owner,
    Surface& cache, Surface& original, const PauseRegion& region, ConvertClass& drawer, SHPStruct* bg)
{
    const auto edit = reinterpret_cast<HWND>(135);
    const RECT field{126, 395, 513, 432}, outer = Pause_Field_Frame(field), none[2]{};
    const auto content = Pause_Rect(field);
    const auto light = unsigned(OwnerDraw::BevelLightColor), shadow = unsigned(OwnerDraw::BevelShadowColor);
    const auto middle = (light & shadow) + (((light ^ shadow) & 0xfefefe) >> 1);
    auto* frame = pause.Begin_Field(owner, edit, PanelSlot::PauseEditFrame, outer, field);
    Check(frame && frame->storage.size() * 4 < 15000, "only the edit index patch and palette");
    Record_Pause_Frame(*frame, field, 159, ODColorToHiColor(light), ODColorToHiColor(shadow), ODColorToHiColor(middle));
    Check(pause.Commit(device, gpu) && pause.Field_Ready(owner, edit, PanelSlot::PauseEditFrame, outer)
        && !pause.Field_Ready(owner, edit, PanelSlot::PauseEditFrame, field), "description frame and position");
    DSurface backing(800, 600, true), expected(800, 600, true), cpu(800, 600, true);
    backing.Blit_From(original);
    backing.Fill_Rect(content, 0);
    Pause_Patch(backing, drawer, bg, {}, {}, field);
    cpu.Blit_From(cache);
    cpu.Fill_Rect(Pause_Rect(outer), 0x821a);
    Rect shade = content;
    ODFillRectTrans(&shade, &backing, 0, 159);
    OwnerDraw::DrawBeveledBorder(backing, content, 2, -1);
    const bool focused = GameInFocus;
    GameInFocus = true;
    int scroll = 0;
    MenuPaint paint;
    auto input = [&](wchar_t* text, int caret, bool focus, bool blink, MenuComposition ime) {
        expected.Blit_From(backing);
        auto draw = [&](Surface& target, int& start) {
            Rect rect(content.X + 2, content.Y, content.Width - 2, content.Height);
            DAT_00AC48C8 = blink;
            Draw_Menu_Edit_Run(&target, &rect, text, caret, BitFont::Instance, OwnerDraw::PrimaryTextColor,
                &start, focus, 0, 0, 0, ime);
        };
        int reference = scroll;
        draw(expected, reference);
        paint.Reset();
        {
            MenuCapture capture(paint, &cpu);
            draw(cpu, scroll);
        }
        auto* output = pause.Begin_Control(owner, edit, PanelSlot::PauseEdit, outer);
        Check(scroll == reference && output && Record_Pause_Input(*output, paint, outer)
            && pause.Commit(device, gpu), "edit text, scroll and caret");
        if (blink) {
            pause.Release_Device();
            Check(pause.Recreate(device, gpu), "rebuild edit frame and input");
        }
        Compare_Panels(device, gpu, expected, static_cast<const unsigned short*>(cpu.Lock()), none,
            [&](SIZE client, SIZE logical) { return pause.Draw(gpu, owner, client, logical, none) != 0; });
        cpu.Unlock();
    };
    wchar_t longName[] = L"Save mission 03 - a long description that needs to scroll past the visible input field";
    wchar_t shortName[] = L"Mission 04";
    wchar_t empty[] = L"";
    input(longName, int(wcslen(longName)), true, false, {});
    Check(scroll > 0, "horizontal edit scroll");
    input(shortName, 3, true, true, {L"\u4e2d\u6587", 2, 1, 1});
    input(shortName, 3, true, false, {L"\u4e2d\u6587", 2, 1, 1});
    Check(scroll == 0, "selection replaces scrolled edit");
    const RECT popup{153, 380, 565, 429}, cover[2]{popup, {}};
    const auto r = Pause_Rect(popup);
    DSurface local(r.Width, r.Height, true), composed(800, 600, true);
    local.Blit_From(local.Get_Rect(), cpu, r, false, true);
    Pause_Modal_Base(local, drawer, bg, region, popup);
    pause.Replay_Controls(local.Lock(), local.Stride(), popup);
    local.Unlock();
    composed.Blit_From(cpu);
    composed.Blit_From(r, local, local.Get_Rect(), false, true);
    Compare_Panels(device, gpu, expected, static_cast<const unsigned short*>(composed.Lock()), none,
        [&](SIZE client, SIZE logical) { return pause.Draw(gpu, owner, client, logical, cover) != 0; });
    composed.Unlock();
    input(shortName, 3, false, false, {});
    input(empty, 0, true, false, {});
    input(empty, 0, false, false, {});
    GameInFocus = focused;
    Check(pause.Remove(edit) && !pause.Remove(edit) && !pause.Field_Ready(owner, edit, PanelSlot::PauseEditFrame, outer)
        && pause.Owner() == owner, "remove both edit layers without losing the dialog");
    std::puts("PASS save description indexed frame, bevel, focus, selection replacement, IME, blink, partial popup and clear");
}

void Pause_Panels(ID3D11Device& device, ID3D11DeviceContext& gpu, SHPStruct* bg, SHPStruct* msg)
{
    Check(Pause_Dialog(IDD_OPT_CTRL_SP) && Pause_Dialog(IDD_OPT_CTRL_MP) && Pause_Dialog(IDD_MISSION_ABORT)
        && Pause_Dialog(IDD_MISSION_LOAD) && Pause_Dialog(IDD_MISSION_DELETE) && Pause_Dialog(IDD_MISSION_SAVE)
        && !Pause_Dialog(IDD_MAIN_MENU) && Confirmation_Dialog(288) && Confirmation_Dialog(289)
        && Confirmation_Dialog(IDD_MSGBOX_1) && Confirmation_Dialog(252) && Confirmation_Dialog(269)
        && Confirmation_Dialog(294) && !Confirmation_Dialog(IDD_OPT_CTRL_SP), "pause dialog selection");
    Check(Pause_Label_Slot(IDD_OPT_CTRL_SP, 1684) == PanelSlot::PauseTitle
        && Pause_Label_Slot(IDD_OPT_CTRL_MP, 1685) == PanelSlot::PauseHelp
        && Pause_Label_Slot(IDD_MISSION_ABORT, -1) == PanelSlot::PauseCaption
        && Pause_Label_Slot(IDD_MISSION_LOAD, 1036) == PanelSlot::PauseCaption
        && Pause_Label_Slot(IDD_MISSION_DELETE, 1036) == PanelSlot::PauseCaption
        && Pause_Label_Slot(289, IDC_MSGBOX_TEXT) == PanelSlot::PauseCaption
        && Pause_Label_Slot(IDD_MAIN_MENU, 1684) == PanelSlot::Count
        && Pause_Label_Slot(IDD_MISSION_SAVE, IDC_MISSION_SAVE_LIST) == PanelSlot::Count, "pause label routing");
    Dx11PausePanels pause, modal;
    const HWND parent = reinterpret_cast<HWND>(11), popup = reinterpret_cast<HWND>(12);
    Check_Pause_Bands();
    PauseRegion region{{0, 0, 632, 568}};
    Add_Pause_Control(region.controls, 1036, {125, 81, 511, 118});
    Add_Pause_Control(region.controls, IDC_MISSION_SAVE_LIST, {125, 134, 511, 363});
    Add_Pause_Control(region.controls, IDC_MISSION_SAVE_DESC, {126, 395, 512, 431});
    PauseRegion confirmation{{174, 137, 625, 463}};
    Add_Pause_Control(confirmation.controls, IDC_MSGBOX_TEXT, {233, 201, 558, 286});
    Add_Pause_Control(confirmation.controls, IDC_MSGBOX_OK, {484, 357, 606, 382});
    Add_Pause_Control(confirmation.controls, IDCANCEL, {484, 422, 606, 447});
    Add_Pause_Control(confirmation.controls, 1455, {474, 390, 606, 415});
    const RECT none[2]{}, cover[2]{confirmation.bounds, {}};
    DSurface cache(800, 600, true), expected(800, 600, true);
    auto palette = [](const char* name) {
        auto bytes = Load(name);
        Check(bytes.size() == PaletteClass::COLOR_COUNT * 3, name);
        // Expand all 256 MIX colors once per fixture palette, as in FUN_0072ADE0.
        for (auto& c : bytes) c <<= 2;
        return PaletteClass(bytes.data());
    };
    auto bgPal = palette("UIBKGD.PAL"), msgPal = palette("DIALOG.PAL");
    ConvertClass drawer(bgPal, bgPal, cache), dialog(msgPal, msgPal, cache);
    cache.Fill(0);
    expected.Fill(0);
    auto record = [&](Dx11PausePanels& panel, HWND owner, const PauseRegion& mask, SHPStruct* image) {
        auto* list = panel.Begin(owner, owner, PanelSlot::Preview, mask.bounds, nullptr);
        Check(list && Record_Pause_Art(*list, mask, owner == parent ? drawer : dialog, image, owner != parent)
            && panel.Commit(device, gpu), "pause panel");
    };
    const auto caption = reinterpret_cast<HWND>(101), help = reinterpret_cast<HWND>(102);
    auto label = [&](Dx11PausePanels& layer, HWND dlg, HWND item, PanelSlot slot, RECT rect, auto draw) {
        ++rect.right;
        ++rect.bottom;
        auto* output = layer.Begin_Control(dlg, item, slot, rect);
        Check(output != nullptr, "begin pause glyphs");
        {
            PageCapture capture(&cache, output);
            draw(cache);
        }
        Check(!output->ops.empty() && output->ops.front().kind == PageCommands::Glyph
            && layer.Commit(device, gpu), "independent FNT control");
    };
    Check(!pause.Begin_Control(parent, help, PanelSlot::PauseHelp, {2, 576, 480, 598}), "no orphan control");
    record(pause, parent, region, bg);
    Pause_Field_Cache(device, gpu, pause, parent, region, drawer, bg);
    Check(!pause.Begin_Control(popup, help, PanelSlot::PauseHelp, {2, 576, 480, 598})
        && !pause.Begin_Control(parent, help, PanelSlot::PauseArt, region.bounds), "protect pause art and owner");
    Draw_Shape(expected, drawer, reinterpret_cast<ShapeSet*>(bg), 0, {0, 0}, expected.Get_Rect(), SHAPE_WIN_REL);
    const Point2D gap(347, 380);
    const int sentinel = expected.Get_Pixel(gap) ^ 0xffff;
    cache.Put_Pixel(gap, sentinel);
    Pause_Patch(cache, drawer, bg, {}, {}, region.controls);
    Check(cache.Get_Pixel(gap) == sentinel, "save edit gap omitted from software");
    // This selection must survive opening, covering and closing the confirmation.
    const Rect selection(169, 167, 196, 12);
    cache.Fill_Rect(selection, 0x7125);
    expected.Fill_Rect(selection, 0x7125);
    const Rect caret(318, 405, 2, 17);
    cache.Fill_Rect(caret, 0);
    expected.Fill_Rect(caret, 0);
    auto compare = [&](Surface& reference, Surface& base, bool open) {
        Compare_Panels(device, gpu, reference, static_cast<const unsigned short*>(base.Lock()), none,
            [&](SIZE client, SIZE logical) {
                return pause.Draw(gpu, parent, client, logical, open ? cover : none)
                    && (!open || modal.Draw(gpu, popup, client, logical, none));
            });
        base.Unlock();
    };
    compare(expected, cache, false);
    Pause_Save_List(device, gpu, pause, parent, cache, expected, region, drawer, bg);
    Pause_Edit(device, gpu, pause, parent, cache, expected, region, drawer, bg);
    compare(expected, cache, false);
    const Rect bounds = Pause_Rect(confirmation.bounds);
    DSurface under(451, 326, true), composed(800, 600, true), reference(800, 600, true);
    under.Blit_From(under.Get_Rect(), cache, bounds, false, true);
    Pause_Modal_Base(under, drawer, bg, region, confirmation.bounds);
    const POINT origin{bounds.X, bounds.Y};
    const Point2D localGap(gap.X - origin.x, gap.Y - origin.y);
    Check(under.Get_Pixel(localGap) == expected.Get_Pixel(gap)
        && under.Get_Pixel({caret.X - origin.x, caret.Y - origin.y}) == 0, "modal backing and black caret");
    under.Put_Pixel(localGap, sentinel);
    Pause_Patch(under, dialog, msg, origin, origin, confirmation.controls);
    Check(under.Get_Pixel(localGap) == sentinel, "uncovered prompt background omitted from software");
    composed.Blit_From(composed.Get_Rect(), cache, cache.Get_Rect(), false, true);
    composed.Blit_From(bounds, under, under.Get_Rect(), false, true);
    reference.Blit_From(reference.Get_Rect(), expected, expected.Get_Rect(), false, true);
    Draw_Shape(reference, dialog, reinterpret_cast<ShapeSet*>(msg), 0, {0, 0}, bounds, SHAPE_WIN_REL);
    const Rect button(516, 426, 75, 16);
    composed.Fill_Rect(button, 0x8b75);
    reference.Fill_Rect(button, 0x8b75);
    auto printPrompt = [](Surface& dest) {
        LTRBStruct caption{233, 201, 558, 286};
        OwnerDraw::DrawWideText(&dest, L"Overwrite this save?", &caption, BitFont::Instance, 0xe6c558, 17, 12, 0, 9, 1);
    };
    printPrompt(reference);
    auto showPrompt = [&] {
        record(modal, popup, confirmation, msg);
        label(modal, popup, caption, PanelSlot::PauseCaption, {233, 201, 558, 286}, printPrompt);
    };
    showPrompt();
    compare(reference, composed, true);
    pause.Release_Device();
    modal.Release_Device();
    pause.Release_Device();
    Check(pause.Owner() == parent && modal.Owner() == popup, "pause retry retains commands");
    Check(pause.Recreate(device, gpu) && modal.Recreate(device, gpu), "rebuild pause layers");
    compare(reference, composed, true);
    // The generic confirmation uses a replaced shell outside its window,
    // while the transparent pixels inside still expose the selected list.
    DSurface shell(800, 600, true), shellFrame(800, 600, true);
    shell.Fill(0x452a);
    shellFrame.Fill(0x452a);
    shell.Blit_From(bounds, reference, bounds, false, true);
    shellFrame.Blit_From(bounds, composed, bounds, false, true);
    Compare_Panels(device, gpu, shell, static_cast<const unsigned short*>(shellFrame.Lock()), none,
        [&](SIZE client, SIZE logical) { return modal.Draw(gpu, popup, client, logical, none) != 0; });
    shellFrame.Unlock();
    // A wait dialog replaces the confirmation in the single modal slot.
    // Repaint the underlying prompt on return, then cancel and reopen it.
    const HWND wait = reinterpret_cast<HWND>(13);
    PauseRegion waiting{confirmation.bounds};
    Add_Pause_Control(waiting.controls, IDC_MSGBOX_TEXT, {245, 282, 549, 330});
    record(modal, wait, waiting, msg);
    Check(!modal.Remove(popup) && modal.Owner() == wait, "late close of previous modal");
    under.Blit_From(under.Get_Rect(), cache, bounds, false, true);
    Pause_Modal_Base(under, drawer, bg, region, waiting.bounds);
    Pause_Patch(under, dialog, msg, origin, origin, waiting.controls);
    shellFrame.Blit_From(cache);
    shellFrame.Blit_From(bounds, under, under.Get_Rect(), false, true);
    shell.Blit_From(expected);
    Draw_Shape(shell, dialog, reinterpret_cast<ShapeSet*>(msg), 0, {0, 0}, bounds, SHAPE_WIN_REL);
    const Rect status(253, 299, 173, 13);
    shellFrame.Fill_Rect(status, 0x1384);
    shell.Fill_Rect(status, 0x1384);
    Compare_Panels(device, gpu, shell, static_cast<const unsigned short*>(shellFrame.Lock()), none,
        [&](SIZE client, SIZE logical) {
            return pause.Draw(gpu, parent, client, logical, cover) && modal.Draw(gpu, wait, client, logical, none);
        });
    shellFrame.Unlock();
    Check(modal.Remove(wait) && !modal.Owner(), "close wait");
    showPrompt();
    compare(reference, composed, true);
    Check(modal.Remove(popup) && modal.Recreate(device, gpu) && !modal.Owner()
        && !pause.Remove(popup) && pause.Owner() == parent, "close confirmation");
    compare(expected, cache, false);
    showPrompt();
    compare(reference, composed, true);
    Check(modal.Remove(popup) && pause.Remove(parent) && !pause.Owner(), "close reopened prompt and pause");
    std::puts("PASS save, selection, caret, split prompt and button masks, wait, cancel, reopen and close");

    auto radarArt = Load("RADAR.SHP");
    auto* radar = reinterpret_cast<SHPStruct*>(radarArt.data());
    auto pal = palette("SIDEBAR.PAL");
    ConvertClass side(pal, pal, cache);
    const Rect at(632, 48, 168, 110);
    constexpr RECT title{637, 2, 799, 23}, firstButton{653, 198, 800, 242};
    auto expanded = region;
    Check(!Reserve_Pause_Radar(expanded, at, *radar, 800, {637, 10, 799, 46}, firstButton)
        && !Reserve_Pause_Radar(expanded, at, *radar, 800, title, {653, 150, 800, 194})
        && !Reserve_Pause_Radar(expanded, at, *radar, 801, title, firstButton)
        && IsRectEmpty(&expanded.radar) && EqualRect(&expanded.bounds, &region.bounds), "custom side layout fallback");
    Check(Reserve_Pause_Radar(expanded, at, *radar, 800, title, firstButton), "pause radar layout");
    auto topArt = Load("TOP.SHP");
    auto* top = reinterpret_cast<SHPStruct*>(topArt.data());
    auto creditsArt = Load("CREDITS.SHP"), bottomArt = Load("SIDE1.SHP");
    auto* credits = reinterpret_cast<SHPStruct*>(creditsArt.data());
    auto* bottom = reinterpret_cast<SHPStruct*>(bottomArt.data());
    auto tileArt = Load("SIDE2B.SHP"), spacingArt = Load("SIDE2.SHP");
    auto* tile = reinterpret_cast<SHPStruct*>(tileArt.data());
    auto* spacing = reinterpret_cast<SHPStruct*>(spacingArt.data());
    const PauseRadarArt art{&side, credits, top, &side, radar, bottom, tile};
    const Rect heading(632, 0, 168, 16), border(632, 16, 168, 32), below(632, 158, 168, 69);
    art.Trim(expanded, title, firstButton, false, heading, border, below);
    Check(!expanded.credits && expanded.radarTopRows == 17
        && Pause_Top_Rows(expanded.radar, {637, 1, 799, 8}, border, *top) == 32
        && !Pause_Top_Rows(expanded.radar, {637, 2, 799, 40}, border, *top)
        && !Pause_Top_Rows(expanded.radar, title, {632, 17, 168, 32}, *top), "pause title protection");
    Check(expanded.radarBottomRows == 32
        && !Pause_Bottom_Rows(expanded, {653, 166, 800, 191}, below, *bottom)
        && !Pause_Bottom_Rows(expanded, firstButton, {632, 157, 168, 69}, *bottom)
        && !Pause_Bottom_Rows(expanded, firstButton, below, *top)
        && Pause_Bottom_Rows(expanded, {653, 260, 800, 285}, below, *bottom) == 69,
        "bottom bounds, button shadow and mismatched art");
    const Rect pitch(632, 227, 168, spacing->Get_Height());
    constexpr RECT back{653, 502, 778, 527}, screen{0, 0, 800, 600};
    art.Tiles(expanded, firstButton, back, pitch, 6);
    Check(expanded.tileTop == 277 && expanded.tileCount == 4, "save sidebar button gaps");
    PageCommands copies;
    Check(Record_Pause_Tiles(copies, expanded, side, *tile)
        && copies.storage.size() * 4 == 168 * 50 + 512 && copies.runs.size() == 1 && copies.runs[0].count == 4
        && copies.ops.size() == 4 && copies.ops.back().offset == copies.ops.front().offset
        && copies.ops.back().palette == copies.ops.front().palette, "one SIDE2B source and dispatch");
    auto other = expanded;
    art.Tiles(other, {653, 227, 778, 352}, back, pitch, 6);
    Check(other.tileTop == 377 && other.tileCount == 2, "five Esc buttons protected");
    art.Tiles(other, firstButton, {653, 334, 778, 359}, pitch, 6);
    Check(!other.tileCount, "partial gap not retained");
    art.Tiles(other, firstButton, {653, 335, 778, 360}, pitch, 6);
    Check(other.tileCount == 1 && other.tileTop == 277, "one complete tile up to shadow");
    art.Tiles(other, firstButton, back, {632, 227, 168, 49}, 6);
    Check(!other.tileCount, "custom tile spacing fallback");
    art.Tiles(other, firstButton, back, pitch, MaxPauseTiles + 1);
    Check(!other.tileCount, "oversized custom strip");
    auto compressedTile = tileArt;
    auto different = art;
    different.tile = reinterpret_cast<SHPStruct*>(compressedTile.data());
    static_cast<SHPFile*>(different.tile)->Frames[0].Flags |= 2;
    different.Tiles(other, firstButton, back, pitch, 6);
    Check(!other.tileCount, "compressed tile fallback");
    other = expanded;
    other.tileCount = MaxPauseTiles + 1;
    Check(!Record_Pause_Tiles(copies, other, side, *tile) && copies.ops.size() == 4,
        "invalid tile run rejected before recording");
    constexpr unsigned short untouched = 0x4163;
    cache.Fill_Rect(border, untouched);
    expected.Fill_Rect(border, untouched);
    cache.Fill_Rect(below, untouched);
    expected.Fill_Rect(below, untouched);
    Draw_Shape(expected, side, reinterpret_cast<ShapeSet*>(bottom), 0, below.Top_Left(), expected.Get_Rect(), SHAPE_WIN_REL);
    Pause_Button_Base(cache, side, bottom, below, expanded.radarBottomRows);
    Draw_Shape(expected, side, reinterpret_cast<ShapeSet*>(top), 0, border.Top_Left(), expected.Get_Rect(), SHAPE_WIN_REL);
    Pause_Title_Base(cache, side, top, border, expanded.radarTopRows);
    const Rect tiles(632, 227, 168, 300);
    expected.Fill_Rect(tiles, untouched);
    cache.Fill_Rect(tiles, untouched);
    // Draw all six source tiles for the original reference once per device.
    for (int y = tiles.Y; y < tiles.Y + tiles.Height; y += pitch.Height)
        Draw_Shape(expected, side, reinterpret_cast<ShapeSet*>(tile), 0, {tiles.X, y}, expected.Get_Rect(), SHAPE_WIN_REL);
    const int tileEnd = expanded.tileTop + expanded.tileCount * pitch.Height;
    Pause_Tile_Patch(cache, side, tile, expanded.radar, tiles.Y, expanded.tileTop, screen);
    Pause_Tile_Patch(cache, side, tile, expanded.radar, tileEnd, tiles.Y + tiles.Height, screen);
    const auto* cpu = static_cast<const unsigned short*>(cache.Lock());
    const auto* original = static_cast<const unsigned short*>(expected.Lock());
    // Inspect the trim and button strips once per device. Final screen equality alone
    // cannot detect a redundant CPU pass underneath the GPU overlay.
    const int oldStride = expected.Stride() / 2, cpuStride = cache.Stride() / 2;
    auto checkStrip = [&](const Rect& strip, int first, int end) {
        unsigned omitted = 0;
        for (int y = strip.Y; y < strip.Y + strip.Height; ++y) {
            for (int x = strip.X; x < strip.X + strip.Width; ++x) {
                const bool kept = y < first || y >= end;
                const auto old = original[y * oldStride + x];
                if (!kept && old != untouched) ++omitted;
                Check(cpu[y * cpuStride + x] == (kept ? old : untouched), "software control rows only");
            }
        }
        return omitted;
    };
    const auto omitted = checkStrip(border, at.Y - expanded.radarTopRows, at.Y);
    const auto omittedBelow = checkStrip(below, below.Y, below.Y + expanded.radarBottomRows);
    const auto omittedTiles = checkStrip(tiles, expanded.tileTop, tileEnd);
    expected.Unlock();
    cache.Unlock();
    Check(omitted && omittedBelow && omittedTiles, "nonempty trim rows moved off CPU");
    auto compressed = bottomArt;
    auto* custom = reinterpret_cast<SHPFile*>(compressed.data());
    custom->Frames[0].Flags |= 2;
    Check(!Pause_Bottom_Rows(expanded, firstButton, below, *custom), "compressed trim stays in software");
    auto missing = art;
    missing.bottom = nullptr;
    auto fallback = expanded;
    missing.Trim(fallback, title, firstButton, false, heading, border, below);
    Check(!fallback.radarBottomRows && fallback.radarTopRows == 17, "missing lower strip resets only its rows");
    auto showRadar = [&](const PauseRegion& layout) {
        auto* list = pause.Begin(parent, parent, PanelSlot::Preview, layout.bounds, nullptr);
        Check(list && Record_Pause_Art(*list, layout, drawer, bg, false)
            && art.Record(*list, layout) && pause.Commit(device, gpu), "pause radar");
    };
    // The software strips and the selected list row must show through.
    const Rect topLabel(635, 1, 152, 19), sideButton(656, 207, 118, 24);
    auto strips = [&](Surface& dest) {
        dest.Fill_Rect(topLabel, 0x2749);
        dest.Fill_Rect(sideButton, 0x6141);
        dest.Fill_Rect(Pause_Rect(back), 0x7125);
    };
    strips(cache);
    strips(expected);
    Draw_Shape(expected, side, reinterpret_cast<ShapeSet*>(radar), 0, at.Top_Left(), expected.Get_Rect(), SHAPE_WIN_REL);
    showRadar(expanded);
    auto titleText = [](Surface& dest) {
        LTRBStruct rect{637, 2, 798, 22};
        OwnerDraw::DrawWideText(&dest, L"Save Game", &rect, BitFont::Instance, 0xe6c558, 17, 12, 0, 9, 1);
    };
    titleText(expected);
    label(pause, parent, caption, PanelSlot::PauseTitle, {637, 2, 798, 22}, titleText);
    auto updateHelp = [&](const wchar_t* message, unsigned ink) {
        auto draw = [&](Surface& dest) {
            LTRBStruct rect{3, 577, 481, 597};
            OwnerDraw::DrawWideText(&dest, message, &rect, BitFont::Instance, ink, 16, 12, 0, 0, 0);
        };
        expected.Fill_Rect({3, 577, 479, 21}, 0);
        draw(expected);
        label(pause, parent, help, PanelSlot::PauseHelp, {3, 577, 481, 597}, draw);
        compare(expected, cache, false);
    };
    updateHelp(L"Save the mission under a different name", 0xe6c558);
    updateHelp(L"Back", 0x827347);
    pause.Release_Device();
    Check(pause.Recreate(device, gpu), "recover pause radar");
    compare(expected, cache, false);
    // A confirmation over the right edge captures only the affected patch.
    auto crossRadar = [&](const PauseRegion& layout, RECT popupArea) {
        const auto crossing = Pause_Rect(popupArea);
        DSurface local(crossing.Width, crossing.Height, true);
        local.Blit_From(local.Get_Rect(), cache, crossing, false, true);
        Pause_Modal_Base(local, drawer, bg, layout, popupArea);
        art.Restore(local, layout, popupArea);
        pause.Replay_Controls(local.Lock(), local.Stride(), popupArea);
        local.Unlock();
        composed.Blit_From(composed.Get_Rect(), cache, cache.Get_Rect(), false, true);
        composed.Blit_From(crossing, local, local.Get_Rect(), false, true);
        const RECT popupCover[2]{popupArea, {}};
        Compare_Panels(device, gpu, expected, static_cast<const unsigned short*>(composed.Lock()), none,
            [&](SIZE client, SIZE logical) { return pause.Draw(gpu, parent, client, logical, popupCover) != 0; });
        composed.Unlock();
    };
    crossRadar(expanded, {487, 7, 713, 509});
    crossRadar(expanded, {664, 348, 761, 464});
    crossRadar(expanded, {11, 514, 708, 589});
    Check(pause.Remove(help) && !pause.Remove(help), "retire only the moved help control");
    expected.Fill_Rect({3, 577, 479, 21}, 0);
    compare(expected, cache, false);
    std::puts("PASS retained GAME.FNT pause title, shorter help, modal text, partial replay, device restore and hide");
    expanded.controls = {};
    showRadar(expanded);
    // The retained panel fills transparent background pixels with black.
    expected.Fill_Rect(Pause_Rect(region.bounds), 0);
    Draw_Shape(expected, drawer, reinterpret_cast<ShapeSet*>(bg), 0, {0, 0}, expected.Get_Rect(), SHAPE_WIN_REL);
    compare(expected, cache, false);
    Check(pause.Remove(parent) && !pause.Owner(), "release pause radar");
    PauseRegion abort{region.bounds};
    Add_Pause_Control(abort.controls, -1, {150, 269, 628, 300});
    Check(!Reserve_Pause_Radar(abort, at, *radar, 800, {}, firstButton, true), "prompt overlaps sidebar");
    abort.controls = {};
    Add_Pause_Control(abort.controls, -1, {150, 269, 495, 300});
    const RECT leave{653, 227, 778, 252};
    Check(!Reserve_Pause_Radar(abort, at, *radar, 800, {}, leave)
        && !Reserve_Pause_Radar(abort, at, *radar, 800, title, leave, true)
        && Reserve_Pause_Radar(abort, at, *radar, 800, {}, leave, true), "only explicit untitled layouts");
    art.Trim(abort, {}, leave, true, heading, border, below);
    Check(abort.credits && abort.radarTopRows == 32 && abort.radarBottomRows == 61, "untitled abort strips");
    auto shifted = abort;
    art.Trim(shifted, {}, leave, true, {632, 1, 168, 16}, border, below);
    Check(!shifted.credits && shifted.radarTopRows == 32, "offset heading stays in software");
    cache.Fill(0);
    expected.Fill(0);
    Draw_Shape(expected, drawer, reinterpret_cast<ShapeSet*>(bg), 0, {0, 0}, expected.Get_Rect(), SHAPE_WIN_REL);
    Draw_Shape(expected, side, reinterpret_cast<ShapeSet*>(credits), 0, heading.Top_Left(), expected.Get_Rect(), SHAPE_WIN_REL);
    Draw_Shape(expected, side, reinterpret_cast<ShapeSet*>(top), 0, border.Top_Left(), expected.Get_Rect(), SHAPE_WIN_REL);
    Draw_Shape(expected, side, reinterpret_cast<ShapeSet*>(radar), 0, at.Top_Left(), expected.Get_Rect(), SHAPE_WIN_REL);
    Draw_Shape(expected, side, reinterpret_cast<ShapeSet*>(bottom), 0, below.Top_Left(), expected.Get_Rect(), SHAPE_WIN_REL);
    Pause_Patch(cache, drawer, bg, {}, {}, abort.controls);
    const Rect question(206, 274, 202, 13);
    cache.Fill_Rect(question, 0x8b75);
    expected.Fill_Rect(question, 0x8b75);
    Pause_Title_Base(cache, side, top, border, abort.radarTopRows);
    Pause_Button_Base(cache, side, bottom, below, abort.radarBottomRows);
    showRadar(abort);
    compare(expected, cache, false);
    crossRadar(abort, {487, 7, 713, 209});
    pause.Release_Device();
    Check(pause.Recreate(device, gpu), "rebuild untitled strips");
    compare(expected, cache, false);
    Check(pause.Remove(parent) && !pause.Owner(), "close abort");
    std::printf("PASS SIDE2B.SHP, 4 tiles, 1 dispatch, %u changed pixels omitted from software\n", omittedTiles);
    std::printf("PASS SIDE1.SHP, %d rows retained, %u changed pixels omitted from software, abort CREDITS+TOP+SIDE1 16+32+61\n",
        expanded.radarBottomRows, omittedBelow);
    std::puts("PASS pause radar, title and buttons, list mask, popup crossing, restore and teardown");
    std::printf("PASS pause TOP.SHP, %d rows retained and %u changed pixels omitted from software\n",
        expanded.radarTopRows, omitted);
}

void Score_Status(ID3D11Device& device, ID3D11DeviceContext& gpu)
{
    constexpr auto host = Score_Pcx_Slot(0xbc6, 0x6d2), ready = Score_Pcx_Slot(0xbc6, 0x6d3);
    constexpr auto left = Score_Pcx_Slot(0xbc6, 0x6da), right = Score_Pcx_Slot(0xbc6, 0x6db);
    static_assert(host == PanelSlot::ScoreBar && unsigned(ready) == unsigned(host) + 1
        && unsigned(left) == unsigned(host) + 2 && unsigned(right) == unsigned(host) + 3
        && Score_Pcx_Slot(0xbc6, 0x6dc) == PanelSlot::Count);
    static_assert(Score_Text_Slot(0xbc6, 0x6d2) == PanelSlot::Count
        && Score_Text_Slot(0xbc6, 0x6d3) == PanelSlot::Count
        && Score_Pcx_Slot(0x108, 0x6d2) == PanelSlot::Count
        && Score_Pcx_Slot(0xbc6, 0x78f) == PanelSlot::Count
        && Score_Pcx_Slot(0xbc6, 0x6d4) == PanelSlot::Count);
    static_assert(Score_Pcx_Slot(0x108, 0x790) == host && Score_Pcx_Slot(0x108, 0x791) == ready
        && unsigned(Score_Pcx_Slot(0x108, 0x78f)) == unsigned(host) + 2
        && unsigned(Score_Pcx_Slot(0x108, 0x798)) + 1 == unsigned(PanelSlot::ScoreText));
    SurfaceCacheClass cache;
    Check(cache.CachePCX("wolhost.pcx") && cache.CachePCX("wolacpt.pcx"), "co-op PCX input");
    const HWND owner = reinterpret_cast<HWND>(3014), one = reinterpret_cast<HWND>(1746);
    const HWND two = reinterpret_cast<HWND>(1747);
    const std::vector<unsigned short> base(800 * 600, 0x3926);
    DSurface expected(800, 600, true);
    expected.Fill(0x3926);
    Dx11PagePanels panels;
    auto record = [&](HWND control, PanelSlot slot, const char* filename, int y) {
        auto* source = cache.GetSurface(filename);
        Check(source != nullptr, filename);
        const Rect rect(80, y, source->Get_Width(), source->Get_Height());
        auto* list = panels.Begin(owner, control, slot, {80, y, 80 + rect.Width, y + rect.Height}, nullptr);
        Check(list && Page_Bitmap(*list, rect, *source, 0xf81f) && panels.Commit(device, gpu), filename);
        Check(cache.DrawTrans(rect, expected, *source, static_cast<short>(0xf81f)), "PCX reference");
        cache.Remove(filename);
        return rect;
    };
    record(one, host, "wolhost.pcx", 160);
    const auto second = record(two, ready, "wolacpt.pcx", 196);
    constexpr RECT clear[2]{}, cover[2]{{86, 161, 90, 167}, {85, 200, 90, 204}};
    auto compare = [&](const RECT (&occlusion)[2], unsigned long long mask) {
        Compare_Panels(device, gpu, expected, base.data(), occlusion, [&](SIZE client, SIZE logical) {
            return panels.Draw(gpu, owner, client, logical, occlusion) == mask;
        });
    };
    constexpr auto firstBit = 1ull << unsigned(host), secondBit = 1ull << unsigned(ready);
    compare(clear, firstBit | secondBit);
    compare(cover, firstBit | secondBit);
    Check(panels.Remove(two) && !panels.Remove(two), "co-op ready cleared");
    expected.Fill_Rect(second, 0x3926);
    compare(clear, firstBit);
    Check(panels.Remove(one) && !panels.Owner(), "co-op host cleared");
    Check(cache.CachePCX("usai.pcx") && cache.CachePCX("rani.pcx"), "co-op country flags");
    expected.Fill(0x3926);
    const HWND a = reinterpret_cast<HWND>(1754), b = reinterpret_cast<HWND>(1755);
    record(a, left, "usai.pcx", 160);
    record(b, right, "rani.pcx", 196);
    compare(cover, (1ull << unsigned(left)) | (1ull << unsigned(right)));
    Check(panels.Remove(a) && panels.Remove(b) && !panels.Owner(), "co-op flags cleared");
    std::puts("PASS co-op host and ready PCX, flags, occlusion, source release and hide");
}

void Progress_Panel(ID3D11Device& device, ID3D11DeviceContext& gpu, ConvertClass& drawer, const char* asset)
{
    auto art = Load(asset);
    ProgressScreenClass progress;
    progress.Buffer = art.data();
    progress.GraphicDrawer = &drawer;
    progress.Field71 = true;
    ColorScheme colors;
    colors.HSV = HSVClass(11, 229, 213);
    const HWND dialog = reinterpret_cast<HWND>(261), locator = reinterpret_cast<HWND>(1593);
    const HWND preview = reinterpret_cast<HWND>(1128);
    const RECT cover[2]{};
    const std::vector<unsigned short> base(800 * 600, 0x3926);
    DSurface expected(800, 600, true), scratch(800, 600, true);
    Dx11PagePanels panels;
    int width, height;
    progress.Bar_Size(&width, &height);
    const RECT rect{281, 346, 281 + width, 346 + height};
    auto* other = panels.Begin(dialog, preview, PanelSlot::Preview, {614, 49, 699, 115}, &scratch);
    Check(other && panels.Commit(device, gpu), "retain map preview");
    for (int pct : {0, 1, 51, 100, 0}) {
        expected.Fill(0x3926);
        progress.Draw_Bar({281, 346}, pct / 100., &expected, &colors);
        auto* commands = panels.Begin(dialog, locator, PanelSlot::MapProgress, rect, dialog);
        Check(commands && !panels.Has_Map_Progress(), "pending map progress");
        {
            PageCapture record(&scratch, commands);
            progress.Draw_Bar({281, 346}, pct / 100., &scratch, &colors);
        }
        Check(panels.Commit(device, gpu) && panels.Has_Map_Progress(), "map progress commit");
        Compare_Panels(device, gpu, expected, base.data(), cover, [&](SIZE client, SIZE logical) {
            return panels.Draw(gpu, dialog, client, logical, cover) == (1ull | (1ull << unsigned(PanelSlot::MapProgress)));
        });
    }
    Check(panels.Remove(locator) && !panels.Has_Map_Progress() && panels.Has_Preview(dialog, preview, &scratch)
        && panels.Remove(dialog) && !panels.Owner(), "clear progress without clearing preview");
    std::printf("PASS %s Draw_Bar 0/1/51/100/0 with preview and cleanup\n", asset);
}

void Panels(ID3D11Device& device, ID3D11DeviceContext& gpu, ConvertClass& drawer)
{
    const HWND dialog = reinterpret_cast<HWND>(1), preview = reinterpret_cast<HWND>(2);
    const HWND campaign = reinterpret_cast<HWND>(3);
    Dx11PagePanels panels;
    constexpr RECT cover[2]{{90, 110, 131, 172}, {507, 326, 529, 400}};
    DSurface expected(800, 600, true), map(19, 23, true);
    expected.Fill(0x3926);
    map.Fill(0x2356);
    map.Put_Pixel({0, 0}, 0xdead);
    const Rect dest(424, 300, 181, 132);
    auto* list = panels.Begin(dialog, preview, PanelSlot::Preview, {420, 298, 637, 441}, &map);
    Check(list && Page_Bitmap(*list, dest, map) && panels.Commit(device, gpu), "preview image");
    expected.Blit_From(dest, map, map.Get_Rect(), false, false);
    auto icon = Load("FSALG.SHP");
    auto* shape = reinterpret_cast<SHPStruct*>(icon.data());
    const Point2D origin(65, 70);
    const Rect clip(65, 70, 348, 136);
    list = panels.Begin(dialog, campaign, PanelSlot::Campaign0, {65, 70, 413, 206}, nullptr);
    Check(shape->Get_Count() > 1, "campaign animation frames");
    Check(list && Page_Shape(*list, drawer, shape, origin, clip), "campaign recording");
    Check(panels.Commit(device, gpu), "campaign commit");
    Draw_Shape(expected, drawer, (ShapeSet*)shape, 0, {0, 0}, clip, SHAPE_WIN_REL);
    std::printf("FSALG.SHP %dx%d, frame %dx%d\n", shape->Get_Width(), shape->Get_Height(),
        shape->GetFrameBounds(0).Width, shape->GetFrameBounds(0).Height);
    // Retain score textures below the typewriter text, even at the last bit of the mask.
    auto score = Load("ASCRAMD.SHP");
    auto* animation = reinterpret_cast<SHPStruct*>(score.data());
    const Rect animationBox(18, 281, 424, 220);
    auto* anim = panels.Begin(dialog, reinterpret_cast<HWND>(4), PanelSlot::ScoreAnimation,
        {18, 281, 442, 501}, nullptr);
    Check(anim && Page_Shape(*anim, drawer, animation, {18, 281}, animationBox, 1)
        && panels.Commit(device, gpu), "score animation");
    Draw_Shape(expected, drawer, (ShapeSet*)animation, 1, {0, 0}, animationBox, SHAPE_WIN_REL);
    std::printf("ASCRAMD.SHP frame %dx%d at %d,%d\n", animation->GetFrameBounds(1).Width,
        animation->GetFrameBounds(1).Height, animation->GetFrameBounds(1).X, animation->GetFrameBounds(1).Y);
    const HWND row = reinterpret_cast<HWND>(5), label = reinterpret_cast<HWND>(6);
    auto* bar = panels.Begin(dialog, row, PanelSlot::ScoreBar, {32, 310, 51, 333}, nullptr);
    map.Put_Pixel({2, 3}, 0xf81f);
    Check(bar && Page_Bitmap(*bar, Rect(32, 310, 19, 23), map, 0xf81f) && panels.Commit(device, gpu), "score bar");
    expected.Fill_Rect(Rect(32, 310, 19, 23), 0x2356);
    expected.Put_Pixel({32, 310}, 0xdead);
    DSurface under(800, 600, true);
    under.Fill(0x3926);
    Draw_Shape(under, drawer, (ShapeSet*)animation, 1, {0, 0}, animationBox, SHAPE_WIN_REL);
    expected.Put_Pixel({34, 313}, under.Get_Pixel({34, 313}));
    constexpr auto cell = Score_Text_Slot(0x108, 0x3ea);
    static_assert(unsigned(cell) == 63 && Score_Text_Slot(0x108, 0x6ba) != cell);
    auto* ink = panels.Begin(dialog, label, cell, {32, 310, 91, 335}, nullptr);
    auto number = [](Surface& target) {
        LTRBStruct box{32, 310, 90, 334};
        OwnerDraw::DrawWideText(&target, L"12425", &box, BitFont::Instance, 0x8339ff, 16, 12, 0, 4, 1);
    };
    {
        PageCapture capture(&under, ink);
        number(under);
    }
    Check(ink && panels.Commit(device, gpu), "score typewriter");
    number(expected);
    const std::vector<unsigned short> base(800 * 600, 0x3926);
    Compare_Panels(device, gpu, expected, base.data(), cover, [&](SIZE client, SIZE logical) {
        return !panels.Draw(gpu, preview, client, logical, cover)
            && panels.Draw(gpu, dialog, client, logical, cover) == (3ull | (1ull << unsigned(PanelSlot::ScoreAnimation))
                | (1ull << unsigned(PanelSlot::ScoreBar)) | (1ull << unsigned(cell)));
    });
    Check(!panels.Remove_Preview(&expected) && panels.Remove_Preview(&map)
        && panels.Remove(campaign) && panels.Remove(label) && panels.Remove(dialog) && !panels.Owner(), "preview teardown");
    // Dialog 3014 has 10 player cells, 3 status controls, 5 headings and elapsed time.
    constexpr int coopIds[]{1921, 1922, 1923, 1924, 1925, 1926, 1927, 1928, 1929, 1930,
        1480, 1802, 1803, 1693, 1694, 1695, 1696, 1931, 1002};
    std::uint64_t used = 0;
    for (int id : coopIds) {
        const auto slot = Score_Text_Slot(3014, id);
        Check(slot >= PanelSlot::ScoreText && slot < PanelSlot::Count && !(used & (1ull << unsigned(slot))),
            "unique intermission score slot");
        used |= 1ull << unsigned(slot);
    }
    Check(Score_Text_Slot(3014, 1041) == PanelSlot::Count && Score_Text_Slot(3014, 1042) == PanelSlot::Count
        && Score_Text_Slot(3014, 1128) == PanelSlot::Count && Score_Text_Slot(264, 1041) != PanelSlot::Count,
        "co-op controls never claim player score slots");
    std::puts("PASS score animation, PCX key, typewriter and score cells including co-op");
    std::puts("PASS campaign, preview, panel scaling, dropdown and tooltip, removal");

    const auto selectMap = reinterpret_cast<HWND>(107), skirmish = reinterpret_cast<HWND>(258);
    const auto frame1128 = reinterpret_cast<HWND>(1128);
    auto paint = [&](HWND parent, const void* source) {
        auto* commands = panels.Begin(parent, frame1128, PanelSlot::Preview, {0, 0, 16, 16}, source);
        Check(commands && !panels.Has_Preview(parent, frame1128, source), "pending preview");
        commands->Box(0, 0, 16, 16, 0x1234);
        Check(panels.Commit(device, gpu), "submit preview");
    };
    paint(skirmish, &map);
    Check(panels.Has_Preview(skirmish, frame1128, &map) && !panels.Has_Preview(selectMap, frame1128, &map)
        && !panels.Has_Preview(skirmish, campaign, &map) && !panels.Has_Preview(skirmish, frame1128, nullptr)
        && !panels.Has_Preview(skirmish, frame1128, &expected), "258 parent, then transparent child");
    Check(panels.Remove(frame1128) && !panels.Has_Preview(skirmish, frame1128, &map), "skip, hide or move");
    const auto coop = reinterpret_cast<HWND>(3014);
    paint(coop, &map);
    Check(panels.Has_Preview(coop, frame1128, &map) && !panels.Has_Preview(skirmish, frame1128, &map)
        && panels.Remove_Preview(&map) && !panels.Owner(), "co-op parent preview and release");
    paint(selectMap, &map);
    paint(selectMap, &expected);
    Check(!panels.Remove_Preview(&map) && panels.Has_Preview(selectMap, frame1128, &expected)
        && panels.Remove_Preview(&expected) && !panels.Owner(), "107 child repaint and selection replacement");
    paint(skirmish, &map);
    panels = {};
    Check(!panels.Has_Preview(skirmish, frame1128, &map), "device replacement");
    // The child can be the first paint after returning from a match. Reuse
    // the decoded bitmap without keeping the previous dialog's GPU panel.
    for (int pass = 0; pass < 2; ++pass) {
        auto* commands = panels.Begin(skirmish, frame1128, PanelSlot::Preview, {420, 298, 637, 441}, &map);
        Check(commands && Page_Bitmap(*commands, dest, map) && panels.Commit(device, gpu)
            && panels.Has_Preview(skirmish, frame1128, &map), "restore skirmish bitmap after re-entry");
        Check(panels.Remove(pass ? skirmish : frame1128) && !panels.Has_Preview(skirmish, frame1128, &map),
            "retire preview on transition or dialog close");
    }
    std::puts("PASS 258/1128 parent preview, 107/1128 child preview and invalidation");
}

void Test(ID3D11Device& device, ID3D11DeviceContext& gpu, const std::string& dir)
{
    CD::Override_Swap(true);
    RAMFileClass keys(const_cast<char*>(Keys), static_cast<int>(std::strlen(Keys)));
    INIClass ini;
    ini.Load(keys);
    const auto key = ini.Get_PKey(true);
    MixFileClass langmd((dir + "/LANGMD.MIX").c_str(), &key), language((dir + "/LANGUAGE.MIX").c_str(), &key);
    MixFileClass expansion((dir + "/EXPANDMD01.MIX").c_str(), &key);
    MixFileClass md((dir + "/RA2MD.MIX").c_str(), &key), base((dir + "/RA2.MIX").c_str(), &key);
    MixFileClass ntrl("NTRLMD.MIX", &key), neutral("NEUTRAL.MIX", &key);
    MixFileClass iso("ISOGENMD.MIX", &key), isobase("ISOGEN.MIX", &key);
    MixFileClass cachemd("CACHEMD.MIX", &key), cache("CACHE.MIX", &key);
    MixFileClass localmd("LOCALMD.MIX", &key), local("LOCAL.MIX", &key);
    MixFileClass conqmd("CONQMD.MIX", &key), conq("CONQUER.MIX", &key);
    MixFileClass genermd("GENERMD.MIX", &key), generic("GENERIC.MIX", &key);
    MixFileClass loadmd("LOADMD.MIX", &key), load("LOAD.MIX", &key);
    MixFileClass sidemd("SIDEC01MD.MIX", &key), side("SIDEC01.MIX", &key);
    {
        // A switch may use the expansion art, the original art, or both.
        // Compare the direct archive reader with the normal mounted view.
        std::vector<unsigned char> bytes(65536);
        Check(!sidemd.Read_Member("MISSING-PIECE.SHP",bytes.data(),int(bytes.size())) &&
            !side.Read_Member("MISSING-PIECE.SHP",bytes.data(),int(bytes.size())), "missing side member");
        bool valid = true;
        for (const char* name : {"SIDE1.SHP","SIDE2.SHP","SIDE3.SHP","SIDEBAR.PAL"}) {
            const auto expected = Load(name);
            const auto* archive = &sidemd;
            int count = archive->Read_Member(name,bytes.data(),int(bytes.size()));
            if (!count) {
                archive = &side;
                count = archive->Read_Member(name,bytes.data(),int(bytes.size()));
            }
            Check(count > 0 && size_t(count) == expected.size() &&
                !std::memcmp(bytes.data(),expected.data(),expected.size()), name);
            if (!std::strcmp(name,"SIDEBAR.PAL")) {
                Check(count == 768,"side palette size");
            } else {
                Check(count >= 32,"side SHP header");
                const auto* stock = reinterpret_cast<const SHPStruct*>(expected.data());
                const SidebarPiece piece{name,0,0,stock->Get_Width(),stock->Get_Height()};
                const bool accepted = ValidSidebarPiece({bytes.data(),size_t(count)},piece);
                std::printf("%s %dx%d frames=%d size=%d valid=%d\n",name,piece.width,piece.height,
                    stock->Get_Count(),count,int(accepted));
                valid &= accepted;
            }
            bytes[0] ^= 0xff;
            Check(!archive->Read_Member(name,bytes.data(),count-1) && bytes[0]!=expected[0],
                "undersized side member buffer remains untouched");
        }
        Check(valid,"single-frame side art");
        bytes.resize(1024 * 1024);
        int checked = 0;
        for (const char* name : {"ADDON.SHP","TOP.SHP","CREDITS.SHP","RADAR.SHP","SELL.SHP","REPAIR.SHP",
            "R-DN.SHP","R-UP.SHP","TAB00.SHP","TAB01.SHP","TAB02.SHP","TAB03.SHP","DIPLOBTN.SHP","OPTBTN.SHP",
            "LSPACER.SHP","LENDCAP.SHP","BTTNBKGD.SHP","RENDCAP.SHP","BUTTON00.SHP","BUTTON24.SHP"}) {
            int n = sidemd.Read_Member(name,bytes.data(),int(bytes.size()));
            if (!n) n = side.Read_Member(name,bytes.data(),int(bytes.size()));
            if (!n) continue;
            Check(ValidSidebarArt({bytes.data(),size_t(n)}),name);
            ++checked;
        }
        std::printf("PASS %d optional sidebar SHP animations validated\n",checked);
        std::puts("PASS isolated mixed sidebar archive reads, missing member and short capacity");
    }
    Colors::Init();
    BitText text;
    BitText::Instance = &text;
    Check(BitFont::Instance && BitFont::Instance->InternalPTR, "GAME.FNT");
    Dx11Page layer;
    Check(!layer.Begin(device, {0, 600}), "empty page");
    GamePage page;
    page.size = {800, 600};
    Check(layer.Begin(device, page.size), "page shader");
    DSurface original(800, 600, true), scratch(800, 600, true);
    const Rect screen = original.Get_Rect();
    {
        using namespace YR::PerfHud;
        Panel hud;
        Frames times;
        times.fps = 60;
        scratch.Fill(0xffff);
        const Rect view(0, 0, 632, 568);
        // DX11 publishes a separate performance layer. Supply the native
        // dimensions normally installed by the frame owner.
        Clear_Battle_Hud();
        battleHud.native = page.size;
        hud.Format(Mode::Hardware, 60, times);
        hud.UpdateLoad({2.5, 4.0, 7.5, 768ull * 1024 * 1024}, L"NVIDIA GeForce RTX 5060 Laptop GPU");
        const Rect area = hud.Draw(scratch, view, 24);
        const auto& overlay = battleHud.layers[BattleHud::PerformanceSlot];
        const RECT bounds{area.X, area.Y, area.X + area.Width, area.Y + area.Height};
        Check(area.Width > 180 && area.X + area.Width < view.Width && area.Y + area.Height <= 544 &&
              (battleHud.mask & (1u << BattleHud::PerformanceSlot)) && overlay.data &&
              EqualRect(&overlay.bounds, &bounds) && overlay.backdropOpacity == 50 && !overlay.backdropRGB &&
              scratch.Get_Pixel(Point2D(area.X, area.Y)) == 0xffff,
              "process HUD publishes separate 50 percent black backdrop within view");
        Check(scratch.Fill_Rect_Trans(area, RGBClass(0,0,0), 50) &&
              scratch.Get_Pixel(Point2D(area.X, area.Y)) == 0x7bef &&
              scratch.Get_Pixel(Point2D(area.X - 1, area.Y)) == 0xffff, "CPU shade and boundary");
        hud.Format(Mode::Basic, 60, times);
        const Rect basic = hud.Draw(scratch, view, 24);
        Check(basic.Width < area.Width && basic.Height < area.Height, "HUD resizes after leaving hardware mode");
        hud.Format(Mode::Hidden, 60, times);
        Clear_Battle_Hud();
        battleHud.native = page.size;
        Check(!hud.Draw(scratch, view, 24).Is_Valid() && !battleHud.mask, "hidden HUD emits no background");
        Clear_Battle_Hud();
        std::puts("PASS GAME.FNT hardware names, process HUD shade, layout and hide");
    }
    auto palette = Load("MPLSU.PAL");
    for (auto& c : palette) c <<= 2;
    PaletteClass pal(palette.data());
    ConvertClass drawer(pal, pal, original);
    auto pauseArt = Load("BKGDMD.SHP"), dialogArt = Load("PUDLGBGA.SHP");
    auto* bg = reinterpret_cast<SHPStruct*>(pauseArt.data());
    auto* msg = reinterpret_cast<SHPStruct*>(dialogArt.data());
    std::printf("BKGDMD.SHP %dx%d PUDLGBGA.SHP %dx%d\n", bg->Get_Width(), bg->Get_Height(),
        msg->Get_Width(), msg->Get_Height());
    Pause_Panels(device, gpu, bg, msg);
    Panels(device, gpu, drawer);
    Score_Status(device, gpu);
    Progress_Panel(device, gpu, drawer, "PROGBAR2.SHP");
    Progress_Panel(device, gpu, drawer, "SPLDBR.SHP");
    auto back = Load("LS800USTATES.SHP");
    auto bar = Load("PROGBARM.SHP");
    auto* art = reinterpret_cast<SHPStruct*>(back.data());
    auto* progress = reinterpret_cast<SHPStruct*>(bar.data());
    original.Fill(0x1bef);
    page.background.Box(0, 0, 800, 600, 0x1bef);
    Draw_Shape(original, drawer, (ShapeSet*)art, 0, {0, 0}, screen, SHAPE_WIN_REL);
    Check(Page_Shape(page.background, drawer, art, {0, 0}, screen), "loading image");
    Rect shade(9, 153, 407, 128);
    ODFillRectTrans(&shade, &original, 0, 159);
    Page_Box(page.background, shade, 159, PageCommands::Shade);
    auto print = [](Surface& surface) {
        LTRBStruct box{16, 161, 215, 210};
        OwnerDraw::DrawWideText(&surface, L"Loading 30%  \r\nWrap clipped briefing   1234567890",
            &box, BitFont::Instance, 0x95e9a7, 2, 12, 0, 0, 0);
    };
    const auto before = BitFont::Instance->String_Pixel_Width(L"FPS 60  12345", 0);
    Check(YR::Text::Open(L"Segoe UI", nullptr, 0, 400, true), "DirectWrite page face");
    Check(before == BitFont::Instance->String_Pixel_Width(L"FPS 60  12345", 0), "preserve HUD metrics");
    Check(YR::Text::Open(L"Segoe UI", nullptr, 0, 400), "natural font advances");
    auto* font = BitFont::Instance;
    const wchar_t* sampleText = L"Wide 123";
    const auto measured = font->String_Pixel_Width(sampleText, 0);
    Check(measured == text.Print(font, &scratch, sampleText, 0, 0, 0, 0), "native advance and layout agree");
    std::wstring styled = L"[size=26][color=#FD8040][b]Wide[/b][/color][/size] 123";
    const auto plainWidth = font->String_Pixel_Width(styled.c_str(),0);
    YR::Text::CompileCsf(styled);
    int styledWidth = 0, styledHeight = 0;
    font->GetTextDimension(styled.c_str(), &styledWidth, &styledHeight, 0);
    Check(styledWidth < plainWidth && styledHeight >= 26 &&
        styledWidth == text.Print(font,&scratch,styled.c_str(),0,0,0,0), "CSF styles measure and print consistently");
    int wrapped = 0;
    font->GetTextDimension(styled.c_str(), nullptr, &wrapped, styledWidth-1);
    Check(wrapped > styledHeight && font->String_Pixel_Width(sampleText,0) == measured,
        "wrap rich text without leaking style into the next line of plain text");
    std::wstring unknown = L"[not-a-style] %s";
    YR::Text::CompileCsf(unknown);
    Check(unknown == L"[not-a-style] %s", "unknown markup and format placeholders stay literal");
    std::wstring escaped = L"[[b] %s[[/b][br]A[tab]B";
    YR::Text::CompileCsf(escaped);
    Check(escaped == L"[b] %s[/b]\nA\tB", "explicit brackets, placeholders and line controls");
    std::wstring broken = L"[u][bg=#FF0000]oops[/u][/bg]";
    const auto literal = broken;
    YR::Text::CompileCsf(broken);
    Check(broken == literal, "malformed markup stays readable");
    std::wstring decorated = L"[bg=#0000FF][color=#00FF00][u][s]Wide 123[/s][/u][/color][/bg]";
    YR::Text::CompileCsf(decorated);
    int artWidth = 0, artHeight = 0;
    font->GetTextDimension(decorated.c_str(), &artWidth, &artHeight, 0);
    Check(artWidth == measured && artHeight > 1, "decorations do not change text advances");
    PageCommands spans;
    font->Bounds = {};
    {
        PageCapture capture(&scratch, &spans);
        text.Print(font,&scratch,decorated.c_str(),21,85,0,0);
    }
    Check(spans.ops.size() >= 3 && spans.ops.front().kind == PageCommands::Fill &&
        spans.ops.front().w == artWidth && spans.ops.front().ink == 31 &&
        spans.ops.back().kind == PageCommands::Fill && spans.ops.back().ink == 0x07e0 &&
        spans.ops.back().w == artWidth && spans.ops[spans.ops.size()-2].y +
        spans.ops[spans.ops.size()-2].h == 85+artHeight, "one background, underline and strike per run");
    {
        MenuPaint ink;
        MenuCapture capture(ink, &scratch);
        font->Bounds = {24,85,25,86};
        text.Print(font,&scratch,decorated.c_str(),21,85,0,0);
        Check(!ink.quads.empty() && ink.quads[0].color == 31 && ink.quads[0].rect.left == 24 &&
            ink.quads[0].rect.right == 26 && ink.quads[0].rect.bottom == 87, "clip menu highlight to glyph bounds");
        font->Bounds = {};
    }
    for (int byOffset : {0,1}) {
        spans.Clear();
        PageCapture capture(&scratch, &spans);
        text.Print(font,&scratch,decorated.c_str(),21,85,byOffset ? 9 : 0,byOffset ? 0 : 1);
        Check(!spans.ops.empty() && spans.ops.front().w == font->String_Pixel_Width(L"W",0),
            "partial reveal does not highlight hidden letters");
    }
    std::wstring gradient = L"[gradient=#FF0000,#0000FF]A[b]B[/b][br]C[/gradient]";
    YR::Text::CompileCsf(gradient);
    spans.Clear();
    {
        PageCapture capture(&scratch, &spans);
        text.DrawShadow(font,&scratch,gradient.c_str(),21,85,180,90,0,0,0);
    }
    Check(spans.ops.size() >= 4 && spans.ops[spans.ops.size()-4].ink == 0xf800 &&
        spans.ops[spans.ops.size()-2].ink == YR::Text::Blend565(0xf800,31,127) &&
        spans.ops.back().ink == 31, "gradient survives nested bold and a line break");

    // Tiny asymmetric indexed fixtures in the test output directory, never in the MIX directory.
    const auto stem = L"yrtest" + std::to_wstring(GetCurrentProcessId());
    auto fixture = [](const std::wstring& name, const std::vector<unsigned char>& bytes) {
        HANDLE file = CreateFileW(name.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, 0, nullptr);
        Check(file != INVALID_HANDLE_VALUE, "create icon fixture");
        DWORD written{};
        const auto ok = WriteFile(file,bytes.data(),DWORD(bytes.size()),&written,nullptr);
        CloseHandle(file);
        Check(ok && written == bytes.size(), "write icon fixture");
    };
    const unsigned char truncated[] = {5,0,1};
    unsigned char decoded[2]{};
    Check(!Decode_Menu_Shp_Rows(truncated,2,1,decoded,true,sizeof(truncated)), "reject truncated SHP row");
    std::wstring mixIcon = L"[shp=FSALG.SHP,0,MPLSU.PAL,20]";
    YR::Text::CompileCsf(mixIcon);
    Check(mixIcon.size()==2 && font->String_Pixel_Width(mixIcon.c_str(),0)>0, "read SHP and palette from MIX");
    std::wstring invalid = L"[pcx=../foo.pcx][shp=bad.shp,-1][pcx=bad.pcx,100]";
    const auto unchanged = invalid;
    YR::Text::CompileCsf(invalid);
    Check(invalid == unchanged, "reject icon paths and invalid frame or height");
    std::vector<unsigned char> pcx(128+4+769);
    pcx[0]=10; pcx[1]=5; pcx[2]=1; pcx[3]=8; pcx[8]=1; pcx[10]=1;
    pcx[65]=1; pcx[66]=2; pcx[128]=1; pcx[131]=1; pcx[132]=12; pcx[136]=255;
    fixture(stem+L".pcx",pcx);
    std::vector<unsigned char> shp(56);
    shp[2]=2; shp[4]=2; shp[6]=2;
    shp[12]=2; shp[14]=2; shp[28]=66;
    shp[36]=2; shp[38]=2; shp[40]=3; shp[52]=56;
    shp.insert(shp.end(),{5,0,0,1,1, 5,0,1,0,1, 1,1,1,1});
    fixture(stem+L".shp",shp);
    std::vector<unsigned char> iconPal(768);
    iconPal[4]=63;
    fixture(stem+L".pal",iconPal);
    auto icons = L"[pcx="+stem+L".pcx,16][shp="+stem+L".shp,1,"+stem+L".pal,16]";
    YR::Text::CompileCsf(icons);
    auto raw = L"[icon="+stem+L".shp,0,"+stem+L".pal,16]";
    YR::Text::CompileCsf(raw);
    auto missing = L"A[shp="+stem+L".shp,2,"+stem+L".pal,16]B";
    YR::Text::CompileCsf(missing);
    const int advance = 16+font->State_2C;
    Check(icons.size()==4 && font->String_Pixel_Width(icons.c_str(),0)==advance*2 &&
        font->String_Pixel_Width(raw.c_str(),0)==advance &&
        font->String_Pixel_Width(missing.c_str(),0)==font->String_Pixel_Width(L"AB",0) &&
        YR::Text::Fit(*font,icons.c_str(),advance,0,false)==2 &&
        YR::Text::Fit(*font,icons.c_str(),999,1,false)==0, "icon advances, frame selection and atomic fit");
    for (auto ext : {L".pcx",L".shp",L".pal"})
        Check(DeleteFileW((stem+ext).c_str()), "release icon fixture after first layout");
    spans.Clear();
    {
        PageCapture capture(&scratch,&spans);
        text.Print(font,&scratch,icons.c_str(),21,85,0,0);
    }
    Check(spans.ops.size()==2 && spans.ops[0].kind==PageCommands::Image && spans.ops[0].ink==0 &&
        spans.ops[1].x==21+advance && spans.ops[1].h==16, "two color-keyed inline images");
    auto pixels = [&](int n) { return reinterpret_cast<const unsigned short*>(spans.storage.data()+spans.ops[n].offset/4); };
    Check(pixels(0)[0]==0xf800 && pixels(0)[15]==0 && pixels(1)[0]==0 && pixels(1)[15]==0x7e0,
        "PCX palette and compressed SHP palette with transparent index zero");
    {
        MenuPaint ink;
        MenuCapture capture(ink, &scratch);
        font->Bounds = {24,85,36,130};
        text.Print(font,&scratch,icons.c_str(),21,85,0,1);
        Check(ink.quads.size()==1 && ink.quads[0].rect.left==24 && ink.quads[0].rect.right==37 &&
            ink.bytes.size()==13*16*2, "crop a single revealed icon");
        font->Bounds = {};
    }
    spans.Clear();
    {
        PageCapture capture(&scratch,&spans);
        text.Print(font,&scratch,icons.c_str(),21,85,1,0);
        Check(spans.ops.empty(), "a split icon marker cannot reveal the icon");
        text.Print(font,&scratch,icons.c_str(),21,85,0,1);
        Check(spans.ops.size()==1, "one character reveals only the first icon");
    }
    std::puts("PASS rich text gradients, inline PCX and SHP frames, palette, transparency and clipping");
    std::wstring objective = L"[bg=#194161][u]Hold the bridge[/u][br][s]Old[/s][tab][color=#FFAA00]New[/color][/bg]";
    YR::Text::CompileCsf(objective);
    std::puts("PASS rich text span batching, clipping, partial reveal and literal brackets");
    std::wstring briefing = L"[size=26][color=#FD8040]First\r\nSecond\r\nThird\r\nLast[/color][/size]";
    YR::Text::CompileCsf(briefing);
    int fullHeight = 0;
    font->GetTextDimension(briefing.c_str(), nullptr, &fullHeight, 180);
    Check(fullHeight > 60, "mixed font briefing overflows its viewport");
    auto mixed = [&](Surface& target) {
        font->Bounds = {494, 31, 590, 108};
        text.DrawShadow(font,&target,icons.c_str(),490,41,90,38,1,0,0);
        text.DrawShadow(font,&target,gradient.c_str(),537,38,45,68,1,0,0);
        font->Bounds = {490, 121, 578, 210};
        text.DrawShadow(font,&target,objective.c_str(),484,116,94,94,1,0,0);
        font->Bounds = {};
        LTRBStruct viewport{270, 200, 450, 260};
        OwnerDraw::DrawWideText(&target, briefing.c_str(), &viewport, font, 0xffffff,
            16, 0, fullHeight - 60, 0, 0);
        font->Bounds = {30,230,120,249};
        text.DrawShadow(font,&target,styled.c_str(),24,224,180,40,1,0,0);
        font->Bounds = {};
    };
    print(original);
    mixed(original);
    {
        PageCapture capture(&scratch, &page.background);
        print(scratch);
        mixed(scratch);
    }
    YR::Text::ResetIcons();
    Check(font->String_Pixel_Width(icons.c_str(),0)==0, "asset reset invalidates absent icons and layout");
    // CREATE_NEW prevents the fixture from replacing any existing settings.
    const std::string fontIni = "[Font]\nEnabled=yes\nFamily=Segoe UI\n[Icons]\nBadge=FSALG.SHP,0,MPLSU.PAL,20\n"
        "[TextStyle.Gold]\nColor=#FF0000\nGradientEnd=#0000FF\n";
    fixture(L"YR-Font.ini",std::vector<unsigned char>(fontIni.begin(),fontIni.end()));
    YR::Text::LegacyOptions legacy{L"",16,2};
    YR::Text::Configure(&legacy); // Explicit native settings retain the icon and style.
    Check(DeleteFileW(L"YR-Font.ini"), "release example settings");
    std::wstring preset = L"[icon=badge][Gold]AB[/Gold]";
    YR::Text::CompileCsf(preset);
    spans.Clear();
    {
        PageCapture capture(&scratch,&spans);
        text.Print(font,&scratch,preset.c_str(),21,85,0,0);
    }
    Check(spans.ops.size()==3 && spans.ops.front().kind==PageCommands::Image &&
        spans.ops[1].ink==0xf800 && spans.ops[2].ink==31, "INI icon alias and gradient preset");
    {
        // Explicit off wins even when a companion requests a vector font.
        std::string bitmapIni = fontIni;
        bitmapIni.replace(bitmapIni.find("Enabled=yes"),11,"Enabled=no");
        fixture(L"YR-Font.ini",std::vector<unsigned char>(bitmapIni.begin(),bitmapIni.end()));
        YR::Text::Configure(&legacy);
        Check(DeleteFileW(L"YR-Font.ini"), "release bitmap settings");
        Check(!YR::Text::Enabled() && YR::Text::RichTextEnabled() && !YR::Text::Legacy() &&
            !YR::Text::HasPrivateFile() && !YR::Text::Measure(*font,L"Plain",nullptr,nullptr,0) &&
            before == font->String_Pixel_Width(L"FPS 60  12345",0), "preserve plain GAME.FNT path");
        auto compile = [](const wchar_t* raw) {
            std::wstring s(raw);
            YR::Text::CompileCsf(s);
            Check(s.find(L'[')==s.npos, "recognized bitmap markup");
            return s;
        };
        auto red = compile(L"[color=#AA0000][b]AB[/b][/color]");
        auto green = compile(L"[color=#55FF55]AB[/color]");
        auto under = compile(L"[u][b]AB[/b][/u]");
        auto mixedBitmap = compile(L"[icon=badge][Gold]AB[/Gold][font=Heading][size=24][i]Test[/i][/size][/font]");
        const int plain = font->String_Pixel_Width(L"AB",0);
        Check(font->String_Pixel_Width(red.c_str(),0) == plain+2 &&
            font->String_Pixel_Width(green.c_str(),0) == plain &&
            font->String_Pixel_Width(under.c_str(),0) == plain+2, "bitmap bold advances and zero-width tags");
        int wrappedHeight{};
        font->GetTextDimension(under.c_str(),nullptr,&wrappedHeight,plain);
        Check(wrappedHeight==2*font->field_1C, "bitmap styled wrap");
        GamePage bitmap;
        bitmap.size = page.size;
        bitmap.background.Box(0,0,800,600,0x1bef);
        scratch.Fill(0x1bef);
        font->Bounds = {};
        auto renderBitmap = [&](Surface& surface) {
            text.Print(font,&surface,red.c_str(),20,30,0,0);
            text.Print(font,&surface,green.c_str(),20,70,0,0);
            text.Print(font,&surface,under.c_str(),20,110,0,0);
            text.Print(font,&surface,mixedBitmap.c_str(),20,150,0,0);
        };
        renderBitmap(scratch);
        {
            PageCapture capture(&scratch,&bitmap.background);
            renderBitmap(scratch);
        }
        auto& ops = bitmap.background.ops;
        Check(ops.size()==19 && ops[1].kind==PageCommands::Glyph && ops[1].ink==0xa800 &&
            ops[4].ink==0xa800 && ops[5].ink==0x57ea && ops[6].ink==0x57ea &&
            ops[11].kind==PageCommands::Fill && ops[11].w==plain+2 &&
            ops[12].kind==PageCommands::Image && ops[13].ink==0xf800 && ops[14].ink==31 &&
            ops[15].kind==PageCommands::GrayGlyph && ops[15].h==24, "bitmap glyphs, decorations, gradient and icon");
        Dx11Page bitmapLayer;
        Check(bitmapLayer.Begin(device,bitmap.size),"bitmap page setup");
        Compare(device,gpu,bitmapLayer,bitmap,scratch);
        YR::Text::Configure();
        Check(!YR::Text::Enabled() && YR::Text::RichTextEnabled() &&
            font->String_Pixel_Width(compile(L"[u][b]AB[/b][/u]").c_str(),0)==plain+2,
            "no INI still supports bitmap rich text");
        std::puts("PASS GAME.FNT rich text without DirectWrite, plain metrics, wrap, colors, icons and replay");
    }
    YR::Text::Configure(&legacy);
    int tracked{}, plainDigits{}, tall{};
    Check(YR::Text::Measure(*font,L"1234",&tracked,&tall,0), "legacy font fallback");
    legacy.digitTracking=0;
    YR::Text::Configure(&legacy);
    Check(YR::Text::Measure(*font,L"1234",&plainDigits,&tall,0) && tracked == plainDigits+8,
        "legacy digit tracking counts only advances");
    auto legacyAdvance = [&](const wchar_t* line) { return font->String_Pixel_Width(line,0); };
    const int letters = legacyAdvance(L"ABC");
    Check(legacyAdvance(L"\u00a7LAB\u00a7x001FC") == letters+2 &&
        legacyAdvance(L"\u00a7nA\u00a7mB\u00a7kC\u00a7r") == letters &&
        legacyAdvance(L"\u00a7l\u00a7y09ABC") == letters, "legacy style resets and hidden codes");
    Check(legacyAdvance(L"##FF0000") == legacyAdvance(L"#")+legacyAdvance(L"FF0000") &&
        legacyAdvance(L"\u00a7\u00a7") == legacyAdvance(L"\u00a7") &&
        legacyAdvance(L"\u00a7x12") == legacyAdvance(L"\u00a7")+legacyAdvance(L"x12"), "escaped and truncated codes");
    {
        YR::Text::LayoutScope resolved(YR::Text::LayoutRole::FormattedPanel);
        Check(legacyAdvance(L"#FF0000") > 0, "compiled map panel bypasses inline color parsing");
    }
    Check(legacyAdvance(L"#FF0000") == 0, "layout key includes legacy processing mode");
    spans.Clear();
    {
        PageCapture capture(&scratch,&spans);
        text.Print(font,&scratch,L"#FF0000A\u00a7X07E0B\u00a71C",21,85,0,0);
    }
    Check(spans.ops.size()==3 && spans.ops[0].ink==0xf800 && spans.ops[1].ink==0x07e0 &&
        spans.ops[2].ink==0x0015, "legacy RGB888, RGB565 and palette inks");
    YR::Text::Close();
    Check(page.background.ops.back().kind == PageCommands::GrayGlyph, "grayscale page capture");
    {
        constexpr auto markup = L"[[[scheme=07][b]\u76ee\u6807[var=Score] [var=missing][reset]";
        constexpr auto plain = L"[\u76ee\u6807#{Score} #{missing}";
        {
            const std::wstring source=L"[jump]Az09 \u76ee\u6807[u]Q[reset]End";
            auto first=source, again=source, next=source;
            Check(YR::Text::AnimateBrief(first,0,0) && YR::Text::AnimateBrief(again,0,0) &&
                first==again, "brief jump is deterministic without gameplay RNG");
            Check(YR::Text::AnimateBrief(next,1,0) && first!=next &&
                first.find(L"[jump]")==first.npos && first.ends_with(L"[reset]End") &&
                first.find(L" \u76ee\u6807[u]")!=first.npos,
                "brief jump changes glyphs, retains scripts, decorations and reset");
            std::wstring literal=L"[[jump]Still [color=#00FF00]Plain[reset]";
            const auto original=literal;
            Check(!YR::Text::AnimateBrief(literal,0,0) && literal==original,
                "escaped jump tag never animates");
            std::wstring unknown=L"[jump]#{unknown}[reset]";
            Check(!YR::Text::AnimateBrief(unknown,0,0) && unknown==L"#{unknown}[reset]",
                "brief jump preserves unresolved external placeholders");
            std::wstring unicode=L"[jump]\u76ee\u6807 \xD83D\xDE00[reset]";
            Check(!YR::Text::AnimateBrief(unicode,9,3) &&
                unicode==L"\u76ee\u6807 \xD83D\xDE00[reset]",
                "brief jump retains unavailable script glyphs and UTF16 pairs");
        }
        {
            bool busy=false, current=true, changed=false;
            YR::Text::BriefFormat guarded;
            guarded.Add(0,L"[var=external]",[](auto name,auto& slot) { slot.external.assign(name); });
            {
                YR::Text::BriefPaintScope outer(busy);
                Check(bool(outer) && busy,"brief outer paint owns the panel");
                const bool accepted=guarded.Refresh([&](const auto&,int& value) {
                    YR::Text::BriefPaintScope nested(busy);
                    Check(!nested && busy,"brief variable callback cannot reenter panel writes");
                    value=19;
                    return true;
                },[&] { return current; },changed);
                Check(accepted && changed && guarded.slots[0].value==19,
                    "brief non-reentrant variable refresh publishes its value");
                Check(!guarded.Refresh([&](const auto&,int&) {
                    // Model disconnect/reconfiguration freeing the borrowed slot.
                    guarded.slots.clear();
                    guarded.slots.shrink_to_fit();
                    current=false;
                    return true;
                },[&] { return current; },changed) && guarded.slots.empty(),
                    "brief invalidation returns before writing a revoked slot");
            }
            Check(!busy,"brief paint ownership is released after rejection");
            int value=7, nativeReads=0;
            YR_BriefVariablesV1 revoked{sizeof(revoked),
                +[](const uint16_t*,int32_t* out) -> int32_t { *out=123; return 1; }};
            Check(!YR::Text::ReadBriefVariable(&revoked,YR_BRIEF_NATIVE_CREDITS,value,
                [&](bool,int32_t&) { ++nativeReads; return true; },[] { return false; }) &&
                value==7 && !nativeReads,"brief revoked callback cannot publish its result");
            revoked.read=+[](const uint16_t*,int32_t*) -> int32_t { return 0; };
            Check(!YR::Text::ReadBriefVariable(&revoked,YR_BRIEF_NATIVE_FRAME,value,
                [&](bool,int32_t&) { ++nativeReads; return true; },[] { return false; }) &&
                value==7 && !nativeReads,"brief revoked callback cannot enter native fallback");
        }
        YR::Text::BriefFormat external;
        {
            YR::Text::BriefFormat adapted;
            const auto source=L"[u][var=native:credits][reset]/[var=native:frame]/[var=IHCoreUnknown]";
            const auto plainSource=L"#{native:credits}/#{native:frame}/#{IHCoreUnknown}";
            adapted.Add(0,source,[](auto name,auto& slot){slot.external.assign(name);});
            YR_BriefVariablesV1 provider{sizeof(provider),
                +[](const uint16_t* key,int32_t* value) -> int32_t {
                    *value=-17;
                    return !wcscmp(reinterpret_cast<const wchar_t*>(key),YR_BRIEF_NATIVE_CREDITS) ? 1 : 0;
                }};
            const YR_BriefVariablesV1* available=&provider;
            bool scenario=true, player=true;
            int credits=91, frame=120, nativeReads=0;
            auto refresh=[&] {
                return adapted.Refresh([&](const auto& slot,int& number) {
                    return YR::Text::ReadBriefVariable(available,slot.external,number,
                        [&](bool money,int32_t& result) {
                            ++nativeReads;
                            if (!scenario || (money && !player)) return false;
                            result=money ? credits : frame;
                            return true;
                        });
                });
            };
            auto rendered=[&](bool styled) {
                size_t cursor=0;
                std::wstring line;
                adapted.Render(0,line,styled ? source : plainSource,styled,cursor);
                return line;
            };
            Check(refresh() && nativeReads==1 && rendered(false)==L"-17/120/#{IHCoreUnknown}" &&
                rendered(true)==L"[u]-17[reset]/120/#{IHCoreUnknown}","brief provider priority and native fallback in both text modes");
            available=nullptr;
            Check(refresh() && rendered(false)==L"91/120/#{IHCoreUnknown}","brief unload uses native values without borrowed callbacks");
            provider.struct_size=0;
            available=&provider;
            Check(!refresh(),"brief truncated provider falls back without calling it");
            provider.struct_size=sizeof(provider);
            provider.read=nullptr;
            Check(!refresh(),"brief missing reader uses native fallback");
            provider.read=+[](const uint16_t*,int32_t* number) -> int32_t { *number=777; return -1; };
            Check(!refresh() && rendered(false)==L"91/120/#{IHCoreUnknown}",
                "brief failed provider cannot publish a partially written value");
            credits=-3; frame=121;
            Check(refresh() && !refresh() && rendered(false)==L"-3/121/#{IHCoreUnknown}","brief live values invalidate only on change");
            player=false;
            Check(refresh() && rendered(false)==L"#{native:credits}/121/#{IHCoreUnknown}","brief missing player clears credits");
            scenario=false;
            Check(refresh() && rendered(false)==plainSource,"brief failed scenario read clears all native values");
            scenario=player=true;
            Check(refresh() && rendered(true)==L"[u]-3[reset]/121/#{IHCoreUnknown}","brief new scenario restores styles and values");
            provider.read=+[](const uint16_t*,int32_t* number) -> int32_t { *number=7; return 1; };
            Check(refresh() && rendered(false)==L"7/7/7","brief late provider overrides only after a successful read");
            available=nullptr;
            Check(refresh() && rendered(false)==L"-3/121/#{IHCoreUnknown}","brief disconnect clears third party values");
        }
        {
            constexpr auto styled=L"[u]#{bad[[br]#FF0000\u00a7r}[var=ok][reset]";
            constexpr auto plain=L"#{bad[br]#FF0000\u00a7r}#{ok}";
            YR::Text::BriefFormat opaque;
            opaque.Add(0,styled,[](auto name,auto& slot){ if (name==L"ok") slot.index=0; });
            Check(opaque.slots.size()==1 && opaque.Refresh([](const auto&,int& value){ value=5; return true; }),
                "brief literal variable contents cannot create display slots");
            for (bool rich : {false,true}) {
                size_t cursor=0;
                std::wstring line;
                opaque.Render(0,line,rich ? styled : plain,rich,cursor);
                Check(line==(rich ? L"[u]#{bad[[br]#FF0000\u00a7r}5[reset]" : L"#{bad[br]#FF0000\u00a7r}5"),
                    "brief opaque fallback preserves following variable offsets in both modes");
            }
        }
        external.Add(0,L"[var=Other]",[](auto name,auto& slot){ slot.external.assign(name); });
        auto externalText=[&] {
            size_t pos=0;
            std::wstring line;
            external.Render(0,line,L"#{Other}",false,pos);
            return line;
        };
        Check(external.Refresh([](const auto& s,int& v){ v=-17; return s.external==L"Other"; }) &&
            externalText()==L"-17" && external.Refresh([](const auto&,int&){return false;}) &&
            externalText()==L"#{Other}","brief provider disconnect restores the unresolved variable");
        YR::Text::BriefFormat brief;
        brief.Add(0,markup,[](std::wstring_view name,auto& slot) {
            if (name == L"Score") slot.index = 5;
        });
        int score = -8, color = 0x123456;
        auto read = [&](const auto& slot, int& value) {
            if (slot.index != (slot.scheme ? 7 : 5)) return false;
            value = slot.scheme ? color : score;
            return true;
        };
        auto render = [&](bool styled) {
            size_t cursor{};
            std::wstring line;
            brief.Render(0,line,styled ? markup : plain,styled,cursor);
            return line;
        };
        Check(brief.Refresh(read) && !brief.Refresh(read) &&
            render(true) == L"[[[color=#123456][b]\u76ee\u6807-8 #{missing}[reset]" &&
            render(false) == L"[\u76ee\u6807-8 #{missing}", "brief resolves styled and bitmap from one snapshot");
        score = 1000;
        color = 0xabcdef;
        Check(brief.Refresh(read) && render(false) == L"[\u76ee\u68071000 #{missing}" &&
            render(true).find(L"[color=#ABCDEF]") != std::wstring::npos, "brief value and scheme change");
        Check(brief.Refresh([](const auto&,int&) { return false; }) && render(false) == plain,
            "brief drops stale variables");
        brief.Add(1,L"[scheme=07][var=Score]/[var=Score]",[](auto,auto& slot){ slot.index=5; });
        Check(brief.Refresh(read), "bind additional brief row");
        for (bool styled : {false,true}) {
            size_t cursor{};
            std::wstring line;
            brief.Render(0,line,styled ? markup : plain,styled,cursor);
            brief.Render(1,line,styled ? L"[scheme=07][var=Score]/[var=Score]" : L"#{Score}/#{Score}",styled,cursor);
            Check(line == (styled ? L"[color=#ABCDEF]1000/1000" : L"1000/1000"),
                "preserve mixed-row offsets across repeated variables");
        }
    }
    Check(!PageCapture::current && page.background.runs.size() < page.background.ops.size(), "batch letters");
    DSurface map(7, 3, true);
    map.Fill(0x55a7);
    map.Put_Pixel({3, 1}, 0xffff);
    const Rect image(506, 401, 211, 137);
    original.Blit_From(image, map, map.Get_Rect(), false, false);
    Check(Page_Bitmap(page.background, image, map), "preview");
    Compare(device, gpu, layer, page, original);
    static_assert(LoadingBarShape(456,25,1) && !LoadingBarShape(456,25,2) &&
        !LoadingBarShape(455,25,1) && !LoadingBarShape(456,26,1));
    static_assert(LoadingBarWidth(456,-0.1)==0 && LoadingBarWidth(456,0.5)==228 &&
        LoadingBarWidth(456,1.3)==456);
    for (int pct : {0, 1, 33, 50, 99, 100, 12}) {
        page.overlay.Clear();
        scratch.Blit_From(original);
        Rect bounds = progress->GetFrameBounds(0);
        const Rect border(40, 320, bounds.Width + 6, bounds.Height + 6);
        scratch.Draw_Rect(border, 0xbdef);
        Page_Box(page.overlay, border, 0xbdef, PageCommands::Outline);
        Rect clip(43, 323, LoadingBarWidth(bounds.Width,pct/100.0), bounds.Height);
        Check(clip.Width == bounds.Width * pct / 100, "progress selects native SHP width");
        Draw_Shape(scratch, drawer, (ShapeSet*)progress, 0, {0, 0}, clip, SHAPE_WIN_REL);
        Check(Page_Shape(page.overlay, drawer, progress, clip.Top_Left(), clip), "clipped bar");
        Compare(device, gpu, layer, page, scratch);
    }
    layer = {};
    Check(!layer.View() && layer.Begin(device, page.size), "restore device objects");
    Compare(device, gpu, layer, page, scratch);
    layer.Reset_Page();
    Check(!layer.View() && !layer.Render(device, gpu, page), "close");
    std::puts("PASS loading artwork, GAME.FNT, dim, preview, progress, fallback and device resources");

    auto logo = Load("GLSLMD.SHP");
    auto* gls = reinterpret_cast<SHPStruct*>(logo.data());
    const Point2D position((800 - gls->Get_Width()) / 2, (600 - gls->Get_Height()) / 2);
    GamePage splash;
    splash.type = PageType::Startup;
    splash.size = page.size;
    Check(layer.Begin(device, splash.size), "startup page");
    original.Fill(0);
    Draw_Shape(original, drawer, (ShapeSet*)gls, 0, position, screen);
    print(original);
    Page_Box(splash.background, screen, 0);
    Check(Page_Shape(splash.background, drawer, gls, position, screen), "startup art");
    {
        PageCapture capture(&scratch, &splash.background);
        print(scratch);
    }
    Compare(device, gpu, layer, splash, original);
    layer.Reset_Page();
    std::puts("PASS GLSLMD.SHP centered startup page and text");

    GamePage credits;
    credits.type = PageType::Credits;
    credits.size = {257, 117};
    DSurface lines(257, 117, true), visible(257, 117, true);
    Check(layer.Begin(device, credits.size), "credits resource");
    for (int tick = 0; tick < 38; ++tick) {
        const bool fresh = tick == 0 || tick == 24;
        if (tick == 24) {
            layer = {};
            Check(layer.Begin(device, credits.size), "restore credits");
        }
        credits.Begin_Credits(fresh);
        lines.Fill(0);
        auto draw = [&](Surface& output) {
            LTRBStruct bounds{7, 98 - tick * 2, 220, 116};
            OwnerDraw::DrawWideText(&output, L"Studio Team", &bounds, BitFont::Instance, 0x80ffff, 1, 0, 0, 0, 0);
            LTRBStruct top{7, 32 - tick * 2, 220, 116};
            OwnerDraw::DrawWideText(&output, L"Lead", &top, BitFont::Instance, 0x80ffff, 2, 0, 0, 0, 0);
        };
        draw(lines);
        {
            PageCapture capture(&visible, &credits.background);
            draw(visible);
        }
        credits.Fade_Credits();
        for (int y = 0; y < 32; ++y) {
            Rect top(0, y, 257, 1), bottom(0, 116 - y, 257, 1);
            ODFillRectTrans(&top, &lines, 0, (std::min)(255, 256 - y * 8));
            ODFillRectTrans(&bottom, &lines, 0, (std::min)(255, 256 - y * 8));
        }
        if (fresh) visible.Blit_From(lines);
        else {
            Rect top(0, 0, 257, 34), bottom(0, 83, 257, 34);
            visible.Blit_From(top, lines, top);
            visible.Blit_From(Rect(0, 32, 257, 51), visible, Rect(0, 34, 257, 51));
            visible.Blit_From(bottom, lines, bottom);
        }
        Compare(device, gpu, layer, credits, visible);
    }
    std::puts("PASS credits scroll, two 32-row fades, band seams and restart");
}
} // namespace

int main(int argc, char** argv)
{
    Check(argc == 2 || argc == 3,"driver [MIX directory]; omit MIX for isolated RGB888 page check");
    YR::Simd::Initialize("Auto");
    const bool hardware = std::strcmp(argv[1], "hardware") == 0;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    const auto hr = D3D11CreateDevice(nullptr, hardware ? D3D_DRIVER_TYPE_HARDWARE : D3D_DRIVER_TYPE_WARP,
        nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,device.GetAddressOf(),nullptr,context.GetAddressOf());
    if (hardware && FAILED(hr)) return 77;
    Check(SUCCEEDED(hr), "device");
    if (argc == 2) return PageProbe888::CheckPages(*device.Get(),*context.Get()) ? 0 : 1;
    Check(PageProbe888::CheckPages(*device.Get(),*context.Get()),"isolated RGB888 page check");
    Test(*device.Get(), *context.Get(), argv[2]);
}
