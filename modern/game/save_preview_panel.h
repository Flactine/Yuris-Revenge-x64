// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/save_preview.h"
#include "game/spawn_save.h"
#include "unicode_text.h"

namespace SavePreview {
// Owner-popup lifetime follows a single native dialog. Only a selection
// change reads a file. Paint and move messages reuse the decoded image.
class Panel {
    static constexpr auto key=L"YR.SavePreview";
    HWND owner{},window{};
    Image selected;
    bool saving{};
    int last=-2;
    static void Draw(HDC dc,const Image* image,RECT box) {
        FillRect(dc,&box,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        if (!image || !image->pixels) {
            SetBkMode(dc,TRANSPARENT);
            SetTextColor(dc,RGB(160,160,160));
            DrawTextW(dc,L"\u2014",1,&box,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            return;
        }
        const auto& hd=image->header;
        const int w=hd.info.biWidth,h=-hd.info.biHeight;
        const int bw=box.right-box.left,bh=box.bottom-box.top;
        const int dw=std::min(bw,bh*w/h),dh=std::min(bh,bw*h/w);
        StretchDIBits(dc,box.left+(bw-dw)/2,box.top+(bh-dh)/2,dw,dh,0,0,w,h,image->pixels.get(),
            reinterpret_cast<const BITMAPINFO*>(&hd.info),DIB_RGB_COLORS,SRCCOPY);
    }
    static LRESULT CALLBACK Proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
        if (msg==WM_NCHITTEST) return HTTRANSPARENT;
        if (msg==WM_NCCREATE) SetWindowLongPtrW(hwnd,GWLP_USERDATA,
            reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
        if (msg==WM_PAINT) {
            auto* p=reinterpret_cast<Panel*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
            PAINTSTRUCT ps{};
            auto dc=BeginPaint(hwnd,&ps);
            RECT box{};
            GetClientRect(hwnd,&box);
            if (p && p->saving) {
                Draw(dc,menu,{0,0,box.right,box.bottom/2});
                box.top=box.bottom/2;
            }
            Draw(dc,p ? &p->selected : nullptr,box);
            EndPaint(hwnd,&ps);
            return 0;
        }
        return DefWindowProcW(hwnd,msg,wp,lp);
    }
    void Place() {
        RECT r{},screen{};
        if (!window || !GetWindowRect(owner,&r) || !GetClientRect(MainWindow,&screen)) return;
        MapWindowPoints(MainWindow,nullptr,reinterpret_cast<POINT*>(&screen),2);
        const int room=std::max(screen.right-r.right,r.left-screen.left)-6;
        const int w=std::min(config.preview,room);
        const int h=std::min(int(screen.bottom-screen.top),w*3/4*(saving?2:1));
        if (w<64 || h<48) { ShowWindow(window,SW_HIDE); return; }
        const int x=screen.right-r.right>=w+6 ? r.right+6 : r.left-w-6;
        SetWindowPos(window,HWND_TOP,x,std::clamp(r.top,screen.top,screen.bottom-h),w,h,SWP_NOACTIVATE|SWP_SHOWWINDOW);
    }
public:
    void Open(HWND dialog,bool save) {
        if (!config.enabled) return;
        WNDCLASSW wc{};
        wc.hInstance=GetModuleHandleW(nullptr);
        wc.lpszClassName=key;
        wc.lpfnWndProc=Proc;
        if (!RegisterClassW(&wc) && GetLastError()!=ERROR_CLASS_ALREADY_EXISTS) return;
        saving=save;
        owner=dialog;
        window=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,key,L"",WS_POPUP|WS_DISABLED,0,0,0,0,
            owner,nullptr,wc.hInstance,this);
        if (window) { SetPropW(owner,key,this); Place(); }
    }
    static void Moved(HWND dialog) {
        if (auto* panel=static_cast<Panel*>(GetPropW(dialog,key))) panel->Place();
    }
    static Panel* Active(HWND dialog,int row) {
        auto* panel=static_cast<Panel*>(GetPropW(dialog,key));
        if (!panel || panel->last==row) return nullptr;
        panel->last=row;
        return panel;
    }
    void Select(const char* leaf) noexcept {
        selected={};
        try {
            if (leaf && *leaf) selected=Read(YR::Unicode::Wide(YR::Spawn::SavePath(leaf)));
        } catch (...) {}
        InvalidateRect(window,nullptr,FALSE);
    }
    void Close() {
        if (!window) return;
        RemovePropW(owner,key);
        DestroyWindow(window);
        window=nullptr;
    }
    ~Panel() { Close(); }
};
}
