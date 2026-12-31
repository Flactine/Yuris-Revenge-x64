// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "_command.h"
#include "_keyboar.h"
#include "command.h"
#include "ccfile.h"
#include "ccini.h"
#include "globals.h"
#include "init.h"
#include "keyboard.h"
#include "mixfile.h"
#include "msgbox.h"
#include "ownrdraw.h"
#include "ramfile.h"
#include "rawfile.h"
#include "vector.h"
#include "ares_csf.h"
#include "dialog_data.h"
#include "hotkey_dialog.h"
#include "hotkey_editor.h"
#include "hotkey_ids.h"
#include "hotkey_settings.h"
#include "file_names.h"
#include "spawn.h"
#include "extensions/sw_sidebar.h"
#include "../../src/resources/resource_ids.h"
#include <commctrl.h>
#include <cwctype>
#include <map>
#include <limits>
#include <unordered_set>

int __fastcall Key_To_Hotkey(unsigned short);
extern bool GameActive;
namespace UI { void __fastcall GetKeyboardKeyString(unsigned short,wchar_t*); }
namespace YR::Input {
namespace {
constexpr int Categories=IDC_KEY_CATEGORY,Commands=IDC_KEY_COMMANDS,Description=IDC_KEY_DESCRIPTION,
    Capture=IDC_KEY_HOTKEY,ResetAll=IDC_KEY_RESET_ALL,Current=IDC_KEY_CURRENT_SHORTCUT;
const wchar_t* Text(const char* id,const wchar_t* english,const wchar_t* chinese) {
    return AresCSF::CommandText(id,english,chinese);
}
void SetText(HWND window,int id,const std::wstring& value) {
    SendMessageW(GetDlgItem(window,id),WM_USER+178,0,reinterpret_cast<LPARAM>(value.c_str()));
}
std::wstring KeyLabel(int key) {
    if (!key) return Text("TXT_HK_UNBOUND",L"Unbound",L"未绑定");
    wchar_t text[128]{};
    if (key & 0xff) UI::GetKeyboardKeyString(static_cast<unsigned short>(Key_To_Hotkey(key)),text);
    else {
        if (key & WWKEY_CTRL_BIT) wcscat_s(text,L"Ctrl + ");
        if (key & WWKEY_SHIFT_BIT) wcscat_s(text,L"Shift + ");
        if (key & WWKEY_ALT_BIT) wcscat_s(text,L"Alt + ");
        const size_t size=wcslen(text);
        if (size>=3) text[size-3]=0;
    }
    return text;
}
std::wstring Wide(const char* text) {
    std::wstring result;
    if (text) while (*text) result+=wchar_t(static_cast<unsigned char>(*text++));
    return result;
}
bool ReadDefaults(CCINIClass& ini) {
    void* cached=nullptr;
    MixFileClass* archive=nullptr;
    int size=0;
    const char* name=YR::Files::Keyboard();
    if (!MixFileClass::Offset(name,&cached,&archive,nullptr,&size)) {
        const auto* md=YR::Bootstrap::Specs[YR_NAME_KEYBOARD].original;
        if (!YR::Files::startup.fallback || !_stricmp(name,md) ||
            !MixFileClass::Offset(md,&cached,&archive,nullptr,&size)) return false;
        name=md;
    }
    if (!archive || size<=0 || size>4*1024*1024) return false;
    std::vector<char> bytes;
    if (!cached) {
        bytes.resize(size);
        if (archive->Read_Member(name,bytes.data(),size)!=size) return false;
        cached=bytes.data();
    }
    RAMFileClass file(cached,size);
    return ini.Load(file,false) && ini.Entry_Count("Hotkey")>0;
}
}
bool Save_Hotkey_Config(const HotkeyDraft<CommandClass>& model) {
    CCINIClass ini;
    RawFileClass previous(YR::Files::Keyboard());
    if (previous.Is_Available() && !ini.Load(previous,false)) return false;
    previous.Close();
    for (const auto& row : model.rows) ini.Put_Int("Hotkey",row.command->Get_Unique_Name(),row.key);
    char temporary[MAX_PATH]{};
    if (!GetTempFileNameA(".","YRK",0,temporary)) return false;
    RawFileClass file(temporary);
    const bool written=ini.Save(file,false)>0;
    file.Close();
    const bool moved=written && MoveFileExA(temporary,YR::Files::Keyboard(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
    if (!moved) DeleteFileA(temporary);
    return moved;
}
namespace {
struct Editor {
    HWND window{};
    HotkeyDraft<CommandClass> model;
    std::vector<std::wstring> categories;
    std::vector<HotkeyDraft<CommandClass>::Result> visible;
    int result=-1,keyColumn=0;
    size_t selected=std::numeric_limits<size_t>::max();
    bool ready=false,refreshing=false,capturing=false,pinyin=false,defaults=false,composing=false;
    int pendingModifiers=0;
    void Build() {
        CCINIClass stock;
        defaults=ReadDefaults(stock);
        PinyinConverter converter;
        pinyin=converter.Available();
        model.rows.reserve(AllCommands.Count());
        std::map<std::wstring,bool> groups;
        size_t fpsRow=std::numeric_limits<size_t>::max();
        bool graveClaimed=false;
        for (int i=0;i<AllCommands.Count();++i) {
            const auto* command=AllCommands[i];
            HotkeyDraft<CommandClass>::Row row;
            row.command=command;
            row.id=Wide(command->Get_Unique_Name());
            const auto* name=command->Get_Display_Name();
            const auto* category=command->Get_Category();
            const auto* description=command->Get_Description();
            row.name=name ? name : row.id;
            row.category=category && *category ? category : Text("TXT_HK_OTHER",L"Other",L"其他");
            row.description=description ? description : L"";
            row.key=row.saved=HotkeyCommands.Key(command);
            row.defaultKey=stock.Get_Int("Hotkey",command->Get_Unique_Name(),Default_Hotkey(command));
            if (row.id==L"FPSCounter") fpsRow=model.rows.size();
            else if (row.defaultKey==KN_GRAVE) graveClaimed=true;
            row.label=KeyLabel(row.key);
            row.search.Set_Name(row.name,row.id,converter);
            row.search.Set_Key(row.label);
            groups.emplace(row.category,true);
            model.rows.push_back(std::move(row));
        }
        if (graveClaimed && fpsRow<model.rows.size() && !stock.Is_Present("Hotkey","FPSCounter")) model.rows[fpsRow].defaultKey=0;
        std::sort(model.rows.begin(),model.rows.end(),[](const auto& a,const auto& b) {
            const auto& left=a.search.pinyin.full.empty() ? a.search.name : a.search.pinyin.full;
            const auto& right=b.search.pinyin.full.empty() ? b.search.name : b.search.pinyin.full;
            return left!=right ? left<right : a.id<b.id;
        });
        categories.emplace_back();
        for (const auto& [name,unused] : groups) categories.push_back(name);
        model.Rebuild();
    }
    bool HasSelection() const { return selected<model.rows.size(); }
    void EnableEdits() {
        EnableWindow(GetDlgItem(window,Capture),HasSelection());
        EnableWindow(GetDlgItem(window,IDC_HK_CLEAR),HasSelection() && model.rows[selected].key!=0);
        EnableWindow(GetDlgItem(window,IDC_HK_RESET_ONE),HasSelection() && defaults);
        EnableWindow(GetDlgItem(window,ResetAll),defaults);
        EnableWindow(GetDlgItem(window,IDC_HK_APPLY),model.changed && !capturing);
    }
    void Details() {
        if (!HasSelection()) {
            for (int id : {IDC_HK_TITLE,Description,Current,IDC_HK_DEFAULT,IDC_HK_HINT}) SetText(window,id,L"");
            EnableEdits();
            return;
        }
        const auto& row=model.rows[selected];
        SetText(window,IDC_HK_TITLE,row.name+L"  ("+row.id+L")");
        SetText(window,Description,row.description);
        SetText(window,Current,std::wstring(Text("TXT_HK_CURRENT",L"Current: ",L"当前："))+row.label);
        SetText(window,IDC_HK_DEFAULT,std::wstring(Text("TXT_HK_DEFAULT",L"Default: ",L"默认："))+
            (defaults ? KeyLabel(row.defaultKey) : Text("TXT_HK_NO_DEFAULT",L"Unavailable",L"不可用")));
        std::wstring sharing;
        if (const auto group=model.bindings.At(row.key); group && group->size()>1) {
            sharing=Text("TXT_HK_SHARING",L"Shared with: ",L"同时触发：");
            size_t shown=0;
            for (const auto* command : *group) {
                if (command==row.command) continue;
                if (shown++) sharing+=L" / ";
                const auto* name=command->Get_Display_Name();
                sharing+=name ? name : L"?";
                if (sharing.size()>200) { sharing+=L"..."; break; }
            }
        }
        SetText(window,IDC_HK_HINT,sharing);
        EnableEdits();
    }
    void Refresh() {
        if (!ready || refreshing) return;
        refreshing=true;
        wchar_t input[160]{};
        SendMessageW(GetDlgItem(window,IDC_HK_SEARCH),WM_USER+179,std::size(input),reinterpret_cast<LPARAM>(input));
        std::vector<SearchTerm> terms;
        const std::wstring_view query(input);
        size_t at=0;
        while (at<query.size() && terms.size()<16) {
            while (at<query.size() && iswspace(query[at])) ++at;
            const size_t start=at;
            while (at<query.size() && !iswspace(query[at])) ++at;
            if (at>start) {
                SearchTerm term(query.substr(start,at-start));
                if (!term.text.empty()) terms.push_back(std::move(term));
            }
        }
        const auto category=SendMessageW(GetDlgItem(window,Categories),LB_GETCURSEL,0,0);
        const auto name=category>=0 && size_t(category)<categories.size() ? std::wstring_view(categories[category]) : std::wstring_view{};
        const bool changed=SendMessageW(GetDlgItem(window,IDC_HK_CHANGED),BM_GETCHECK,0,0)==BST_CHECKED;
        const bool shared=SendMessageW(GetDlgItem(window,IDC_HK_SHARED),BM_GETCHECK,0,0)==BST_CHECKED;
        visible=model.Filter(terms,name,changed,shared);
        HWND list=GetDlgItem(window,Commands);
        SendMessageW(list,WM_SETREDRAW,FALSE,0);
        SendMessageW(list,LB_RESETCONTENT,0,0);
        int newSelection=-1;
        for (const auto& match : visible) {
            const auto& row=model.rows[match.row];
            const std::wstring label=(row.key!=row.saved ? L"* " : L"")+row.name;
            const int index=int(SendMessageW(list,WM_USER+205,0,reinterpret_cast<LPARAM>(label.c_str())));
            if (index<0) continue;
            SendMessageW(list,LB_SETITEMDATA,index,LPARAM(match.row));
            OwnerDraw::CellData cell;
            cell.type=OwnerDraw::CellData::TEXT;
            std::wstring key=row.label;
            if (const auto group=model.bindings.At(row.key); group && group->size()>1) key+=L"  x"+std::to_wstring(group->size());
            cell.string=key.c_str();
            cell.hint=key.c_str();
            SendMessageW(list,OD_SETCELL,MAKEWPARAM(keyColumn,index),reinterpret_cast<LPARAM>(&cell));
            if (match.row==selected) newSelection=index;
        }
        if (newSelection<0 && !visible.empty()) { newSelection=0; selected=visible.front().row; }
        if (visible.empty()) selected=std::numeric_limits<size_t>::max();
        SendMessageW(list,LB_SETCURSEL,newSelection,0);
        SendMessageW(list,WM_SETREDRAW,TRUE,0);
        InvalidateRect(list,nullptr,FALSE);
        wchar_t status[256]{};
        _snwprintf_s(status,_TRUNCATE,Text("TXT_HK_STATUS",L"Showing %zu / %zu commands. Unsaved: %zu. Shared keys execute all bound commands.",
            L"显示 %zu / %zu 项，未保存 %zu 项。同键命令按固定顺序触发。"),visible.size(),model.rows.size(),model.changed);
        SetText(window,IDC_HK_STATUS,status);
        refreshing=false;
        Details();
    }
    void CancelCapture() {
        capturing=false;
        pendingModifiers=0;
        SetText(window,Capture,Text("TXT_HK_CHANGE",L"Change binding",L"更改绑定"));
        EnableEdits();
    }
    void BeginCapture() {
        if (!HasSelection()) return;
        capturing=true;
        pendingModifiers=0;
        SetText(window,Capture,Text("TXT_HK_RECORD",L"Press keys... Esc cancels",L"请按键… Esc 取消"));
        SetFocus(GetDlgItem(window,Capture));
        EnableEdits();
    }
    void Assign(int key) {
        if (!HasSelection()) return;
        const auto* command=model.rows[selected].command;
        if (!(key & 0xff) && command!=Attack_Move_Modifier()) {
            SetText(window,Capture,Text("TXT_HK_NEED_KEY",L"Press a non-modifier key",L"请再按一个普通按键"));
            return;
        }
        if (key && command->PreventCombinationOverride(key) && (key & (WWKEY_SHIFT_BIT|WWKEY_CTRL_BIT|WWKEY_ALT_BIT))) {
            SetText(window,IDC_HK_HINT,Text("TXT_HK_MODIFIER_RESERVED",L"This command uses modifiers internally. Choose an unmodified key.",L"此命令内部使用修饰键，请选择不带修饰键的按键。"));
            return;
        }
        if (key && (key & 0xff)) {
            const auto match=model.bindings.Resolve(key,key & 0xff);
            if (match.protectedOnly) {
                SetText(window,IDC_HK_HINT,Text("TXT_HK_COMBO_RESERVED",L"The plain key reserves modifiers. Rebind that command first.",L"此普通按键的命令保留了修饰键，请先更改该命令的绑定。"));
                return;
            }
        }
        model.Set_Key(selected,key,KeyLabel(key));
        CancelCapture();
        Refresh();
    }
    bool Apply() {
        CancelCapture();
        if (!model.changed) return true;
        auto prepared=model.bindings;
        if (!Save_Hotkey_Config(model)) {
            SetText(window,IDC_HK_STATUS,Text("TXT_HK_SAVE_ERROR",L"Save failed. No live bindings were changed; your draft is retained.",L"保存失败，当前生效的绑定未改动；编辑内容仍保留在此页面。"));
            return false;
        }
        HotkeyCommands.Swap(prepared);
        GameExtensions::SWBar::ClearHotkeys();
        for (const auto& row : model.rows) {
            Mark_Configured_Hotkey(row.command);
            GameExtensions::SWBar::BindingChanged(row.command,row.key);
        }
        model.Accept();
        Refresh();
        return true;
    }
    void RequestClose() {
        CancelCapture();
        if (Confirm_Hotkey_Exit(model.changed!=0,[&] {
            return WWMessageBox().Process(Text("TXT_HK_EXIT_ASK",L"You have unsaved hotkey changes. Save them, discard them, or keep editing?",
                L"快捷键有未保存的改动。要保存、放弃改动，还是返回快捷键页面继续修改？"),
                Text("TXT_HK_SAVE_EXIT",L"Save and return",L"保存并返回"),
                Text("TXT_HK_KEEP_EDITING",L"Keep editing",L"继续修改"),
                Text("TXT_HK_DISCARD",L"Discard",L"放弃改动"));
        },[&] { return Apply(); })) result=2;
    }
    void Initialize(HWND handle);
};
int Modifiers() {
    return ((GetKeyState(VK_CONTROL)&0x8000) ? WWKEY_CTRL_BIT : 0) |
        ((GetKeyState(VK_SHIFT)&0x8000) ? WWKEY_SHIFT_BIT : 0) |
        ((GetKeyState(VK_MENU)&0x8000) ? WWKEY_ALT_BIT : 0);
}
LRESULT CALLBACK ChildProc(HWND child,UINT message,WPARAM wparam,LPARAM lparam,UINT_PTR,DWORD_PTR reference) {
    auto& editor=*reinterpret_cast<Editor*>(reference);
    if (message==WM_NCDESTROY) { RemoveWindowSubclass(child,ChildProc,1); return DefSubclassProc(child,message,wparam,lparam); }
    if (GetDlgCtrlID(child)==IDC_HK_SEARCH) {
        if (message==WM_IME_STARTCOMPOSITION) editor.composing=true;
        if (message==WM_IME_ENDCOMPOSITION || message==WM_KILLFOCUS) editor.composing=false;
        if (message==WM_GETDLGCODE && (wparam==VK_RETURN || (editor.composing && wparam==VK_ESCAPE)))
            return DefSubclassProc(child,message,wparam,lparam)|DLGC_WANTALLKEYS;
        if (message==WM_KEYDOWN && wparam==VK_RETURN && !editor.composing) {
            SetFocus(GetDlgItem(editor.window,Commands)); return 0;
        }
    }
    if (editor.capturing && GetDlgCtrlID(child)==Capture) {
        if (message==WM_GETDLGCODE) return DLGC_WANTALLKEYS|DLGC_WANTCHARS;
        if (message==WM_KILLFOCUS) editor.CancelCapture();
        if (message==WM_KEYDOWN || message==WM_SYSKEYDOWN) {
            if (wparam==VK_ESCAPE) { editor.CancelCapture(); return 0; }
            if (wparam==VK_LWIN || wparam==VK_RWIN) return 0;
            const bool modifier=wparam==VK_SHIFT || wparam==VK_CONTROL || wparam==VK_MENU;
            editor.pendingModifiers|=Modifiers();
            if (modifier) SetText(editor.window,Capture,KeyLabel(editor.pendingModifiers));
            else if (wparam>0 && wparam<256) editor.Assign(int(wparam)|Modifiers());
            return 0;
        }
        if (message==WM_KEYUP || message==WM_SYSKEYUP) {
            if (editor.pendingModifiers && editor.HasSelection() && editor.model.rows[editor.selected].command==Attack_Move_Modifier()) editor.Assign(editor.pendingModifiers);
            return 0;
        }
        if (message==WM_CHAR || message==WM_SYSCHAR) return 0;
    }
    if ((message==WM_KEYDOWN || message==WM_SYSKEYDOWN) && wparam=='F' && (GetKeyState(VK_CONTROL)&0x8000)) {
        const auto search=GetDlgItem(editor.window,IDC_HK_SEARCH);
        SetFocus(search); SendMessageW(search,EM_SETSEL,0,-1); return 0;
    }
    if (message==WM_KEYDOWN && wparam==VK_RETURN && GetDlgCtrlID(child)==Commands) { editor.BeginCapture(); return 0; }
    return DefSubclassProc(child,message,wparam,lparam);
}
void Editor::Initialize(HWND handle) {
    window=handle;
    SetText(window,IDC_HK_SEARCH_LABEL,Text("TXT_HK_SEARCH",L"Search names, pinyin, initials or keys (Ctrl+F)",L"搜索名称、拼音、首字母或按键（Ctrl+F）"));
    SetText(window,IDC_HK_CATEGORY_LABEL,Text("TXT_HK_CATEGORIES",L"Categories",L"分类"));
    SetText(window,IDC_HK_COMMAND_LABEL,Text("TXT_HK_COMMANDS",L"Command",L"命令"));
    SetText(window,IDC_HK_KEY_LABEL,Text("TXT_HK_KEYS",L"Key",L"快捷键"));
    SetText(window,IDC_HK_SEARCH_CLEAR,Text("TXT_HK_CLEAR_SEARCH",L"Clear search",L"清空搜索"));
    SetText(window,IDC_HK_CHANGED,Text("TXT_HK_CHANGED_ONLY",L"Modified only",L"仅已修改"));
    SetText(window,IDC_HK_SHARED,Text("TXT_HK_SHARED_ONLY",L"Shared keys only",L"仅同键共用"));
    SetText(window,IDC_HK_CLEAR,Text("TXT_HK_UNBIND",L"Unbind",L"清除绑定"));
    SetText(window,IDC_HK_RESET_ONE,Text("TXT_HK_RESET_ONE",L"Reset selected",L"此项默认"));
    SetText(window,ResetAll,Text("TXT_HK_RESET_ALL",L"Reset all",L"全部默认"));
    SetText(window,IDC_HK_APPLY,Text("TXT_HK_APPLY",L"Apply",L"应用"));
    SetText(window,IDOK,Text("TXT_HK_OK",L"OK",L"确定"));
    SetText(window,IDC_HK_BACK,Text("TXT_HK_BACK",L"Back",L"返回"));
    CancelCapture();
    const auto category=GetDlgItem(window,Categories);
    SendMessageW(category,WM_USER+205,0,reinterpret_cast<LPARAM>(Text("TXT_HK_ALL",L"All commands",L"所有快捷键")));
    for (size_t i=1;i<categories.size();++i) SendMessageW(category,WM_USER+205,0,reinterpret_cast<LPARAM>(categories[i].c_str()));
    SendMessageW(category,LB_SETCURSEL,0,0);
    const auto list=GetDlgItem(window,Commands);
    RECT rect{}; GetClientRect(list,&rect);
    keyColumn=(rect.right-rect.left)*2/3;
    SendMessageW(list,OD_ADDCOLUMN,keyColumn-8,0);
    SendMessageW(list,OD_ADDCOLUMN,0,keyColumn);
    SendMessageW(GetDlgItem(window,IDC_HK_SEARCH),EM_LIMITTEXT,128,0);
    for (int id : {IDC_HK_SEARCH,Categories,Commands,Capture,IDC_HK_SEARCH_CLEAR,IDC_HK_CHANGED,IDC_HK_SHARED,
            IDC_HK_CLEAR,IDC_HK_RESET_ONE,ResetAll,IDC_HK_APPLY,IDOK,IDC_HK_BACK})
        SetWindowSubclass(GetDlgItem(window,id),ChildProc,1,reinterpret_cast<DWORD_PTR>(this));
    ready=true;
    Refresh();
    if (!pinyin) SetText(window,IDC_HK_STATUS,Text("TXT_HK_NO_ICU",L"System ICU unavailable. Search by name, English ID or key remains available.",L"系统 ICU 不可用：仍可按中文名称、英文命令名和按键搜索。"));
}
INT_PTR CALLBACK Procedure(HWND window,UINT message,WPARAM wparam,LPARAM lparam) {
    auto* editor=DialogData::Context<Editor>(window);
    if (message==WM_CLOSE) { SendMessageW(window,WM_COMMAND,IDC_HK_BACK,0); return TRUE; }
    if (editor && editor->ready && message==WM_COMMAND) {
        const int id=LOWORD(wparam),event=HIWORD(wparam);
        switch (id) {
        case IDC_HK_BACK: editor->RequestClose(); return TRUE;
        case IDCANCEL:
            if (editor->capturing) editor->CancelCapture(); else editor->RequestClose();
            return TRUE;
        case IDOK: if (editor->Apply()) editor->result=1; return TRUE;
        case IDC_HK_APPLY: editor->Apply(); return TRUE;
        case IDC_HK_SEARCH:
            if (event==EN_CHANGE) { SendMessageW(GetDlgItem(window,Categories),LB_SETCURSEL,0,0); editor->Refresh(); }
            return TRUE;
        case IDC_HK_SEARCH_CLEAR: SetText(window,IDC_HK_SEARCH,L""); editor->Refresh(); SetFocus(GetDlgItem(window,IDC_HK_SEARCH)); return TRUE;
        case Categories: if (event==LBN_SELCHANGE) editor->Refresh(); return TRUE;
        case IDC_HK_CHANGED: case IDC_HK_SHARED: editor->Refresh(); return TRUE;
        case Commands:
            if (event==LBN_SELCHANGE && !editor->refreshing) {
                const auto list=GetDlgItem(window,Commands);
                const auto index=SendMessageW(list,LB_GETCURSEL,0,0);
                editor->selected=index<0 ? std::numeric_limits<size_t>::max() : size_t(SendMessageW(list,LB_GETITEMDATA,index,0));
                editor->Details();
            } else if (event==LBN_DBLCLK) editor->BeginCapture();
            return TRUE;
        case Capture: if (editor->capturing) editor->CancelCapture(); else editor->BeginCapture(); return TRUE;
        case IDC_HK_CLEAR:
            if (editor->HasSelection()) { editor->model.Set_Key(editor->selected,0,KeyLabel(0)); editor->Refresh(); }
            return TRUE;
        case IDC_HK_RESET_ONE:
            if (editor->HasSelection() && editor->defaults) {
                const int key=editor->model.rows[editor->selected].defaultKey;
                editor->model.Set_Key(editor->selected,key,KeyLabel(key)); editor->Refresh();
            }
            return TRUE;
        case ResetAll:
            if (editor->defaults && WWMessageBox().Process(Text("TXT_HK_RESET_ASK",L"Reset every command to the defaults supplied by this MOD? Changes are not saved until Apply or OK.",
                L"恢复此 MOD 提供的全部默认快捷键？点击应用或确定后才会保存。"),Text("TXT_HK_YES",L"Reset",L"恢复默认"),Text("TXT_HK_CANCEL",L"Cancel",L"取消"),nullptr)==0) {
                for (auto& row : editor->model.rows) { row.key=row.defaultKey; row.label=KeyLabel(row.key); row.search.Set_Key(row.label); }
                editor->model.Rebuild(); editor->Refresh();
            }
            return TRUE;
        }
    }
    const auto standard=UI::StandardDialogProc(window,message,wparam,lparam);
    if (standard) return standard;
    if (editor && message==OD_SUBCLASSED && !editor->ready) { editor->Initialize(window); return FALSE; }
    return FALSE;
}
}
bool Show_Hotkey_Dialog() {
    Editor editor;
    editor.Build();
    HWND window=UI::BeginDialogWithContext(163,Procedure,0,&editor);
    if (!window) return false;
    OwnerDraw::Display_Dialog(window);
    while (editor.result<0) {
        if (UI::Updated()) editor.result=2;
        if (!GameActive) Title_Screen_Restore();
    }
    UI::EndDialog(window);
    return true;
}
}
