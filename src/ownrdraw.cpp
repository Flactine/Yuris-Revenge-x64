// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_slot_colors.h"
#include "game/pause_footer.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game_exit.h"
#include "game/yrpp_b2_input.inc"
#endif
#if defined(YR_X64_DX11)
#include "display/game_display.h"
#include "display/game_menu.h"
#include "display/native_cursor.h"
#include "display/menu_paint.h"
#include "game/gpu_page_art.h"
#include "game/vector_font.h"
#include "game/gpu_pause_art.h"
#include "convert.h"
#include "resource_ids.h"
#endif
#include "misc.h"
#include "ownrdraw.h"
#include "draw.h"
#include "movies.h"
#include "shapeset.h"
#if defined(YR_X64_DX11)
#include "game/menu_shapes.h"
#include "game/menu_transition.h"
#include "game/menu_blit.h"
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "dialog_data.h"
#include "game/ares_ui.h"
#include "game/ares_ui_colors.h"
#include "game/hotkey_ids.h"
const AresUI::CampaignIcon* Campaign_Icon(HWND window, int id);
#include "dialog_paint_budget.h"
#include "display/trackbar_layout.h"
#include "window_data.h"

void Trace_Startup(char const *stage, HRESULT result);
#endif

class SHPStruct;

extern DynamicVectorClass<char const *> Movies;
void __cdecl FUN_004068E0(char const *, ...);

namespace OwnerDraw {
	struct WinData {

		LPARAM userData;
		int scrollBarWidth;
		HWND ownerWindow;
		HWND attachedWindow;
		Surface *cachedSurface;
		Surface *image;
		Surface *altImage;
		int itemHeightSet;
		int paintDisabled;
		int toolTipsEnabled;

		wchar_t *text;
		int hasText;
		int asciiOnly;
		WinNode *nodes;
		int hasFocus;
		WideWstring *editText;
		int caretIndex;
		int scrollStart;
		int textLimit;
		int caretBlink;
		wchar_t *rejectChars;
		int styleFlags;
		MovieHandle *StaticMovieHandle;
		int StaticLoopMovie;
		MovieHandle *StaticMovieAuxHandle;
		BitFont *Font;
		int ControlType;
		int DialogID;
		int StaticDrawMode;
		ConvertClass *StaticShapeDrawer;
		SHPStruct *StaticShape;
		bool StaticOwnsShape;
		int StaticTextRevealCount;
		int StaticTextRevealDelay;
		int StaticTextRevealStep;
		int StaticColorAdjust;
		int StaticSoundIndex;
		int StaticFrameCount;
		int StaticCurrentFrame;
		int StaticLastFrameTick;
		int StaticFrameDelayMs;
		HWND StaticFrameNotifyHwnd;
		bool StaticAnimationRunning;
		int StaticTextFlags;
		int LayoutBand;
		bool StaticFillBackground;
		COLORREF StaticFillColor;
		bool skipDraw;
		bool HasOpenAnimation;
		bool HasFadeAnimation;
		bool Unknown_0BF;
		int TooltipVariant;
		bool ButtonTimerActive;
		bool ButtonAlternateFrame;
		int alpha;
		bool UseItemColorOverrides;
		bool disabled;
		int ComboBoxMaxVisibleDropItems;
		bool Unknown_0D4;
		bool HasTopPanelAnimation;
		bool HasButtonAnimation;
		bool HasMainScreenAnimation;
		bool FlagD8;
		unsigned char skinned;
		unsigned char variant;
		bool Unknown_0DB;
		int ExtraWidth;
		SHPStruct *DialogBackground;
		SHPStruct *DialogBackgroundEx;

		union {
			struct {
				ArrayList<int> *rowColors;
				ArrayList<int> *selStates;
				int topIndex;
				int curSel;
				ArrayList<ColumnData> *columns;
			} ListBox;

			struct {
				int result;
				int dragging;
				int range;
				int position;
				int upPressed;
				int downPressed;
				int keepCapture;
			} ScrollBar;

			struct {
				int result;
				int dragging;
				int range;
				int value;
				int minimum;
				int thumbPos;
				int step;
				int showNumbers;
				int clickSuppress;
			} TrackBar;

			struct {
				int reservedE8[3];
				HWND dropdown;
				int reservedF8[5];
				int playerSwatches;
				int itemColors[50];
			} ComboBox;

			struct {
				char *text;
				COLORREF textColor;
#if defined(YR_X64_DX11)
				int overflow;
				int offset;
				int wheel;
				bool layoutPending;
#endif
			} Static;

			struct {
				int state;
			} Button;

			struct {
				int checkState;
			} CheckBox;

			struct {
				int reserved28;
				int reserved2C;
				int focusPending;
				int focusEnabled;
				int hadTabStop;
			} Edit;

			struct {
				int selection;
				int reserved2C;
				int scrollTop;
			} ComboDrop;

			struct {
				int itemState;
			} DrawItem;

			struct {
				int minimum;
				int maximum;
				int position;
			} ProgressBar;

			unsigned char _size[0x100];
		};

		HFONT font;
		int bkMode;
		COLORREF bkColor;
		COLORREF textColor;
		int field_138;
		int animState;

		int ComboItemColor(HWND combo, int index) const
		{
			if (index < 0) return -1;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Rows are filtered by seat. Use the actual slot ID, including the
			// observer, rather than a second, fixed-size copy of the palette.
			if (ComboBox.playerSwatches) {
				const int id = int(SendMessage(combo, CB_GETITEMDATA, index, 0));
				return id >= 0 && id <= AresUI::PlayerColors.Count ? int(AresUI::PlayerColors[id]) : -1;
			}
#endif
			return index < 50 ? ComboBox.itemColors[index] : -1;
		}
		WinData(void);
		WinData(WinData const & that);
		~WinData(void)
		{
			Set_Text((wchar_t const *)0);
			while (nodes != NULL) {
				WinNode *node = nodes;
				Remove_Node(node);
			}
			delete editText;
		}
		WinData & operator=(WinData const & that);

		WinNode *Add_Node(int length);
		void Copy_Nodes(WinNode const *source);
		void Set_Text(wchar_t const * str);
		void Set_Text(char const *text);
		void Remove_Node(WinNode *node);
		void Remove_All_Nodes(void)
		{
			while (nodes != NULL) {
				Remove_Node(nodes);
			}
		}
	};

}

#include "tiprequest.h"
#include "_keyboar.h"
#include "_rules.h"
#include "_surface.h"
#include "_xmouse.h"
#include "arraylist.h"
#include "bsurface.h"
#include "conquer.h"
#include "data.h"
#include "dbgprint.h"
#include "dict.h"
#include "dsaudio.h"
#include "dsurface.h"
#include "globals.h"
#include "goptions.h"
#include "hsv.h"
#include "keyboard.h"
#include "language\language.h"
#include "mainloop.h"
#include "mixfile.h"
#include "msgloop.h"
#include "rgb.h"
#include "rules.h"
#include "scenario.h"
#include "session.h"
#include "srfcache.h"
#include "swap.h"
#include "theme.h"
#include "voc.h"
#include "vox.h"
#include "windlg.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool Paint_Scenario_Preview_Control(HWND control);
#endif
#include "bitfont.h"
#include "geometry.h"
#include <commctrl.h>
#include <ctime>
#include <mbstring.h>
#include <sys\timeb.h>
#undef LoadString
#include "filesystem.h"

#include "stringtable.h"

// SYNTHETIC: GAMEMD 0x00600320 SYMBOL
// _$E2

int _mouse_counter;

bool Is_Owner_Draw_Message(unsigned int msg);
bool Is_Owner_Draw_Subset_Message(int type);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK Custom_Message_Box_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
#else
LRESULT CALLBACK Custom_Message_Box_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
#endif

MovieHandle *__fastcall OwnerDraw_InitMovieHandle(char const *, Surface *, Rect *);

namespace UI {
void __fastcall GetKeyboardKeyString(unsigned short key, wchar_t *buffer);
}
int __fastcall ODDrawTextBG(Surface *surface, wchar_t const *text, RECT *rect, BitFont *font, unsigned color, int flags);

void ODInitMasks(void);

int ODColorToHiColor(COLORREF color);

int WINAPI ODUpdateWindowRect(HWND window, RECT *rect);

BOOL CALLBACK ODAddWindowToList(HWND window, ArrayList<HWND> * list);

// SYNTHETIC: GAMEMD 0x00600340 SYMBOL
// _$E57
// SYNTHETIC: GAMEMD 0x00600370 SYMBOL
// _$E60
// SYNTHETIC: GAMEMD 0x00600390 SYMBOL
// _$E63
// SYNTHETIC: GAMEMD 0x006003B0 SYMBOL
// _$E66
// SYNTHETIC: GAMEMD 0x006003D0 SYMBOL
// _$E69
// SYNTHETIC: GAMEMD 0x006003F0 SYMBOL
// _$E72
// SYNTHETIC: GAMEMD 0x00600410 SYMBOL
// _$E75
// SYNTHETIC: GAMEMD 0x00600450 SYMBOL
// _$E78
// SYNTHETIC: GAMEMD 0x00600480 SYMBOL
// _$E81
// SYNTHETIC: GAMEMD 0x006004B0 SYMBOL
// _$E84
// SYNTHETIC: GAMEMD 0x006004E0 SYMBOL
// _$E87
// SYNTHETIC: GAMEMD 0x006004F0 SYMBOL
// _$E90
// SYNTHETIC: GAMEMD 0x00600510 SYMBOL
// _$E93

// SYNTHETIC: GAMEMD 0x00600530 SYMBOL
// _$E101
// SYNTHETIC: GAMEMD 0x00600550 SYMBOL
// _$E99
SurfaceCacheClass SurfaceCache;

namespace OwnerDraw {
	int ControlInsetPx;
	int ListSelectionFillColor;
	int DefaultBorderColor;
	int ScrollButtonBevelAlpha;
	int PrimaryTextColor;
	int AltComboTextColor;
	int ImeCompositionTextColor;
	int CaretColor;
	int UnusedMidGrayColor;
	int AltSelectionFillColor;
	int AltBorderColor;
	int BevelLightColor;
	int BevelShadowColor;
	int DisabledTextColor;
	int AltDisabledTextColor;
	int DisabledBorderColor;
	int AltDisabledBorderColor;
	int DisabledOverlayAlpha;
	int SelectedTabTextColor;
	int TooltipBackgroundColor;
	int UnusedDarkAccentColor;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#define OD_CONTROL_COLOR(field, original) (AresUI::DialogColors.field)
#else
#define OD_CONTROL_COLOR(field, original) (original)
#endif

// FUNCTION: GAMEMD 0x00600560
void OwnerDraw::Initialize(void)
{
	ControlInsetPx = 1;
	ScrollButtonBevelAlpha = 0x7f;
	PrimaryTextColor = OD_CONTROL_COLOR(Text, 0xffff);
	AltComboTextColor = OD_CONTROL_COLOR(Observer, 0xeeeeee);
	ImeCompositionTextColor = 0x9f9f;
	CaretColor = OD_CONTROL_COLOR(Caret, 0xffffff);
	UnusedMidGrayColor = 0x808080;
	ListSelectionFillColor = OD_CONTROL_COLOR(Selection, 0xff);
	AltSelectionFillColor = OD_CONTROL_COLOR(ObserverSelection, 0x626262);
	DefaultBorderColor = 0xff;
	AltBorderColor = 0x929292;
	BevelLightColor = OD_CONTROL_COLOR(Border1, 0xc5bea7);
	BevelShadowColor = OD_CONTROL_COLOR(Border2, 0x807a68);
	DisabledTextColor = OD_CONTROL_COLOR(Disabled, 0x9f);
	AltDisabledTextColor = OD_CONTROL_COLOR(ObserverDisabled, 0x8f8f8f);
	DisabledBorderColor = 0x9f;
	AltDisabledBorderColor = 0x646464;
	DisabledOverlayAlpha = 0x60;
	SelectedTabTextColor = 0xaaaa;
	TooltipBackgroundColor = 0x221b0b;
	UnusedDarkAccentColor = 0x443716;
}

// FUNCTION: GAMEMD 0x00600630
OwnerDraw::CellData::CellData(void)
{
	type = CellData::INVALID;
	color = -1;
	surf = NULL;
	pingtime = -1;
}

// FUNCTION: GAMEMD 0x00600660
unsigned int Hash_HWND(HWND &key)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return static_cast<unsigned int>(reinterpret_cast<UINT_PTR>(key));
#else
	return(*(unsigned int*)&key);
#endif
}

// FUNCTION: GAMEMD 0x00600670
unsigned int Hash_CtrlMsg(OwnerDraw::CtrlMsgData &key)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Hash_HWND(key.window) * key.message;
#else
	return((unsigned int)((int)key.message * (int)key.window));
#endif
}

// FUNCTION: GAMEMD 0x00600680
bool OwnerDraw::CtrlMsgData::operator ==(CtrlMsgData const & that) const
{
	if (that.window == window && that.message == message){
		return(true);
	}
	return(false);
}

// SYNTHETIC: GAMEMD 0x006006B0 SYMBOL
// _$E106
// SYNTHETIC: GAMEMD 0x00600750 SYMBOL
// _$E104
namespace OwnerDraw { Dictionary<HWND, WNDPROC> DialogProcs(Hash_HWND); }

// SYNTHETIC: GAMEMD 0x00600880 SYMBOL
// _$E111
// SYNTHETIC: GAMEMD 0x00600920 SYMBOL
// _$E109
namespace OwnerDraw { Dictionary<HWND, WNDPROC> SubclassProcs(Hash_HWND); }

bool ODDrawEdgeGlow(Surface & surf, Point2D const & start, Point2D const & end, int color, int steps);

// SYNTHETIC: GAMEMD 0x00600A50 SYMBOL
// _$E116
namespace OwnerDraw { Dictionary<HWND, OwnerDraw::WinData> Dialogs(Hash_HWND); }

// SYNTHETIC: GAMEMD 0x00600AF0 SYMBOL
// _$E114

// FUNCTION: GAMEMD 0x00600C70
bool Focus_Next_Tab_Item(HWND window, bool previous)
{
	HWND parent = GetParent(window);
	HWND next = GetNextDlgTabItem(parent, window, previous);
	if (next != window) {
		SetFocus(next);
		return true;
	}
	return false;
}

inline bool Is_Quick_Control_A(int id)
{
	return id == 0x6f3 || id == 0x6f4 || id == 0x69f || id == 0x6f6 || id == 0x6ef || id == 0x6f1 || id == 0x6f0 || id == 0x6f2;
}

inline bool Is_Quick_Control_B(int id)
{
	return id == 0x411 ||
		id == 0x412 ||
		id == 0x419 ||
		id == 0x41a ||
		id == 0x6a3 ||
		id == 0x6a4 ||
		id == 0x6a5 ||
		id == 0x6a7 ||
		id == 0x6a6 ||
		id == 0x6a8 ||
		id == 0x73a ||
		id == 0x739 ||
		id == 0x73b ||
		id == 0x738;
}

inline bool Is_Quick_Control_D(int id)
{
	return id == 0x419 ||
		id == 0x41a ||
		id == 0x41b ||
		id == 0x41c ||
		id == 0x41d ||
		id == 0x41e ||
		id == 0x41f ||
		id == 0x420 ||
		id == 0x6a3 ||
		id == 0x6a4 ||
		id == 0x6a9 ||
		id == 0x6ac ||
		id == 0x6af ||
		id == 0x6b2 ||
		id == 0x6b5 ||
		id == 0x6b8 ||
		id == 0x6a5 ||
		id == 0x6a7 ||
		id == 0x6aa ||
		id == 0x6ad ||
		id == 0x6b0 ||
		id == 0x6b3 ||
		id == 0x6b6 ||
		id == 0x6b9 ||
		id == 0x6a6 ||
		id == 0x6a8 ||
		id == 0x6ab ||
		id == 0x6ae ||
		id == 0x6b1 ||
		id == 0x6b4 ||
		id == 0x6b7 ||
		id == 0x6ba ||
		id == 0x70a ||
		id == 0x70b ||
		id == 0x70c ||
		id == 0x70d ||
		id == 0x70e ||
		id == 0x70f ||
		id == 0x710 ||
		id == 0x711;
}

inline bool Has_Button_Animation(int type)
{
	return type == 0xbc || type == 0xbd || type == 0x102 || type == 0xc2 || type == 0xc9 || type == 0xbc6;
}

inline bool Has_Top_Panel_Animation(int type)
{
	return Has_Button_Animation(type) || type == 0x105 || type == 0x6b || type == 0x113;
}

inline bool Has_Main_Screen_Animation(int type)
{
	return type == 0x103 || type == 0xbc7;
}

inline bool Has_Flag_D8(int type)
{
	return type == 0x108 || type == 0xbc6;
}

inline OwnerDraw::WinData *Get_Data(HWND window)
{
	OwnerDraw::WinData *data = NULL;
	if (!OwnerDraw::Dialogs.getPointer(window, &data)) {
		return NULL;
	}
	return data;
}

// FUNCTION: GAMEMD 0x00600CA0
int FUN_00600CA0(HWND dialog, HWND control)
{
	OwnerDraw::WinData *record = Get_Data(dialog);
	int kind = record != 0 ? record->DialogID : 0;
	int id = GetDlgCtrlID(control);
	bool general =
    (kind == 0x10c || kind == 0x94 || kind == 0xa3 || kind == 0x73 || kind == 0xd8 || kind == 0xbbb || kind == 0xf5 ||
	 kind == 0x105 || kind == 0xe2 || kind == 0xd5 || kind == 0x2b5 || kind == 0xb7 || kind == 0x2b4 || kind == 0xbc7 ||
	 kind == 0x101 || kind == 0x129 || kind == 0xbc6 || kind == 0xd7 || kind == 0x108 || kind == 0xbc || kind == 0xbd ||
	 kind == 0xbb || kind == 0xb5 || kind == 0xbba || kind == 0xff || kind == 0x6b || kind == 0x100 || kind == 0x102 ||
	 kind == 0xb8 || kind == 0xd6 || kind == 0x103 || kind == 0x125 || kind == 0xe7 || kind == 0x116 || kind == 0xc2 ||
	 kind == 0xc9 || kind == 0x11d || kind == 0x11c || kind == 0x114 || kind == 700 || kind == 0x113 || kind == 0x109 ||
	 kind == 0x10f || kind == 0x117 || kind == 0xe6 || kind == 0xf3 || kind == 0xf4 || kind == 0x10e ||
	 kind == 0x112) &&
    (id == 0x694);
	if (general) {
		return (0x1e);
	}
	bool dual_rail = (kind == 0xbc || kind == 0xbd || kind == 0x102 || kind == 0xc2 || kind == 0xc9 || kind == 0xbc6) &&
                 (id == 0x6ec || id == 0x5a8);
	if (dual_rail) {
		return (0x1e);
	}
	if ((kind == 0x103) || (kind == 0xbc7)) {
		if (id != 0x6f4) {
			if (id == 0x6f3 || id == 0x69f || id == 0x6f6 || id == 0x6ef || id == 0x6f1 || id == 0x6f0 || id == 0x6f2 ||
			    id == 0x73c || id == 0x73d || id == 0x73e || id == 0x73f || id == 0x740 || id == 0x735 || id == 0x732 ||
			    id == 0x3ea || id == 0x733) {
				return 0x1e;
			}
			bool tall = id == 0x411 || id == 0x412 || id == 0x419 || id == 0x41a || id == 0x6a3 || id == 0x6a4 || id == 0x6a5 ||
            id == 0x6a7 || id == 0x6a6 || id == 0x6a8 || id == 0x73a || id == 0x739 || id == 0x73b || id == 0x738;
			if (tall) {
				return (0x3c);
			}
		} else {
			return 0xf;
		}
	}
	if ((kind == 0x108) || (kind == 0xbc6)) {
		if (id == 0x6d2 || id == 0x3ea || id == 0x733 || id == 0x71b || id == 0x732 || id == 0x69d || id == 0x69f ||
		    id == 0x69e || id == 0x6a0 || id == 0x78b || id == 0x5c8 || id == 0x411 || id == 0x412 || id == 0x413 ||
		    id == 0x414 || id == 0x415 || id == 0x416 || id == 0x417 || id == 0x418) {
			return 0x1e;
		}
		bool tall2 = id == 0x419 || id == 0x41a || id == 0x41b || id == 0x41c || id == 0x41d || id == 0x41e || id == 0x41f ||
             id == 0x420 || id == 0x6a3 || id == 0x6a4 || id == 0x6a9 || id == 0x6ac || id == 0x6af || id == 0x6b2 ||
             id == 0x6b5 || id == 0x6b8 || id == 0x6a5 || id == 0x6a7 || id == 0x6aa || id == 0x6ad || id == 0x6b0 ||
             id == 0x6b3 || id == 0x6b6 || id == 0x6b9 || id == 0x6a6 || id == 0x6a8 || id == 0x6ab || id == 0x6ae ||
             id == 0x6b1 || id == 0x6b4 || id == 0x6b7 || id == 0x6ba || id == 0x70a || id == 0x70b || id == 0x70c ||
             id == 0x70d || id == 0x70e || id == 0x70f || id == 0x710 || id == 0x711;
		if (tall2) {
			return (0x3c);
		}
	}
	if (Is_Owner_Draw_Message(kind) && id == 0x695) {
		return 0xf;
	}
	return 0xf;
}

// FUNCTION: GAMEMD 0x00601360
bool Is_Owner_Draw_Message(unsigned int msg)
{
	if (msg == 0x10c ||
		msg == 0x94 ||
		msg == 0xb6 ||
		msg == 0xa3 ||
		msg == 0x73 ||
		msg == 0xd8 ||
		msg == 0xbbb ||
		msg == 0xf5 ||
		msg == 0x105 ||
		msg == 0xe2 ||
		msg == 0xd5 ||
		msg == 0x2b5 ||
		msg == 0xb7 ||
		msg == 0x2b4 ||
		msg == 0x101 ||
		msg == 0x129 ||
		msg == 0xbc7 ||
		msg == 0xbc6 ||
		msg == 0xd7 ||
		msg == 0x108 ||
		msg == 0xbc ||
		msg == 0xbd ||
		msg == 0xbb ||
		msg == 0xb5 ||
		msg == 0xbba ||
		msg == 0xff ||
		msg == 0xea ||
		msg == 0x6b ||
		msg == 0x100 ||
		msg == 0x102 ||
		msg == 0xb8 ||
		msg == 0xd6 ||
		msg == 0x103 ||
		msg == 0x11f ||
		msg == 0x125 ||
		msg == 0x115 ||
		msg == 0x122 ||
		msg == 0x112 ||
		msg == 0xe7 ||
		msg == 0x116 ||
		msg == 0xc2 ||
		msg == 0xc9 ||
		msg == 0x11d ||
		msg == 0x11c ||
		msg == 0x113 ||
		msg == 0xfe ||
		msg == 0x109 ||
		msg == 0x10f ||
		msg == 0x117 ||
		msg == 0x114 ||
		msg == 0xc3 ||
		msg == 0x124 ||
		msg == 0xe6 ||
		msg == 0xf3 ||
		msg == 0xf4 ||
		msg == 0x2bc ||
		msg == 0x11b ||
		msg == 0x10e) {
		return true;
	}
	return false;
}

// FUNCTION: GAMEMD 0x006015E0
int FUN_006015E0(HWND dialog, HWND control)
{
	OwnerDraw::WinData *data = NULL;
	int type;

	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		type = data->DialogID;
	} else {
		type = 0;
	}
	int id = GetDlgCtrlID(control);
	if ((type == 0x10c ||
			type == 0x94 ||
			type == 0xa3 ||
			type == 0x73 ||
			type == 0xd8 ||
			type == 0xbbb ||
			type == 0xf5 ||
			type == 0x105 ||
			type == 0xe2 ||
			type == 0xd5 ||
			type == 0x2b5 ||
			type == 0xb7 ||
			type == 0x2b4 ||
			type == 0xbc7 ||
			type == 0x101 ||
			type == 0x129 ||
			type == 0xbc6 ||
			type == 0xd7 ||
			type == 0x108 ||
			type == 0xbc ||
			type == 0xbd ||
			type == 0xbb ||
			type == 0xb5 ||
			type == 0xbba ||
			type == 0xff ||
			type == 0x6b ||
			type == 0x100 ||
			type == 0x102 ||
			type == 0xb8 ||
			type == 0xd6 ||
			type == 0x103 ||
			type == 0x125 ||
			type == 0xe7 ||
			type == 0x116 ||
			type == 0xc2 ||
			type == 0xc9 ||
			type == 0x11d ||
			type == 0x11c ||
			type == 0x114 ||
			type == 0x2bc ||
			type == 0x113 ||
			type == 0x109 ||
			type == 0x10f ||
			type == 0x117 ||
			type == 0xe6 ||
			type == 0xf3 ||
			type == 0xf4 ||
			type == 0x10e ||
			type == 0x112) && id == 0x694) {
		return 1;
	}
	if ((type == 0xbc ||
			type == 0xbd ||
			type == 0x102 ||
			type == 0xc2 ||
			type == 0xc9 ||
			type == 0xbc6) && (id == 0x6ec ||
			id == 0x5a8)) {
		return 1;
	}
	if (type == 0x103 || type == 0xbc7) {
		if (id == 0x6f4) {
			return 3;
		}
		if (id == 0x6f3 ||
			id == 0x69f ||
			id == 0x6f6 ||
			id == 0x6ef ||
			id == 0x6f1 ||
			id == 0x6f0 ||
			id == 0x6f2 ||
			id == 0x733 ||
			id == 0x735 ||
			id == 0x732 ||
			id == 0x3ea ||
			id == 0x73c ||
			id == 0x73d ||
			id == 0x73e ||
			id == 0x73f ||
			id == 0x740 ||
			id == 0x736 ||
			id == 0x737 ||
			id == 0x411 ||
			id == 0x412 ||
			id == 0x419 ||
			id == 0x41a ||
			id == 0x6a3 ||
			id == 0x6a4 ||
			id == 0x6a5 ||
			id == 0x6a7 ||
			id == 0x6a6 ||
			id == 0x6a8 ||
			id == 0x73a ||
			id == 0x739 ||
			id == 0x73b ||
			id == 0x738) {
			return 1;
		}
	}
	if (type == 0x108 || type == 0xbc6) {
		if (id == 0x6d2 ||
			id == 0x3ea ||
			id == 0x733 ||
			id == 0x71b ||
			id == 0x732 ||
			id == 0x69d ||
			id == 0x69f ||
			id == 0x69e ||
			id == 0x6a0 ||
			id == 0x78b ||
			id == 0x5c8 ||
			id == 0x411 ||
			id == 0x412 ||
			id == 0x413 ||
			id == 0x414 ||
			id == 0x415 ||
			id == 0x416 ||
			id == 0x417 ||
			id == 0x418 ||
			id == 0x419 ||
			id == 0x41a ||
			id == 0x41b ||
			id == 0x41c ||
			id == 0x41d ||
			id == 0x41e ||
			id == 0x41f ||
			id == 0x420 ||
			id == 0x6a3 ||
			id == 0x6a4 ||
			id == 0x6a9 ||
			id == 0x6ac ||
			id == 0x6af ||
			id == 0x6b2 ||
			id == 0x6b5 ||
			id == 0x6b8 ||
			id == 0x6a5 ||
			id == 0x6a7 ||
			id == 0x6aa ||
			id == 0x6ad ||
			id == 0x6b0 ||
			id == 0x6b3 ||
			id == 0x6b6 ||
			id == 0x6b9 ||
			id == 0x6a6 ||
			id == 0x6a8 ||
			id == 0x6ab ||
			id == 0x6ae ||
			id == 0x6b1 ||
			id == 0x6b4 ||
			id == 0x6b7 ||
			id == 0x6ba ||
			id == 0x70a ||
			id == 0x70b ||
			id == 0x70c ||
			id == 0x70d ||
			id == 0x70e ||
			id == 0x70f ||
			id == 0x710 ||
			id == 0x711) {
			return 1;
		}
	}
	return (Is_Owner_Draw_Message(type) && id == 0x695) ? 3 : 1;
}

// FUNCTION: GAMEMD 0x00601D20
int FUN_00601D20(HWND dialog, HWND control)
{
	OwnerDraw::WinData *data = NULL;
	int type;

	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		type = data->DialogID;
	} else {
		type = 0;
	}
	int id = GetDlgCtrlID(control);
	if ((type == 0x10c ||
			type == 0x94 ||
			type == 0xa3 ||
			type == 0x73 ||
			type == 0xd8 ||
			type == 0xbbb ||
			type == 0xf5 ||
			type == 0x105 ||
			type == 0xe2 ||
			type == 0xd5 ||
			type == 0x2b5 ||
			type == 0xb7 ||
			type == 0x2b4 ||
			type == 0xbc7 ||
			type == 0x101 ||
			type == 0x129 ||
			type == 0xbc6 ||
			type == 0xd7 ||
			type == 0x108 ||
			type == 0xbc ||
			type == 0xbd ||
			type == 0xbb ||
			type == 0xb5 ||
			type == 0xbba ||
			type == 0xff ||
			type == 0x6b ||
			type == 0x100 ||
			type == 0x102 ||
			type == 0xb8 ||
			type == 0xd6 ||
			type == 0x103 ||
			type == 0x125 ||
			type == 0xe7 ||
			type == 0x116 ||
			type == 0xc2 ||
			type == 0xc9 ||
			type == 0x11d ||
			type == 0x11c ||
			type == 0x114 ||
			type == 0x2bc ||
			type == 0x113 ||
			type == 0x109 ||
			type == 0x10f ||
			type == 0x117 ||
			type == 0xe6 ||
			type == 0xf3 ||
			type == 0xf4 ||
			type == 0x10e ||
			type == 0x112) && id == 0x694) {
		return 8;
	}
	if ((type == 0xbc ||
			type == 0xbd ||
			type == 0x102 ||
			type == 0xc2 ||
			type == 0xc9 ||
			type == 0xbc6) && (id == 0x6ec ||
			id == 0x5a8)) {
		return 8;
	}
	if (type == 0x103 || type == 0xbc7) {
		if (id == 0x6f4) {
			return 0x10;
		}
		if (id == 0x6f3 ||
			id == 0x69f ||
			id == 0x6f6 ||
			id == 0x6ef ||
			id == 0x6f1 ||
			id == 0x6f0 ||
			id == 0x6f2 ||
			id == 0x733 ||
			id == 0x735 ||
			id == 0x732 ||
			id == 0x3ea) {
			return 8;
		}
		if (id == 0x73c ||
			id == 0x73d ||
			id == 0x73e ||
			id == 0x73f ||
			id == 0x740) {
			return 0x10;
		}
		if (Is_Quick_Control_B(id)) {
			return 0x20;
		}
	}
	if (type == 0x108 || type == 0xbc6) {
		if (id == 0x6d2 ||
			id == 0x3ea ||
			id == 0x733 ||
			id == 0x71b ||
			id == 0x732 ||
			id == 0x69d ||
			id == 0x69f ||
			id == 0x69e ||
			id == 0x6a0 ||
			id == 0x78b ||
			id == 0x5c8 ||
			id == 0x411 ||
			id == 0x412 ||
			id == 0x413 ||
			id == 0x414 ||
			id == 0x415 ||
			id == 0x416 ||
			id == 0x417 ||
			id == 0x418) {
			return 0x20;
		}
		if (Is_Quick_Control_D(id)) {
			return 0x40;
		}
	}
	if (Is_Owner_Draw_Message(type) && id == 0x695) {
		return 0x10;
	}
	return 8;
}

int __fastcall FUN_0060D320(HWND dialog);

// FUNCTION: GAMEMD 0x006023F0
int Typed_Char_Sound(HWND dialog, HWND control)
{
	int type = FUN_0060D320(dialog);
	int id = GetDlgCtrlID(control);
	return (Has_Main_Screen_Animation(type) && id == 0x6f4) ? Rule->MessageCharTyped : -1;
}

inline bool Is_Flag_Control_A_Type(int type)
{
	return type == 0x10c || type == 0x94 || type == 0xa3 || type == 0x73 || type == 0xd8 || type == 0xbbb || type == 0xf5 || type == 0x105 || type == 0xe2 || type == 0xd5 || type == 0x2b5 || type == 0xb7 || type == 0x2b4 || type == 0xbc7 || type == 0x101 || type == 0x129 || type == 0xbc6 || type == 0xd7 || type == 0x108 || type == 0xbc || type == 0xbd || type == 0xbb || type == 0xb5 || type == 0xbba || type == 0xff || type == 0x6b || type == 0x100 || type == 0x102 || type == 0xb8 || type == 0xd6 || type == 0x103;
}

inline bool Is_General_Dialog_Type(int type)
{
	return Is_Flag_Control_A_Type(type) || Is_Owner_Draw_Subset_Message(type);
}

inline bool Is_Flag_Control_B(int type, int id)
{
	return Has_Button_Animation(type) && (id == 0x6ec ||
			id == 0x5a8);
}

// FUNCTION: GAMEMD 0x00602490
bool FUN_00602490(HWND dialog, HWND control)
{
	OwnerDraw::WinData *data = NULL;
	int type;

	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		type = data->DialogID;
	} else {
		type = 0;
	}
	int id = GetDlgCtrlID(control);
	if (Is_General_Dialog_Type(type) && id == 0x694) {
		return true;
	}
	bool flag_control = Is_Flag_Control_B(type, id);
	if (flag_control) {
		return true;
	}
	if (Has_Main_Screen_Animation(type) && (Is_Quick_Control_A(id) ||
			id == 0x733 ||
			id == 0x735 ||
			id == 0x732 ||
			id == 0x3ea ||
			id == 0x736 ||
			id == 0x737 ||
			id == 0x73c ||
			id == 0x73d ||
			id == 0x73e ||
			id == 0x73f ||
			id == 0x740 ||
			(id == 0x411 ||
			 id == 0x412 ||
			 id == 0x419 ||
			 id == 0x41a ||
			 id == 0x6a3 ||
			 id == 0x6a4 ||
			 id == 0x6a5 ||
			 id == 0x6a7 ||
			 id == 0x6a6 ||
			 id == 0x6a8 ||
			 id == 0x73a ||
			 id == 0x739 ||
			 id == 0x73b ||
			 id == 0x738))) {
		return true;
	}
	if (Has_Flag_D8(type) && (id == 0x6d2 ||
			id == 0x3ea ||
			id == 0x69d ||
			id == 0x69f ||
			id == 0x69e ||
			id == 0x6a0 ||
			id == 0x78b ||
			id == 0x5c8 ||
			id == 0x411 ||
			id == 0x412 ||
			id == 0x413 ||
			id == 0x414 ||
			id == 0x415 ||
			id == 0x416 ||
			id == 0x417 ||
			id == 0x418 ||
			id == 0x419 ||
			id == 0x41a ||
			id == 0x41b ||
			id == 0x41c ||
			id == 0x41d ||
			id == 0x41e ||
			id == 0x41f ||
			id == 0x420 ||
			id == 0x6a3 ||
			id == 0x6a4 ||
			id == 0x6a9 ||
			id == 0x6ac ||
			id == 0x6af ||
			id == 0x6b2 ||
			id == 0x6b5 ||
			id == 0x6b8 ||
			id == 0x6a5 ||
			id == 0x6a7 ||
			id == 0x6aa ||
			id == 0x6ad ||
			id == 0x6b0 ||
			id == 0x6b3 ||
			id == 0x6b6 ||
			id == 0x6b9 ||
			id == 0x6a6 ||
			id == 0x6a8 ||
			id == 0x6ab ||
			id == 0x6ae ||
			id == 0x6b1 ||
			id == 0x6b4 ||
			id == 0x6b7 ||
			id == 0x6ba ||
			id == 0x70a ||
			id == 0x70b ||
			id == 0x70c ||
			id == 0x70d ||
			id == 0x70e ||
			id == 0x70f ||
			id == 0x710 ||
			id == 0x711 ||
			id == 0x733 ||
			id == 0x732 ||
			id == 0x71b ||
			id == 0x735)) {
		return true;
	}
	if (Is_Owner_Draw_Message(type) && id == 0x695 && !Session.FUN_0069BBE0()) {
		return true;
	}
	return false;
}

// FUNCTION: GAMEMD 0x00602AE0
bool Is_Owner_Draw_Subset_Message(int type)
{
	return type == 0x125 ||
		type == 0xe7 ||
		type == 0x116 ||
		type == 0xc2 ||
		type == 0xc9 ||
		type == 0x11d ||
		type == 0x11c ||
		type == 0x114 ||
		type == 0x2bc ||
		type == 0x113 ||
		type == 0x109 ||
		type == 0x10f ||
		type == 0x117 ||
		type == 0xe6 ||
		type == 0xf3 ||
		type == 0xf4 ||
		type == 0x10e ||
		type == 0x112;
}

// FUNCTION: GAMEMD 0x00602B90
bool Is_Special_Control(HWND dialog, HWND control)
{
	OwnerDraw::WinData *data = NULL;
	int type;

	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		type = data->DialogID;
	} else {
		type = 0;
	}
	int id = GetDlgCtrlID(control);

	if (type == 0xbc || type == 0xbd || type == 0xc2 || type == 0xc9 || type == 0xbc6) {
		if (id == 0x6d2 ||
		id == 0x6d3 ||
		id == 0x6d4 ||
		id == 0x6d5 ||
		id == 0x6d6 ||
		id == 0x6d7 ||
		id == 0x6d8 ||
		id == 0x6d9) {
			return true;
		}
	}
	if (type == 0x102 || type == 0xbc || type == 0xbd || type == 0xc2 || type == 0xc9) {
		if (id == 0x6da ||
		id == 0x6db ||
		id == 0x6dc ||
		id == 0x6dd ||
		id == 0x6de ||
		id == 0x6df ||
		id == 0x6e0 ||
		id == 0x6e1) {
			return true;
		}
	}
	if (type == 0xc2 || type == 0xc9) {
		if (id == 0x754 ||
		id == 0x755 ||
		id == 0x756 ||
		id == 0x757 ||
		id == 0x758 ||
		id == 0x759 ||
		id == 0x75a ||
		id == 0x75b) {
			return true;
		}
	}
	if (type == 0xbc6) {
		if (id == 0x77f || id == 0x6db) {
			return true;
		}
	}
	return false;
}

// FUNCTION: GAMEMD 0x00602D70
bool Is_Unused_Control(HWND dialog, HWND control)
{
	FUN_0060D320(dialog);
	GetDlgCtrlID(control);
	return false;
}

inline bool Is_Sidebar_Dialog(int type)
{
	return type == 0x94 ||
		type == 0xd8 ||
		type == 0xf5 ||
		type == 0xe2 ||
		type == 0xd5 ||
		type == 0x101 ||
		type == 0x129 ||
		type == 0xd7 ||
		type == 0xbb ||
		type == 0x100 ||
		type == 0xd6 ||
		type == 0x125 ||
		type == 0x122 ||
		type == 0x112 ||
		type == 0xe7 ||
		type == 0x116 ||
		type == 0x11d ||
		type == 0x11c ||
		type == 0xfe ||
		type == 0x10f ||
		type == 0x117 ||
		type == 0x114 ||
		type == 0xe6 ||
		type == 0xf3 ||
		type == 0xf4 ||
		type == 0x2bc ||
		type == 0x10e ||
		type == 0x108 ||
		type == 0xbc6 ||
		type == 0xbc7;
}

// FUNCTION: GAMEMD 0x00602DD0
bool Is_Typed_Control(HWND dialog, HWND control)
{
	int type = FUN_0060D320(dialog);
	int id = GetDlgCtrlID(control);

	if (Is_Sidebar_Dialog(type) && id == 0x71c) {
		return true;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (type == 0x94 && AresUI::CampaignIcon::Slot(id) >= 0) return true;
#else
	if (type == 0x94 && (id == 0x6ea || id == 0x6ec || id == 0x6eb)) {
		return true;
	}
#endif
	if (type == 0x103 && id == 0x72b) {
		return true;
	}
	if (type == 0xbc7 && id == 0x72b) {
		return true;
	}
	if (type == 0xc4 && id == 0x7a9) {
		return true;
	}
	return false;
}

// FUNCTION: GAMEMD 0x00602FE0
int Control_Slot_Count(HWND dialog, HWND control)
{
	OwnerDraw::WinData *data = NULL;

	OwnerDraw::Dialogs.getPointer(dialog, &data);
	GetDlgCtrlID(control);
	return 12;
}

inline OwnerDraw::WinData *Find_Data(HWND window)
{
	OwnerDraw::WinData *data = NULL;
	OwnerDraw::Dialogs.getPointer(window, &data);
	return data;
}


// FUNCTION: GAMEMD 0x00603040
int Control_Sound_Slot(HWND dialog, HWND control)
{
	OwnerDraw::WinData *data = Find_Data(dialog);
	int type = data ? data->DialogID : 0;
	int id = GetDlgCtrlID(control);

	if (Is_Sidebar_Dialog(type) && id == 0x71c) {
		return 0x25;
	}
	if (type == 0xbc || type == 0xbd || type == 0xc2 || type == 0xc9 || type == 0x102 || type == 0xbc6) {
		if (id == 0x6ec || id == 0x5a8) {
			return 0xe;
		}
	}
	return 0;
}

// FUNCTION: GAMEMD 0x00603240
int Is_Typed_Control_Int(HWND dialog, HWND control)
{
	OwnerDraw::WinData *data = NULL;
	int type;

	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		type = data->DialogID;
	} else {
		type = 0;
	}
	int id = GetDlgCtrlID(control);

	if (type == 0x94 ||
		type == 0xd8 ||
		type == 0xf5 ||
		type == 0xe2 ||
		type == 0xd5 ||
		type == 0x101 ||
		type == 0x129 ||
		type == 0xd7 ||
		type == 0xbb ||
		type == 0x100 ||
		type == 0xd6 ||
		type == 0x125 ||
		type == 0x122 ||
		type == 0x112 ||
		type == 0xe7 ||
		type == 0x116 ||
		type == 0x11d ||
		type == 0x11c ||
		type == 0xfe ||
		type == 0x10f ||
		type == 0x117 ||
		type == 0x114 ||
		type == 0xe6 ||
		type == 0xf3 ||
		type == 0xf4 ||
		type == 0x2bc ||
		type == 0x10e ||
		type == 0x108 ||
		type == 0xbc6 ||
		type == 0xbc7) {
		if (id == 0x71c) {
			return 1;
		}
	}
	return 0;
}

// FUNCTION: GAMEMD 0x006033F0
int Control_Volume(HWND dialog, HWND control)
{
	OwnerDraw::WinData *data = NULL;
	int type;

	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		type = data->DialogID;
	} else {
		type = 0;
	}
	int id = GetDlgCtrlID(control);
	if ((type == 0x94 ||
		type == 0xd8 ||
		type == 0xf5 ||
		type == 0xe2 ||
		type == 0xd5 ||
		type == 0x101 ||
		type == 0x129 ||
		type == 0xd7 ||
		type == 0xbb ||
		type == 0x100 ||
		type == 0xd6 ||
		type == 0x125 ||
		type == 0x122 ||
		type == 0x112 ||
		type == 0xe7 ||
		type == 0x116 ||
		type == 0x11d ||
		type == 0x11c ||
		type == 0xfe ||
		type == 0x10f ||
		type == 0x117 ||
		type == 0x114 ||
		type == 0xe6 ||
		type == 0xf3 ||
		type == 0xf4 ||
		type == 0x2bc ||
		type == 0x10e ||
		type == 0x108 ||
		type == 0xbc6 ||
		type == 0xbc7) && id == 0x71c) {
		return 100;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (type == 0x94 && id == AresUI::CampaignIcon::IDs[3]) return 100;
#endif
	if (type == 0x94 && id == 0x6ea) {
		return 100;
	}
	if (type == 0x94 && id == 0x6ec) {
		return 100;
	}
	if (type == 0x94 && id == 0x6eb) {
		return 100;
	}
	if (type == 0x103 && id == 0x72b) {
		return 100;
	}
	if (type == 0xbc7 && id == 0x72b) {
		return 100;
	}
	if (type == 0xc4 && id == 0x7a9) {
		return 50;
	}
	return 0;
}

ConvertClass *FUN_0072E280(void);
ConvertClass *FUN_0072E2A0(void);
ConvertClass *FUN_0072DAC0(void);
ConvertClass *FUN_0072DAD0(void);
ConvertClass *FUN_0072D450(void);
ConvertClass *FUN_0072CC80(void);

// FUNCTION: GAMEMD 0x006035F0
ConvertClass *Get_Static_Drawer(HWND dialog, HWND control)
{
	OwnerDraw::WinData *data = NULL;
	int type;

	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		type = data->DialogID;
	} else {
		type = 0;
	}
	int id = GetDlgCtrlID(control);
	ConvertClass *drawer = FUN_0072E280();

	if (type == 0x94 ||
		type == 0xd8 ||
		type == 0xf5 ||
		type == 0xe2 ||
		type == 0xd5 ||
		type == 0x101 ||
		type == 0x129 ||
		type == 0xd7 ||
		type == 0xbb ||
		type == 0x100 ||
		type == 0xd6 ||
		type == 0x125 ||
		type == 0x122 ||
		type == 0x112 ||
		type == 0xe7 ||
		type == 0x116 ||
		type == 0x11d ||
		type == 0x11c ||
		type == 0xfe ||
		type == 0x10f ||
		type == 0x117 ||
		type == 0x114 ||
		type == 0xe6 ||
		type == 0xf3 ||
		type == 0xf4 ||
		type == 0x2bc ||
		type == 0x10e ||
		type == 0x108 ||
		type == 0xbc6 ||
		type == 0xbc7) {
		if (id == 0x71c) {
			drawer = FUN_0072E2A0();
		}
	}
	if (type == 0x94) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (auto icon = Campaign_Icon(dialog, id)) {
			if (icon->drawer) return icon->drawer;
			if (!_stricmp(icon->palette, "fsalg.pal")) return FUN_0072DAC0();
			if (!_stricmp(icon->palette, "fsslg.pal")) return FUN_0072DAD0();
			return id == 0x6ec || id == 0x6ed ? FUN_0072DAD0() : FUN_0072DAC0();
		}
#endif
		if (id == 0x6ea) {
			return FUN_0072DAC0();
		}
		if (id == 0x6ec) {
			return FUN_0072DAD0();
		}
	}
	if (type == 0x103) {
		goto typed;
	}
	if (type == 0xbc7) {
typed:
		if (id == 0x72b) {
			return FUN_0072D450();
		}
		return drawer;
	}
	if (type == 0xc4) {
		if (id == 0x7a9) {
			return FUN_0072CC80();
		}
	}
	return drawer;
}

extern char const *DAT_00833674;
extern SHPStruct *DAT_00B0FB48;
extern SHPStruct *DAT_00B0FB10;
extern SHPStruct *DAT_00B0FB30;
extern SHPStruct *DAT_00B0FAD0;

// FUNCTION: GAMEMD 0x00603810
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
Surface *FUN_00603810(HWND dialog, HWND control)
#else
int FUN_00603810(HWND dialog, HWND control)
#endif
{
	OwnerDraw::WinData *data = NULL;
	OwnerDraw::Dialogs.getPointer(dialog, &data);
	GetDlgCtrlID(control);
	return 0;
}

// FUNCTION: GAMEMD 0x00603870
SHPStruct *FUN_00603870(HWND dialog, HWND control, bool &allocated)
{
	OwnerDraw::WinData *data = NULL;
	int type;

	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		type = data->DialogID;
	} else {
		type = 0;
	}
	int id = GetDlgCtrlID(control);

	if (type == 0x94 ||
		type == 0xd8 ||
		type == 0xf5 ||
		type == 0xe2 ||
		type == 0xd5 ||
		type == 0x101 ||
		type == 0x129 ||
		type == 0xd7 ||
		type == 0xbb ||
		type == 0x100 ||
		type == 0xd6 ||
		type == 0x125 ||
		type == 0x122 ||
		type == 0x112 ||
		type == 0xe7 ||
		type == 0x116 ||
		type == 0x11d ||
		type == 0x11c ||
		type == 0xfe ||
		type == 0x10f ||
		type == 0x117 ||
		type == 0x114 ||
		type == 0xe6 ||
		type == 0xf3 ||
		type == 0xf4 ||
		type == 0x2bc ||
		type == 0x10e ||
		type == 0x108 ||
		type == 0xbc6 ||
		type == 0xbc7) {
		if (id == 0x71c) {
			return (SHPStruct *)FileSystem::LoadWholeFileEx(DAT_00833674, allocated);
		}
	}
	if (type == 0x94) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (auto icon = Campaign_Icon(dialog, id)) {
			if (!_stricmp(icon->image, "fsalg.shp")) return DAT_00B0FB48;
			if (!_stricmp(icon->image, "fsslg.shp")) return DAT_00B0FB10;
			if (auto file = AresUI::Asset(icon->image, nullptr)) {
				if (auto image = FileSystem::LoadWholeFileEx(file, allocated))
					return static_cast<SHPStruct*>(image);
			}
			return id == 0x6ec || id == 0x6ed ? DAT_00B0FB10 : DAT_00B0FB48;
		}
#endif
		if (id == 0x6ea) {
			return DAT_00B0FB48;
		}
		if (id == 0x6ec) {
			return DAT_00B0FB10;
		}
	}
	if (type == 0x103) {
		goto typed;
	}
	if (type == 0xbc7) {
typed:
		if (id == 0x72b) {
			return DAT_00B0FB30;
		}
		goto done;
	}
	if (type == 0xc4) {
		if (id == 0x7a9) {
			return DAT_00B0FAD0;
		}
	}
done:
	return NULL;
}

namespace OwnerDraw {
bool __fastcall TrySetDialogLayoutBand2(HWND dialog);
}

bool __fastcall FUN_006242B0(HWND control);

// FUNCTION: GAMEMD 0x00603AA0
int FUN_00603AA0(HWND dialog, HWND control)
{
	return OwnerDraw::TrySetDialogLayoutBand2(dialog) && FUN_006242B0(control) ? 0xc0 : 0;
}

// FUNCTION: GAMEMD 0x00603D30
void FUN_00603D30(HWND dialog, Surface *surface)
{
	OwnerDraw::WinData *data = NULL;
	HWND key = dialog;

	if (OwnerDraw::Dialogs.getPointer(key, &data) && data != NULL) {
		data->StaticDrawMode = 2;
		data->image = surface;
		InvalidateRect(dialog, NULL, TRUE);
	}
}

// FUNCTION: GAMEMD 0x00603DB0
LRESULT FUN_00603DB0(HWND window, bool value)
{
	return SendMessage(window, 0x4e5, 0, value);
}

// FUNCTION: GAMEMD 0x00603DD0
LRESULT FUN_00603DD0(HWND window, bool value)
{
	return SendMessage(window, 0x4e6, 0, value);
}

// FUNCTION: GAMEMD 0x00603DF0
bool FUN_00603DF0(HWND window)
{
	return SendMessage(window, 0x4e7, 0, 0) ? true : false;
}

// FUNCTION: GAMEMD 0x00603E10
LRESULT FUN_00603E10(HWND window, int low, int high)
{
	return SendMessage(window, 0x4e8, 0, MAKELONG(low, high));
}

// FUNCTION: GAMEMD 0x00603E40
void FUN_00603E40(HWND dialog, int value)
{
	OwnerDraw::WinData *data = NULL;

	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		data->TooltipVariant = value;
	}
}

// FUNCTION: GAMEMD 0x00603EA0
int FUN_00603EA0(HWND dialog)
{
	OwnerDraw::WinData *data = NULL;

	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		return data->TooltipVariant;
	}
	return -1;
}

// FUNCTION: GAMEMD 0x00603F00
WideWstring FUN_00603F00(HWND window, HWND control, int index)
{
	TooltipRequest request;
	request.Window = control;
	request.Index = index;
	SendMessage(window, 0x4e9, 0, (LPARAM)&request);
	return request.Text;
}

// FUNCTION: GAMEMD 0x00603F60
WideWstring FUN_00603F60(HWND window, HWND control)
{
	TooltipRequest request;
	request.Window = control;
	request.Index = -1;
	SendMessage(window, 0x4e9, 0, (LPARAM)&request);
	return request.Text;
}

// FUNCTION: GAMEMD 0x00603FC0
WideWstring FUN_00603FC0(HWND window, HWND control, WORD low, WORD high)
{
	int index = SendMessage(control, 0x4e8, 0, MAKELONG(low, high));
	WideWstring text = FUN_00603F00(window, control, index);
	return text;
}

namespace OwnerDraw {
char const * __fastcall GetTooltipStringLabel(HWND dialog, HWND control);
}
extern wchar_t DAT_00887734[];

// FUNCTION: GAMEMD 0x00604060
WideWstring FUN_00604060(HWND window, HWND control)
{
	char const * label = OwnerDraw::GetTooltipStringLabel(window, control);
	if (label != NULL) {
		return WideWstring(StringTable::LoadString(label, NULL, "D:\\ra2mdpost\\ownrdraw.cpp", 0x7a5));
	}
	return WideWstring(DAT_00887734);
}



extern RGBClass DAT_00B0F9FC;
extern RGBClass DAT_00B0FB14;
extern RGBClass DAT_00B0FB19;

namespace Game { extern int ObserverMode; }
static int PCXInitialized;

// FUNCTION: GAMEMD 0x006040B0
char const * __fastcall OwnerDraw::GetTooltipStringLabel(HWND window, HWND control)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (GetDlgCtrlID(control)==0x5ae) {
        auto* key=static_cast<const char*>(GetPropA(window,"YR.MessageBox.StatusKey"));
        if (key && *key) return key;
    }
#endif

	int type = FUN_0060D320(window);
	int id = GetDlgCtrlID(control);
	if (id == 0) return NULL;
	if (id == -1) return NULL;
	if (type == 0xe2) {
		if (id == 0x683) {
			return "STT:MainButtonSinglePlayer";
		}
		if (id == 0x684) {
			return "STT:MainButtonWWOnline";
		}
		if (id == 0x578) {
			return "STT:MainButtonNetwork";
		}
		if (id == 0x686) {
			return "STT:MainButtonMovies";
		}
		if (id == 0x55c) {
			return "STT:MainButtonOptions";
		}
		if (id == 0x55f) {
			return "STT:MainButtonYuriWebSite";
		}
		if (id == 0x3ee) {
			return "STT:MainButtonExitGamemd";
		}
	}
	else if (type == 0x100) {
		if (id == 0x688) {
			return "STT:SingleButtonNewCampaign";
		}
		if (id == 0x689) {
			return "STT:SingleButtonLoadSavedGame";
		}
		if (id == 0x579) {
			return "STT:SingleButtonSkirmish";
		}
		if (id == 0x686) {
			return "STT:SingleButtonBack";
		}
	}
	else if (type == 0x94) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (auto icon = Campaign_Icon(window, id)) return *icon->tooltip ? icon->tooltip : nullptr;
#endif
		if (id == 0x6ea) {
			return "STT:AlliedCampaignIcon";
		}
		if (id == 0x6eb) {
			return "STT:CampaignAnimTutorial";
		}
		if (id == 0x6ec) {
			return "STT:SovietCampaignIcon";
		}
		if (id == 0x50f) {
			return "STT:CampaignSliderDifficulty";
		}
		if (id == 0x40e) {
			return "STT:CampaignButtonLoad";
		}
		if (id == 0x455) {
			return "STT:CampaignList";
		}
		if (id == 0x686) {
			return "STT:CampaignButtonBack";
		}
	}
	else if (type == 0xb7) {
		if (id == 0x525) {
			return "STT:LoadList";
		}
		if (id == 0x40f) {
			return "STT:LoadButtonLoad";
		}
		if (id == 0x686) {
			return "STT:LoadButtonBack";
		}
	}
	else if (type == 0x102) {
		if (id == 0x6a0) {
			return "STT:SkirmishEditPlayer";
		}
		if (id == 0x50b || id == 0x50e || id == 0x516 || id == 0x51a || id == 0x51b || id == 0x51c || id == 0x51d) {
			return "STT:SkirmishComboAIPlayer";
		}
		if (id == 0x6da || id == 0x6db || id == 0x6dc || id == 0x6dd || id == 0x6de || id == 0x6df || id == 0x6e0 || id == 0x6e1) {
			return "STT:SkirmishPictureFlag";
		}
		if (id == 0x6a1 || id == 0x510 || id == 0x513 || id == 0x51e || id == 0x514 || id == 0x51f || id == 0x520 || id == 0x521) {
			return "STT:SkirmishComboCountry";
		}
		if (id == 0x6a2 || id == 0x522 || id == 0x523 || id == 0x524 || id == 0x525 || id == 0x526 || id == 0x527 || id == 0x528) {
			return "STT:SkirmishComboColor";
		}
		if (id == 0x6a3 || id == 0x6a4 || id == 0x6a5 || id == 0x6a6 || id == 0x6a7 || id == 0x6a8 || id == 0x6aa || id == 0x6ab) {
			return "STT:HostComboStart";
		}
		if (id == 0x76d || id == 0x76e || id == 0x76f || id == 0x770 || id == 0x771 || id == 0x772 || id == 0x773 || id == 0x774) {
			return "STT:HostComboTeam";
		}
		if (id == 0x529) {
			return "STT:SkirmishSliderSpeed";
		}
		if (id == 0x511) {
			return "STT:SkirmishSliderCredits";
		}
		if (id == 0x50c) {
			return "STT:SkirmishSliderUnit";
		}
		if (id == 0x5aa) {
			return "STT:SkirmishButtonChooseMap";
		}
		if (id == 0x693) {
			return "STT:SkirmishCBoxRedeploys";
		}
		if (id == 0x54e) {
			return "STT:SkirmishCBoxShortGame";
		}
		if (id == 0x69a) {
			return "STT:SkirmishCBoxSWAllowed";
		}
		if (id == 0x69d) {
			return "STT:SkirmishCBoxBuildOffAlly";
		}
		if (id == 0x696) {
			return "STT:SkirmishCBoxCrates";
		}
		if (id == 0x468) {
			return "STT:SkirmishMapThumbnail";
		}
		if (id == 0x6ec) {
			return "STT:SkirmishLabelGameType";
		}
		if (id == 0x5a8) {
			return "STT:SkirmishLabelScenario";
		}
		if (id == 0x617) {
			return "STT:SkirmishButtonStartGame";
		}
		if (id == 0x5c0) {
			return "STT:SkirmishButtonBack";
		}
	}
	else if (type == 0xbb) {
		if (id == 0x541) {
			return "STT:LobbyEditYourName";
		}
		if (id == 0x53e) {
			return "STT:LobbyListUsers";
		}
		if (id == 0x549) {
			return "STT:LobbyListGames";
		}
		if (id == 0x53f) {
			return "STT:LobbyEditOutput";
		}
		if (id == 0x540) {
			return "STT:LobbyEditInput";
		}
		if (id == 0x6cc) {
			return "STT:LobbyButtonNew";
		}
		if (id == 0x6cd) {
			if (!Game::ObserverMode) {
				return "STT:LobbyButtonJoin";
			}
			return "STT:LobbyButtonObserve";
		}
		if (id == 0x760) {
			return "STT:ObserverToggle";
		}
		if (id == 0x6ce) {
			return "STT:LobbyButtonObserve";
		}
		if (id == 0x5c0) {
			return "STT:LobbyButtonBack";
		}
	}
	else if (type == 0xbc || type == 0xc2) {
		if (id == 0x6d2 || id == 0x6d3 || id == 0x6d4 || id == 0x6d5 || id == 0x6d6 || id == 0x6d7 || id == 0x6d8 || id == 0x6d9) {
			return "STT:HostPictureAcceptance";
		}
		if (id == 0x411 || id == 0x412 || id == 0x413 || id == 0x414 || id == 0x415 || id == 0x416 || id == 0x417 || id == 0x418) {
			return "STT:HostComboPlayer";
		}
		if (id == 0x6da || id == 0x6db || id == 0x6dc || id == 0x6dd || id == 0x6de || id == 0x6df || id == 0x6e0 || id == 0x6e1) {
			return "STT:HostPictureFlag";
		}
		if (id == 0x6a1 || id == 0x510 || id == 0x513 || id == 0x51e || id == 0x514 || id == 0x51f || id == 0x520 || id == 0x521) {
			return "STT:HostComboCountry";
		}
		if (id == 0x6a2 || id == 0x522 || id == 0x523 || id == 0x524 || id == 0x525 || id == 0x526 || id == 0x527 || id == 0x528) {
			return "STT:HostComboColor";
		}
		if (id == 0x6a3 || id == 0x6a4 || id == 0x6a5 || id == 0x6a6 || id == 0x6a7 || id == 0x6a8 || id == 0x6aa || id == 0x6ab) {
			return "STT:HostComboStart";
		}
		if (id == 0x76d || id == 0x76e || id == 0x76f || id == 0x770 || id == 0x771 || id == 0x772 || id == 0x773 || id == 0x774) {
			return "STT:HostComboTeam";
		}
		if (id == 0x529) {
			return "STT:HostSliderSpeed";
		}
		if (id == 0x402) {
			return "STT:HostSliderCredits";
		}
		if (id == 0x54f) {
			return "STT:HostSliderUnit";
		}
		if (id == 0x3e8) {
			return "STT:HostCBoxRedeploys";
		}
		if (id == 0x54e) {
			return "STT:HostCBoxShortGame";
		}
		if (id == 0x69a) {
			return "STT:HostCBoxSWAllowed";
		}
		if (id == 0x69d) {
			return "STT:HostCBoxBuildOffAlly";
		}
		if (id == 0x54d) {
			return "STT:HostCBoxCrates";
		}
		if (id == 0x53f) {
			return "STT:HostEditOutput";
		}
		if (id == 0x540) {
			return "STT:HostEditInput";
		}
		if (id == 0x468) {
			return "STT:HostMapThumbnail";
		}
		if (id == 0x5a8) {
			return "STT:HostLabelScenario";
		}
		if (id == 0x588) {
			return "STT:HostButtonGo";
		}
		if (id == 0x5aa) {
			return "STT:HostButtonChooseMap";
		}
		if (id == 2) {
			if (type == 0xc2) {
				return "STT:WOLNewGameCancel";
			}
			return "STT:HostButtonBack";
		}
		if (id == 0x5c2) {
			return "STT:WOLPageButton";
		}
		if (id == 0x3ed) {
			return "STT:EmoteButton";
		}
	}
	else if (type == 0xbd || type == 0xc9) {
		if (id == 0x6d2 || id == 0x6d3 || id == 0x6d4 || id == 0x6d5 || id == 0x6d6 || id == 0x6d7 || id == 0x6d8 || id == 0x6d9) {
			return "STT:GuestPictureAcceptance";
		}
		if (id == 0x411 || id == 0x412 || id == 0x413 || id == 0x414 || id == 0x415 || id == 0x416 || id == 0x417 || id == 0x418) {
			return "STT:GuestComboPlayer";
		}
		if (id == 0x6da || id == 0x6db || id == 0x6dc || id == 0x6dd || id == 0x6de || id == 0x6df || id == 0x6e0 || id == 0x6e1) {
			return "STT:GuestPictureFlag";
		}
		if (id == 0x6a1 || id == 0x510 || id == 0x513 || id == 0x51e || id == 0x514 || id == 0x51f || id == 0x520 || id == 0x521) {
			return "STT:GuestComboCountry";
		}
		if (id == 0x6a2 || id == 0x522 || id == 0x523 || id == 0x524 || id == 0x525 || id == 0x526 || id == 0x527 || id == 0x528) {
			return "STT:GuestComboColor";
		}
		if (id == 0x6a3 || id == 0x6a4 || id == 0x6a5 || id == 0x6a6 || id == 0x6a7 || id == 0x6a8 || id == 0x6aa || id == 0x6ab) {
			return "STT:GuestComboStart";
		}
		if (id == 0x76d || id == 0x76e || id == 0x76f || id == 0x770 || id == 0x771 || id == 0x772 || id == 0x773 || id == 0x774) {
			return "STT:GuestComboTeam";
		}
		if (id == 0x529) {
			return "STT:GuestSliderSpeed";
		}
		if (id == 0x402) {
			return "STT:GuestSliderCredits";
		}
		if (id == 0x54f) {
			return "STT:GuestSliderUnit";
		}
		if (id == 0x3e8) {
			return "STT:GuestCBoxRedeploys";
		}
		if (id == 0x54e) {
			return "STT:GuestCBoxShortGame";
		}
		if (id == 0x69a) {
			return "STT:GuestCBoxSWAllowed";
		}
		if (id == 0x69d) {
			return "STT:GuestCBoxBuildOffAlly";
		}
		if (id == 0x54d) {
			return "STT:GuestCBoxCrates";
		}
		if (id == 0x53f) {
			return "STT:GuestEditOutput";
		}
		if (id == 0x540) {
			return "STT:GuestEditInput";
		}
		if (id == 0x468) {
			return "STT:GuestMapThumbnail";
		}
		if (id == 0x5a8) {
			return "STT:GuestLabelScenario";
		}
		if (id == 0x59f) {
			return "STT:GuestButtonAccept";
		}
		if (id == 2) {
			if (type == 0xc9) {
				return "STT:WOLNewGameCancel";
			}
			return "STT:GuestButtonBack";
		}
		if (id == 0x5c2) {
			return "STT:WOLPageButton";
		}
		if (id == 0x3ed) {
			return "STT:EmoteButton";
		}
	}
	else if (type == 0x101) {
		if (id == 0x68d) {
			return "STT:OptionsButtonSneak";
		}
		if (id == 0x68e) {
			return "STT:OptionsButtonMovies";
		}
		if (id == 0x68f) {
			return "STT:OptionsButtonCredits";
		}
		if (id == 0x686) {
			return "STT:OptionsButtonBack";
		}
	}
	else if (type == 0x129) {
		if (id == 0x745) {
			return "GUI:PlayMovie";
		}
		if (id == 0x686) {
			return "STT:MsnDltButtonBack";
		}
		if (id == 0x744) {
			return "GUI:SelectMovie";
		}
	}
	else if (type == 0xd5) {
		if (id == 0x5ce) {
			return "STT:MainOptButtonKeyboard";
		}
		if (id == 0x5cd) {
			return "STT:MainOptButtonNetwork";
		}
		if (id == 0x686) {
			return "STT:MainOptButtonBack";
		}
		if (id == 0x674) {
			return "STT:MainOptCBoxStretch";
		}
		if (id == 0x52b) {
			return "STT:MainOptSliderVisual";
		}
		if (id == 0x6ed) {
			return "STT:MainOptComboModes";
		}
		if (id == 0x529) {
			return "STT:MainOptSliderSpeed";
		}
		if (id == 0x50f) {
			return "STT:MainOptSliderDifficulty";
		}
		if (id == 0x601) {
			return "STT:MainOptCBoxTargetLines";
		}
		if (id == 0x604) {
			return "STT:MainOptCBoxHidden";
		}
		if (id == 0x602) {
			return "STT:MainOptCBoxTooltips";
		}
		if (id == 0x52a) {
			return "STT:MainOptSliderScroll";
		}
		if (id == 0x51a) {
			return "STT:MainOptCBoxScrollCoasting";
		}
		if (id == 0x52f) {
			return "STT:MainOptSliderMusic";
		}
		if (id == 0x532) {
			return "STT:MainOptSliderSound";
		}
		if (id == 0x536) {
			return "STT:MainOptSliderVoice";
		}
	}
	else if (type == 0xd7) {
		if (id == 0x5d4) {
			return "STT:MultiOptComboCard";
		}
		if (id == 0x5d1) {
			return "STT:MultiOptEditSocketNum";
		}
		if (id == 0x5d3) {
			return "STT:MultiOptEditDestAddr";
		}
		if (id == 0x762) {
			return "STT:MultiOptSendDelay";
		}
		if (id == 0x5d7) {
			return "STT:MultiOptPortNumber";
		}
		if (id == 1) {
			return "STT:MultiOptButtonOk";
		}
		if (id == 2) {
			return "STT:MultiOptButtonCancel";
		}
	}
	else if (type == 0xa3) {
		if (id == 0x4c7) {
			return "STT:KeyboardComboCategory";
		}
		if (id == 0x6e9) {
			return "STT:KeyboardGroupDescription";
		}
		if (id == 0x4c8) {
			return "STT:KeyboardListCommands";
		}
		if (id == 0x63c) {
			return "STT:KeyboardLabelShortcut";
		}
		if (id == 0x63d) {
			return "STT:KeyboardLabelError";
		}
		if (id == 0x4cd) {
			return "STT:KeyboardEditEntry";
		}
		if (id == 0x4cf) {
			return "STT:KeyboardButtonAssign";
		}
		if (id == 0x63b) {
			return "STT:KeyboardLabelAssigned";
		}
		if (id == 0x4d0) {
			return "STT:KeyboardButtonResetAll";
		}
		if (id == 0x686) {
			return "STT:KeyboardButtonBack";
		}
	}
	else if (type == 0x10c) {
		if (id == 0x6e7) {
			return "STT:BriefingLabelContent";
		}
		if (id == 0x423) {
			return "STT:BriefingButtonReturn";
		}
	}
	else if (type == 0xb6) {
		if (id == 0x6c9) {
			int action = FUN_00603EA0((HWND)control);
			if (action == 3) return "STT:ConfirmExitButtonLeaveEx";
			if (action == 2) return "STT:ConfirmExitButtonLeave";
			return "STT:Empty";
		}
		if (id == 0x712) {
			int action = FUN_00603EA0((HWND)control);
			if (action == 4) return "STT:ConfirmExitButtonObserve";
			if (action == 5) return "STT:ConfirmExitButtonRestart";
			return "STT:Empty";
		}
		if (id == 0x686) {
			return "STT:ConfirmExitButtonResume";
		}
	}
	else if (type == 0xd9) {
		if (id == 0x5c1) {
			return "STT:ConfirmModeButtonOk";
		}
		if (id == 0x6ca) {
			return "STT:ConfirmModeButtonCancel";
		}
	}
	else if (type == 0x73) {
		if (id == 0x411 || id == 0x412 || id == 0x413 || id == 0x414 || id == 0x415 || id == 0x416 || id == 0x417 || id == 0x418) {
			return "STT:DiplomacyLabelPlayer";
		}
		if (id == 0x6cf || id == 0x6d0 || id == 0x6d1 || id == 0x6d2 || id == 0x6d3 || id == 0x6d4 || id == 0x6d5) {
			return "STT:DiplomacyCBoxAllies";
		}
		if (id == 0x6d6 || id == 0x6d7 || id == 0x6d8 || id == 0x6d9 || id == 0x6e2 || id == 0x6e3 || id == 0x6e4) {
			return "STT:DiplomacyCBoxListeners";
		}
		if (id == 0x419 || id == 0x41a || id == 0x41b || id == 0x41c || id == 0x41d || id == 0x41e || id == 0x41f || id == 0x420) {
			return "STT:DiplomacyCBoxKills";
		}
		if (id == 0x423) {
			return "STT:DiplomacyButtonReturn";
		}
		if (id == 0x730) {
			return "STT:TauntsOn";
		}
	}
	else if (type == 0xbbb) {
		if (id == 0x529) {
			return "STT:IGGameOptSliderSpeed";
		}
		if (id == 0x52a) {
			return "STT:IGGameOptSliderScroll";
		}
		if (id == 0x52b) {
			return "STT:IGGameOptSliderVisual";
		}
		if (id == 0x602) {
			return "STT:IGGameOptCBoxTooltips";
		}
		if (id == 0x601) {
			return "STT:IGGameOptCBoxTargetLines";
		}
		if (id == 0x604) {
			return "STT:IGGameOptCBoxHidden";
		}
		if (id == 0x51a) {
			return "STT:IGGameOptCBoxScrollCoast";
		}
		if (id == 0x52d) {
			return "STT:IGGameOptButtonSound";
		}
		if (id == 0x52c) {
			return "STT:IGGameOptButtonKeyboard";
		}
		if (id == 0x686) {
			return "STT:IGGameOptButtonBack";
		}
	}
	else if (type == 0x105) {
		if (id == 0x405) {
			return "STT:GenerateCBoxEnvironment";
		}
		if (id == 0x3ea) {
			return "STT:GenerateCBoxTime";
		}
		if (id == 0x407) {
			return "STT:GenerateCBoxTheater";
		}
		if (id == 0x406) {
			return "STT:GenerateCBoxMapSize";
		}
		if (id == 0x408) {
			return "STT:GenerateCBoxResources";
		}
		if (id == 0x3eb) {
			return "STT:GenerateSliderNumPlayers";
		}
		if (id == 0x621) {
			return "STT:GenerateButtonSurprise";
		}
		if (id == 0x620) {
			return "STT:GenerateButtonPreview";
		}
		if (id == 0x6c2) {
			return "STT:GenerateButtonLoadMap";
		}
		if (id == 0x6c3) {
			return "STT:GenerateButtonSaveMap";
		}
		if (id == 0x6c4) {
			return "STT:GenerateButtonDeleteMap";
		}
		if (id == 0x6c5) {
			return "STT:GenerateButtonUseMap";
		}
		if (id == 0x5c0) {
			return "STT:GenerateButtonCancel";
		}
	}
	else if (type == 0x2b5) {
		if (id == 0x528) {
			return "STT:MsnDltListMission";
		}
		if (id == 0x6c8) {
			return "STT:MsnDltButtonDelete";
		}
		if (id == 0x686) {
			return "STT:MsnDltButtonBack";
		}
	}
	else if (type == 0x2b4) {
		if (id == 0x527) {
			return "STT:MsnSaveListMission";
		}
		if (id == 0x526) {
			return "STT:MsnSaveEditName";
		}
		if (id == 0x6c7) {
			return "STT:MsnSaveButtonSave";
		}
		if (id == 0x686) {
			return "STT:MsnSaveButtonBack";
		}
	}
	else if (type == 0x108) {
		if (id == 0x6d2) {
			return "STT:MPScoreLabelGame";
		}
		if (id == 0x3ea) {
			return "STT:MPScoreLabelTime";
		}
		if (id == 0x411 || id == 0x412 || id == 0x413 || id == 0x414 || id == 0x415 || id == 0x416 || id == 0x417 || id == 0x418) {
			return "STT:MPScoreLabelPlayer";
		}
		if (id == 0x419 || id == 0x41a || id == 0x41b || id == 0x41c || id == 0x41d || id == 0x41e || id == 0x41f || id == 0x420) {
			return "STT:MPScoreLabelKills";
		}
		if (id == 0x6a3 || id == 0x6a4 || id == 0x6a9 || id == 0x6ac || id == 0x6af || id == 0x6b2 || id == 0x6b5 || id == 0x6b8) {
			return "STT:MPScoreLabelLosses";
		}
		if (id == 0x6a5 || id == 0x6a7 || id == 0x6aa || id == 0x6ad || id == 0x6b0 || id == 0x6b3 || id == 0x6b6 || id == 0x6b9) {
			return "STT:MPScoreLabelBuilt";
		}
		if (id == 0x6a6 || id == 0x6a8 || id == 0x6ab || id == 0x6ae || id == 0x6b1 || id == 0x6b4 || id == 0x6b7 || id == 0x6ba) {
			return "STT:MPScoreLabelScore";
		}
		if (id == 0x6d1) {
			return "STT:MPScoreButtonContinue";
		}
	}
	else if (type == 0xb5) {
		if (id == 0x521) {
			return "STT:IGSingleOptButtonControls";
		}
		if (id == 0x51e) {
			return "STT:IGSingleOptButtonLoad";
		}
		if (id == 0x51f) {
			return "STT:IGSingleOptButtonSave";
		}
		if (id == 0x520) {
			return "STT:IGSingleOptButtonDelete";
		}
		if (id == 0x522) {
			return "STT:IGSingleOptButtonAbort";
		}
		if (id == 0x686) {
			return "STT:IGSingleOptButtonBack";
		}
	}
	else if (type == 0xbba) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (id == IDC_SAVE_GAME) return "STT:IGSingleOptButtonSave";
#endif
		if (id == 0x521) {
			return "STT:IGMultiOptButtonControls";
		}
		if (id == 0x522) {
			return "STT:IGMultiOptButtonAbort";
		}
		if (id == 0x686) {
			return "STT:IGMultiOptButtonResume";
		}
	}
	else if (type == 0xea) {
		if (id == 0x640 || id == 0x642 || id == 0x641 || id == 0x643 || id == 0x644 || id == 0x645 || id == 0x646 || id == 0x647) {
			return "STT:ReconnectButtonPlayer";
		}
		if (id == 0x648 || id == 0x649 || id == 0x64a || id == 0x64b || id == 0x64c || id == 0x64d || id == 0x64e || id == 0x64f) {
			return "STT:ReconnectProgressPlayer";
		}
		if (id == 0x650) {
			return "STT:ReconnectLabelTime";
		}
		if (id == 0x651) {
			return "STT:ReconnectEditInfo";
		}
		if (id == 2) {
			return "STT:ReconnectButtonLeaveGame";
		}
	}
	else if (type == 0x6b) {
		if (id == 0x6eb) {
			return "STT:ScenarioListGameType";
		}
		if (id == 0x553) {
			return "STT:ScenarioListMaps";
		}
		if (id == 0x468) {
			return "STT:ScenarioMapThumbnail";
		}
		if (id == 0x6c5) {
			return "STT:ScenarioButtonUseMap";
		}
		if (id == 0x583) {
			return "STT:ScenarioButtonRandom";
		}
		if (id == 0x5c0) {
			return "STT:ScenarioButtonCancel";
		}
	}
	else if (type == 0xb8) {
		if (id == 0x52f) {
			return "STT:SoundOptSliderMusic";
		}
		if (id == 0x532) {
			return "STT:SoundOptSliderSound";
		}
		if (id == 0x536) {
			return "STT:SoundOptSliderVoice";
		}
		if (id == 0x530) {
			return "STT:SoundOptListScore";
		}
		if (id == 0x533) {
			return "STT:SoundOptCBoxShuffle";
		}
		if (id == 0x534) {
			return "STT:SoundOptCBoxRepeat";
		}
		if (id == 0x531) {
			return "STT:SoundOptButtonPlay";
		}
		if (id == 0x535) {
			return "STT:SoundOptButtonStop";
		}
		if (id == 0x686) {
			return "STT:SoundOptButtonBack";
		}
	}
	else if (type == 0x103) {
		if (id == 0x6f1) {
			return "STT:StandScoreParTime";
		}
		if (id == 0x6f2) {
			return "STT:StandScoreYourTime";
		}
		if (id == 0x6f3) {
			return "STT:StandScoreTitle";
		}
		if (id == 0x6f4) {
			return "STT:StandScoreMessage";
		}
		if (id == 0x6f6) {
			return "STT:StandScoreKills";
		}
		if (id == 0x423) {
			return "STT:StandScoreButtonReturn";
		}
	}
	else if (type == 0xff) {
		if (id == 0x3ef) {
			return "STT:OptionInternetLatency";
		}
		if (id == 0x529) {
			return "STT:OptionInternetSpeedSlider";
		}
		if (id == 0x521) {
			return "STT:OptionInternetGameControls";
		}
		if (id == 0x522) {
			return "STT:OptionInternetAbortMission";
		}
		if (id == 0x675) {
			return "STT:IGMultiOptButtonResume";
		}
	}
	else if (type == 0x122) {
		if (id == 0x6f9) {
			return "STT:WOLAddBuddyQueryDoNotAsk";
		}
		if (id == 1) {
			return "STT:WOLAddBuddyQueryYes";
		}
		if (id == 2) {
			return "STT:WOLAddBuddyQueryNo";
		}
	}
	else if (type == 0x112) {
		if (id == 0x6f9) {
			return "STT:WOLAutoLoginDoNotAsk";
		}
		if (id == 1) {
			return "STT:WOLAutoLoginYes";
		}
		if (id == 2) {
			return "STT:WOLAutoLoginNo";
		}
	}
	else if (type == 0x116) {
		if (id == 0x689) {
			return "STT:WOLBuddyBuddyList";
		}
		if (id == 0x6f0) {
			return "STT:WOLBuddyWins";
		}
		if (id == 0x6f1) {
			return "STT:WOLBuddyLosses";
		}
		if (id == 0x701) {
			return "STT:WOLBuddyDisconnects";
		}
		if (id == 0x6f4) {
			return "STT:WOLBuddyRank";
		}
		if (id == 0x6f5) {
			return "STT:WOLBuddyPoints";
		}
		if (id == 0x62b) {
			return "STT:WOLBuddyCreateGame";
		}
		if (id == 0x62d) {
			return "STT:WOLBuddyJoin";
		}
		if (id == 0x760) {
			return "STT:ObserverToggle";
		}
		if (id == 0x5c2) {
			return "STT:WOLBuddyPage";
		}
		if (id == 0x702) {
			return "STT:WOLBuddyAdd";
		}
		if (id == 0x703) {
			return "STT:WOLBuddyRemove";
		}
		if (id == 0x704) {
			return "STT:WOLBuddyRefresh";
		}
		if (id == 0x686) {
			return "STT:WOLBuddyBack";
		}
	}
	else if (type == 0x113) {
		if (id == 0x55d) {
			return "STT:WOLLobbyRefreshChannels";
		}
		if (id == 0x53f) {
			return "STT:LobbyEditOutput";
		}
		if (id == 0x540) {
			return "STT:LobbyEditInput";
		}
		if (id == 0x3ed) {
			return "STT:EmoteButton";
		}
		if (id == 0x53d) {
			return "STT:WOLLobbyChannelList";
		}
		if (id == 0x62b) {
			return "STT:LobbyButtonNew";
		}
		if (id == 0x62d) {
			if (!Game::ObserverMode) {
				return "STT:LobbyButtonJoin";
			}
			return "STT:LobbyButtonObserve";
		}
		if (id == 0x760) {
			return "STT:ObserverToggle";
		}
		if (id == 0x689) {
			return "STT:WOLBuddy";
		}
		if (id == 0x688) {
			return "STT:WOLClan";
		}
		if (id == 0x7a3) {
			return "STT:WOLTournament";
		}
		if (id == 0x7a6) {
			return "STT:WOLNews";
		}
		if (id == 0x61f) {
			return "STT:WOLLobbyOptions";
		}
		if (id == 0x686) {
			return "STT:WOLLobbyBack";
		}
		if (id == 0x769) {
			return "STT:WOLGamesortGametype";
		}
		if (id == 0x768) {
			return "STT:WOLGamesortPassword";
		}
		if (id == 0x767) {
			return "STT:WOLGamesortReslock";
		}
		if (id == 0x765) {
			return "STT:WOLGamesortAlpha";
		}
		if (id == 0x766) {
			return "STT:WOLGamesortPing";
		}
		if (id == 0x76a) {
			return "STT:WOLPlayersortAlpha";
		}
		if (id == 0x76b) {
			return "STT:WOLPlayersortRank";
		}
		if (id == 0x76c) {
			return "STT:WOLPlayersortClan";
		}
		if (id == 0x5c2) {
			return "STT:WOLPageButton";
		}
	}
	else if (type == 0xfe) {
		if (id == 0x3f0) {
			return "STT:WOLMyInformationLocale";
		}
		if (id == 1) {
			return "STT:WOLLocaleOK";
		}
		if (id == 2) {
			return "STT:WOLLocaleCancel";
		}
	}
	else if (type == 0x10f) {
		if (id == 0x628) {
			return "STT:WOLLoginNickname";
		}
		if (id == 0x72c) {
			return "STT:WOLLoginPassword";
		}
		if (id == 0x72d) {
			return "STT:WOLLoginRemember";
		}
		if (id == 0x539) {
			return "STT:WOLLoginLogin";
		}
		if (id == 0x6ea) {
			return "STT:WOLNewAccount";
		}
		if (id == 0x6eb) {
			return "STT:WOLLoginForget";
		}
		if (id == 0x686) {
			return "STT:WOLLoginBack";
		}
		if (id == 0x6ec) {
			return "STT:WOLManageAccount";
		}
	}
	else if (type == 0x11d) {
		if (id == 0x628) {
			return "STT:IGRLogin";
		}
		if (id == 0x72c) {
			return "STT:WOLLoginPassword";
		}
		if (id == 0x539) {
			return "STT:WOLLoginLogin";
		}
		if (id == 0x6ea) {
			return "STT:WOLNewAccount";
		}
		if (id == 0x686) {
			return "STT:WOLLoginBack";
		}
		if (id == 0x6ec) {
			return "STT:WOLManageAccount";
		}
		if (id == 0x629) {
			return "STT:WOLMyInformationServer";
		}
		if (id == 0x62a) {
			return "STT:WOLMyInformationLocale";
		}
		if (id == 0x6a1) {
			return "STT:WOLMyInformationCountry";
		}
		if (id == 0x6a2) {
			return "STT:WOLMyInformationColor";
		}
	}
	else if (type == 0x117) {
		if (id == 0x53f) {
			return "STT:WOLMatchOutput";
		}
		if (id == 0x5c0) {
			return (Session.Type == GAME_INTERNET && Session.WOLWelcomeChoice == 3) ? "WOL:WDTMatchBack" : "STT:WOLMatchCancel";
		}
	}
	else if (type == 0x114) {
		if (id == 0x628) {
			return "STT:WOLMyInformationName";
		}
		if (id == 0x629) {
			return "STT:WOLMyInformationServer";
		}
		if (id == 0x62a) {
			return "STT:WOLMyInformationLocale";
		}
		if (id == 0x6a1) {
			return "STT:WOLMyInformationCountry";
		}
		if (id == 0x6a2) {
			return "STT:WOLMyInformationColor";
		}
		if (id == 0x6ff) {
			return "STT:WOLMyInformationAutoLogin";
		}
		if (id == 0x6f0) {
			return "STT:WOLMyInformationWins";
		}
		if (id == 0x6f1) {
			return "STT:WOLMyInformationLosses";
		}
		if (id == 0x701) {
			return "STT:WOLMyInformationDisconnects";
		}
		if (id == 0x6f4) {
			return "STT:WOLMyInformationRank";
		}
		if (id == 0x6f5) {
			return "STT:WOLMyInformationPoints";
		}
		if (id == 0x687) {
			return "STT:WOLBuddy";
		}
		if (id == 0x688) {
			return "STT:WOLClan";
		}
		if (id == 0x7a3) {
			return "STT:WOLTournament";
		}
		if (id == 0x686) {
			return "STT:WOLMyInformationBack";
		}
		if (id == 0x6ea) {
			return "STT:WOLNewAccount";
		}
		if (id == 0x6eb) {
			return "STT:WOLLoginForget";
		}
		if (id == 0x6ec) {
			return "STT:WOLManageAccount";
		}
		if (id == 0x773) {
			return "STT:MatchSameRes";
		}
	}
	else if (type == 0xc3) {
		if (id == 0x548) {
			return "STT:WOLNewGameMaxPlayers";
		}
		if (id == 0x72c) {
			return "STT:WOLNewGamePassword";
		}
		if (id == 0x629) {
			return "STT:WOLNewGameTournament";
		}
		if (id == 0x66c) {
			return "STT:WOLNewGameClanTournament";
		}
		if (id == 1) {
			return "STT:WOLNewGameOK";
		}
		if (id == 2) {
			return "STT:WOLNewGameCancel";
		}
		if (id == 0x71e) {
			return "STT:WOLLimitScreenResolution";
		}
	}
	else if (type == 0x2bc) {
		if (id == 0x5f5) {
			return "STT:WOLOptionsPage";
		}
		if (id == 0x5f6) {
			return "STT:WOLOptionsLanguageFilter";
		}
		if (id == 0x5f7) {
			return "STT:WOLOptionsFind";
		}
		if (id == 0x5f8) {
			return "STT:WOLOptionsMusic";
		}
		if (id == 0x5f9) {
			return "STT:WOLOptionsShowAllInLobby";
		}
		if (id == 1) {
			return "STT:WOLOptionsOk";
		}
		if (id == 0x63a) {
			return "STT:WOLOptionsSoundOptions";
		}
		if (id == 2) {
			return "STT:WOLOptionsCancel";
		}
		if (id == 0x6ed) {
			return "STT:MainOptComboModes";
		}
		if (id == 0x5fa) {
			return "STT:WOLOptionFilterAsian";
		}
		if (id == 0x5fb) {
			return "STT:WOLOptionFilterNonAsian";
		}
		if (id == 0x775) {
			return "STT:WOLOptionFilterClan";
		}
		if (id == 0x774) {
			return "STT:WOLOptionFilterBuddies";
		}
	}
	else if (type == 0x10e) {
		if (id == 0x6f0) {
			return "STT:WOLMyInformationWins";
		}
		if (id == 0x6f1) {
			return "STT:WOLMyInformationLosses";
		}
		if (id == 0x701) {
			return "STT:WOLMyInformationDisconnects";
		}
		if (id == 0x6f4) {
			return "STT:WOLMyInformationRank";
		}
		if (id == 0x6f5) {
			return "STT:WOLMyInformationPoints";
		}
		if (id == 0x6e0) {
			return "STT:WOLWelcomeQuickMatch";
		}
		if (id == 0x6e1) {
			return "STT:WOLWelcomeCustomMatch";
		}
		if (id == 0x6e2) {
			return "STT:WOLBuddy";
		}
		if (id == 0x6e3) {
			return "STT:WOLWelcomeWDT";
		}
		if (id == 0x6e4) {
			return "STT:WOLWelcomeMyInformation";
		}
		if (id == 0x686) {
			return "STT:WOLWelcomeBack";
		}
		if (id == 0x771) {
			return "STT:QuickCoop";
		}
		if (id == 0x797) {
			return "STT:WelcomeUpdate";
		}
		if (id == 0x55f) {
			return "STT:MainButtonYuriWebSite";
		}
	}
	else if (type == 0x11c) {
		if (id == 0x6e0) {
			return "STT:WOLWelcomeQuickMatch";
		}
		if (id == 0x6e1) {
			return "STT:WOLWelcomeCustomMatch";
		}
		if (id == 0x6e2) {
			return "STT:WOLBuddy";
		}
		if (id == 0x6e3) {
			return "STT:WOLWelcomeWDT";
		}
		if (id == 0x686) {
			return "STT:WOLWelcomeBack";
		}
		if (id == 0x771) {
			return "STT:QuickCoop";
		}
		if (id == 0x55f) {
			return "STT:MainButtonYuriWebSite";
		}
	}
	else if (type == 0xe7) {
		if (id == 0x62e) {
			return "STT:WOLBeginNickMonth";
		}
		if (id == 0x62f) {
			return "STT:WOLBeginNickDay";
		}
		if (id == 0x630) {
			return "STT:WOLBeginNickYear";
		}
		if (id == 0x626) {
			return "STT:WOLBeginNickEmail";
		}
		if (id == 0x631 || id == 0x70a) {
			return "STT:WOLBeginNickNewsletter";
		}
		if (id == 1) {
			return "STT:WOLBeginNickContinue";
		}
		if (id == 0x576) {
			return "STT:WOLBeginNickViewPrivacy";
		}
		if (id == 2) {
			return "STT:WOLBeginNickCancel";
		}
	}
	else if (type == 0xe6 || type == 0xf3 || type == 0xf4) {
		if (id == 1) {
			return "STT:WOLNewNickOk";
		}
		if (id == 2) {
			return "STT:WOLNewNickCancel";
		}
		if (id == 0x628) {
			return "STT:WOLNewNickNickname";
		}
		if (id == 0x72c) {
			return "STT:WOLNewNickPassword";
		}
		if (id == 0x627) {
			return "STT:WOLNewNickVerify";
		}
		if (id == 0x5e5) {
			return "STT:WOLNewNickParentEMail";
		}
		if (id == 0x66b || id == 0x70b) {
			return "STT:WOLNewNickSellInfo";
		}
	}
	else if (type == 0x125) {
		if (id == 0x686) {
			return "WOL:WDTFactionBack";
		}
		return "WDT:FactionSelectToolTip";
	}
	else if (type == 0xbc6) {
		if (id == 0x781 || id == 0x782) {
			return "STT:MPScoreLabelPlayer";
		}
		if (id == 0x783 || id == 0x784) {
			return "STT:MPScoreLabelKills";
		}
		if (id == 0x785 || id == 0x786) {
			return "STT:MPScoreLabelLosses";
		}
		if (id == 0x787 || id == 0x788) {
			return "STT:MPScoreLabelBuilt";
		}
		if (id == 0x789 || id == 0x78a) {
			return "STT:MPScoreLabelScore";
		}
		if (id == 0x733) {
			return "STT:MPScoreLabelCampaignName";
		}
		if (id == 0x71b) {
			return "STT:MPScoreLabelMapName";
		}
		if (id == 0x732) {
			return "STT:MPScoreLabelDifficulty";
		}
		if (id == 0x6d1) {
			return "STT:MPCampScoreContinue";
		}
		if (id == 0x5c0) {
			return "STT:MPCampScoreQuit";
		}
		if (id == 0x3ea) {
			return "STT:MPScoreLabelTime";
		}
		if (id == 0x411 || id == 0x412) {
			return "STT:MPScoreLabelPlayer";
		}
		if (id == 0x6da || id == 0x6db) {
			return "STT:HostPictureFlag";
		}
		if (id == 0x6a1 || id == 0x510) {
			return "STT:HostComboCountry";
		}
		if (id == 0x6a2 || id == 0x522) {
			return "STT:HostComboColor";
		}
		if (id == 0x540) {
			return "STT:HostEditInput";
		}
		if (id == 0x53f) {
			return "STT:HostEditOutput";
		}
	}
	else if (type == 0xbc7) {
		if (id == 0x733) {
			return "STT:MPScoreLabelCampaignName";
		}
		if (id == 0x735) {
			return "STT:MPCampEndCampaignNumber";
		}
		if (id == 0x732) {
			return "STT:MPScoreLabelDifficulty";
		}
		if (id == 0x3ea) {
			return "STT:MPCampEndTime";
		}
		if (id == 0x411 || id == 0x412 || id == 0x73a || id == 0x739) {
			return "STT:MPScoreLabelPlayer";
		}
		if (id == 0x419 || id == 0x41a) {
			return "STT:MPScoreLabelKills";
		}
		if (id == 0x6a3 || id == 0x6a4) {
			return "STT:MPScoreLabelLosses";
		}
		if (id == 0x6a5 || id == 0x6a7) {
			return "STT:MPScoreLabelBuilt";
		}
		if (id == 0x6a6 || id == 0x6a8 || id == 0x73b || id == 0x738) {
			return "STT:MPScoreLabelScore";
		}
		if (id == 0x6d1) {
			return "STT:MPScoreButtonContinue";
		}
	}
	return NULL;
}

// FUNCTION: GAMEMD 0x00606740
void FUN_00606740(HWND dialog, bool value)
{
	OwnerDraw::WinData *data = NULL;

	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
#if defined(YR_X64_DX11)
		if (data->skipDraw && !value && GetDlgCtrlID(dialog) == IDC_PREVIEW_FRAME)
			InvalidateRect(dialog, nullptr, FALSE);
#endif
		data->skipDraw = value;
#if defined(YR_X64_DX11)
		if (value) YR::Display::Remove_Game_Menu_Item(dialog);
#endif
	}
}

// FUNCTION: GAMEMD 0x006067A0
char FUN_006067A0(HWND dialog)
{
	OwnerDraw::WinData *data = NULL;

	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		return data->skipDraw;
	}
	return false;
}

BOOL CALLBACK FUN_00606800(HWND window, LPARAM lparam);

bool __fastcall FUN_00608CD0(HWND parent, HWND child);
bool FUN_00609730(HWND dialog, HWND control);


inline bool Is_Plain_Control(HWND window)
{
	if ((GetWindowLong(window, GWL_STYLE) & BS_OWNERDRAW) == BS_OWNERDRAW) {
		HWND key = window;
		OwnerDraw::WinData *data = NULL;
		OwnerDraw::Dialogs.getPointer(key, &data);
		if (data != NULL && data->ControlType == 0) {
			return true;
		}
	}
	return false;
}


// FUNCTION: GAMEMD 0x00606800
BOOL CALLBACK FUN_00606800(HWND window, LPARAM lparam)
{
	HWND parent = GetParent(window);
	int type = FUN_0060D320(parent);
	int id = GetDlgCtrlID(window);
	bool value = lparam != 0;

	if ((Is_General_Dialog_Type(type) && id == 0x694) ||
		(Is_Owner_Draw_Message(type) && id == 0x695) ||
		((type == 0x94 || type == 0xd8 || type == 0xf5 || type == 0xe2 || type == 0xd5 || type == 0x101 || type == 0x129 || type == 0xd7 || type == 0xbb || type == 0x100 || type == 0xd6 || type == 0x125 || type == 0x122 || type == 0x112 || type == 0xe7 || type == 0x116 || type == 0x11d || type == 0x11c || type == 0xfe || type == 0x10f || type == 0x117 || type == 0x114 || type == 0xe6 || type == 0xf3 || type == 0xf4 || type == 0x2bc || type == 0x10e || type == 0x108 || type == 0xbc6 || type == 0xbc7) && id == 0x71c) ||
		(Has_Top_Panel_Animation(type) && id == 0x468) ||
		Is_Flag_Control_B(type, id) ||
		(Has_Main_Screen_Animation(type) && (id == 0x6f3 || id == 0x6f4 || id == 0x72b || id == 0x6ef || id == 0x6f1 || id == 0x6f0 || id == 0x6f2 || id == 0x69f || id == 0x6f6 || id == 0x733 || id == 0x735 || id == 0x732 || id == 0x3ea || id == 0x736 || id == 0x737 || id == 0x73c || id == 0x73d || id == 0x73e || id == 0x73f || id == 0x740 || (
			id == 0x411 || id == 0x412 || id == 0x419 || id == 0x41a ||
			id == 0x6a3 || id == 0x6a4 || id == 0x6a5 || id == 0x6a7 ||
			id == 0x6a6 || id == 0x6a8 || id == 0x73a || id == 0x739 ||
			id == 0x73b || id == 0x738))) ||
		(Has_Flag_D8(type) && (id == 0x6d2 || id == 0x3ea || id == 0x69d || id == 0x69f || id == 0x69e || id == 0x6a0 || id == 0x78b || id == 0x5c8 || id == 0x411 || id == 0x412 || id == 0x413 || id == 0x414 || id == 0x415 || id == 0x416 || id == 0x417 || id == 0x418 || (
			id == 0x419 || id == 0x41a || id == 0x41b || id == 0x41c ||
			id == 0x41d || id == 0x41e || id == 0x41f || id == 0x420 ||
			id == 0x6a3 || id == 0x6a4 || id == 0x6a9 || id == 0x6ac ||
			id == 0x6af || id == 0x6b2 || id == 0x6b5 || id == 0x6b8 ||
			id == 0x6a5 || id == 0x6a7 || id == 0x6aa || id == 0x6ad ||
			id == 0x6b0 || id == 0x6b3 || id == 0x6b6 || id == 0x6b9 ||
			id == 0x6a6 || id == 0x6a8 || id == 0x6ab || id == 0x6ae ||
			id == 0x6b1 || id == 0x6b4 || id == 0x6b7 || id == 0x6ba ||
			id == 0x70a || id == 0x70b || id == 0x70c || id == 0x70d ||
			id == 0x70e || id == 0x70f || id == 0x710 || id == 0x711) || id == 0x733 || id == 0x732 || id == 0x71b || id == 0x735)) ||
		(Is_Plain_Control(window) && FUN_00608CD0(parent, window)) ||
		(Is_Plain_Control(window) && FUN_00609730(parent, window))) {
		FUN_00606740(window, value);
	}
	return TRUE;
}

// FUNCTION: GAMEMD 0x006071C0
BOOL FUN_006071C0(HWND window)
{
	return EnumChildWindows(window, FUN_00606800, 1);
}

// FUNCTION: GAMEMD 0x006071D0
BOOL FUN_006071D0(HWND window)
{
	return EnumChildWindows(window, FUN_00606800, 0);
}

class SHPStruct;
namespace OwnerDraw {
	extern SHPStruct *SmallButtonAnimShape;
	ConvertClass *GetSmallButtonAnimConvert(void);
	void __fastcall DrawCampaignMenuTransition(HWND dialog, bool reverse);
}
extern SHPStruct *DAT_00B0FAF8;
extern SHPStruct *DAT_00B0F9DC;
extern SHPStruct *DAT_00B0FAC0;
extern SHPStruct *DAT_00B0FB00;
extern SHPStruct *DAT_00B0FB34;
extern int DAT_00B0FA20;
extern Rect *DAT_00B0FC10;
extern Rect *DAT_00B0FC14;
extern Rect *DAT_00B0FC18;
extern Rect *DAT_00B0FC1C;
extern Rect *DAT_00B0FC20;
Point2D __fastcall FUN_0072A9C0(Rect const *rect);
void Audio_Update(void);
int FUN_0060A230(HWND window);
int FUN_0060A300(HWND window);
extern Rect *DAT_00B0FC28;
extern int DAT_007F5BE4;
#if defined(YR_X64_DX11)
bool __fastcall Is_Web_Browser_Visible(void);
static bool Is_Pause_Slider_Dialog(int id);

// The batch may outlive DrawCampaignMenuTransition. Its key must not
// alias the next slide's stack frame or a real child HWND.
static HWND Transition_Item()
{
	return reinterpret_cast<HWND>(&YR::Display::MenuHandoff::current);
}

static void Read_Menu_Transition(const Rect &area, Surface *visibleCache = nullptr)
{
	const auto* end = YR::Display::MenuHandoff::current;
	if (!end || !AlternateSurface) return;
	if (!end->Matches(AlternateSurface, AlternateSurface->Get_Width(), AlternateSurface->Get_Height())) {
		YR::Display::Remove_Game_Menu_Item(end->item);
		return;
	}
	const HWND dialog = end->dialog;
	if (!YR::Display::MenuTransition::Read(*AlternateSurface,
		{area.X, area.Y, area.X + area.Width, area.Y + area.Height}, visibleCache)) {
		InvalidateRect(dialog, NULL, FALSE);
	}
}

static bool Opening_Settings_Strip(HWND dialog, int id)
{
	if ((id == IDD_OPT_MAIN || id == IDD_SOUND_OPTIONS_DIALOG_LITE || Is_Pause_Slider_Dialog(id))
		&& !IsWindowEnabled(dialog)) {
		const auto *data = Find_Data(dialog);
		return data && data->animState == 2 && !data->HasFadeAnimation;
	}
	return false;
}
#endif
// A piece's slide phase at a step: -1 before it starts, -2 once its six frames are done.
static inline int Slide_Phase(int delta)
{
	if (delta < 0) return -1;
	if (delta >= 6) return -2;
	return delta;
}

// Slides the frame pieces in sequence and then notifies the dialog.
// FUNCTION: GAMEMD 0x006071E0
void __fastcall OwnerDraw::DrawCampaignMenuTransition(HWND dialog, bool reverse)
{
	OwnerDraw::WinData *record = Get_Data(dialog);
	bool animate_main_screen = record ? record->HasMainScreenAnimation : false;
	record = Get_Data(dialog);
	bool animate_buttons = record ? record->HasButtonAnimation : false;
	record = Get_Data(dialog);
	bool animate_top_panel = record ? record->HasTopPanelAnimation : false;

	ConvertClass *drawer = FUN_0072E280();
	ConvertClass *button_convert = OwnerDraw::GetSmallButtonAnimConvert();
	ShapeSet const *top_background_shape = (ShapeSet const *)DAT_00B0FAF8;
	ShapeSet const *button_shape = (ShapeSet const *)OwnerDraw::SmallButtonAnimShape;
	ShapeSet const *button_panel_shape = (ShapeSet const *)DAT_00B0F9DC;
	ShapeSet const *top_panel_shape = (ShapeSet const *)DAT_00B0FAC0;
	ConvertClass *main_screen_convert = FUN_0072D450();
	ShapeSet const *main_screen_shape = (ShapeSet const *)DAT_00B0FB00;
	int count = DAT_00B0FA20;
	Rect window = AlternateSurface->Get_Rect();
	Rect top_background = *DAT_00B0FC20;
	Rect button_panel = *DAT_00B0FC14;
	Rect top_panel = *DAT_00B0FC18;
	Rect button_row = *DAT_00B0FC10;
	Rect main_screen = *DAT_00B0FC1C;

	RECT client;
	Get_Display_Rect(dialog, &client);
	RECT screen;
	GetWindowRect(dialog, &screen);
	int dx = screen.left - client.left;
	int dy = screen.top - client.top;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (VisibleSurface && static_cast<DSurface *>(VisibleSurface)->Uses_Window_Presentation()) {
		dx = 0;
		dy = 0;
	}
#endif

	int x = button_row.X;
	int y = button_row.Y;
	int width = button_row.Width;
	int height = button_row.Height * count;
	if (animate_top_panel) {
		x = top_panel.X;
		width = top_panel.Width;
		y = top_panel.Y;
		height += button_row.Y;
	}
	Rect from(x, y, width, height);
	Rect to = from;
	to.X += dx;
	to.Y += dy;
	Rect main_source = main_screen;
	Rect main_destination = main_source;
	main_destination.X += dx;
	main_destination.Y += dy;

	int dir = reverse ? -1 : 1;
	int button_frame = 5;
	if (reverse) button_frame = 10;
	int empty_row_frame = 11;
	if (reverse) empty_row_frame = 16;
	int button_panel_frame = 1;
	if (reverse) button_panel_frame = 6;
	int top_panel_frame = 0;
	if (reverse) top_panel_frame = 5;
	int main_screen_frame = 0;
	if (reverse) main_screen_frame = 5;

	int buttons = FUN_0060A230(dialog);
	int last = count - 1;
	int top = button_row.Y;
	if (animate_buttons) top += button_row.Height;
	bool any = FUN_0060A300(dialog);
	if (!any) last++;

	// One start step per piece: the button rows, then the button panel, top panel and main screen.
	const int pieces = count + 3;
	const int button_panel_index = pieces - 3;
	const int top_panel_index = pieces - 2;
	int *order = new int[pieces];
	const int main_screen_index = pieces - 1;
	int value = 1;
	for (int i = 0; i < top_panel_index; i++) {
		order[i] = value++;
	}
	order[main_screen_index] = 0;
	order[top_panel_index] = value + 1;
	order[button_panel_index] = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Frame 10 is the empty track. Keep the last visible outgoing button on
	// screen until an incoming button has started to slide into view.
	const int first_button = buttons > 0 ? 0 : (any ? count - 1 : -1);
	const int last_button = any ? count - 1 : buttons - 1;
	const int first_visible_step = first_button >= 0 ? order[first_button] + 1 : 0;
	const int last_visible_step = last_button >= 0 ? order[last_button] + 4 : -1;
	if (!reverse && last_visible_step >= 0) {
		order[top_panel_index] = last_visible_step - 5;
	}
#endif
	int steps;
	{
		int last_start = 0;
		for (int j = 0; j < pieces; ++j) {
			if (last_start <= order[j]) last_start = order[j];
		}
		steps = last_start + 6;
	}

#if defined(YR_X64_DX11)
	YR::Display::MenuSlide slide;
	const auto slideItem = reinterpret_cast<HWND>(&slide);
	bool gpuSlide = !animate_buttons && !animate_top_panel && !animate_main_screen
		&& record && record->DialogID == IDD_MAIN_MENU && YR::Display::Game_Menu_Enabled()
		&& GameInFocus && !ScenarioActive && VisibleSurface
		&& static_cast<DSurface *>(VisibleSurface)->Uses_Window_Presentation()
		&& WS_Top_Window() == dialog && IsWindowVisible(dialog) && !Is_Web_Browser_Visible();
	int replayUntil = -1;
	int recoverLast = -1;
	if (record && record->DialogID != IDD_MAIN_MENU && record->LayoutBand == 1
		&& YR::Display::Game_Menu_Enabled() && GameInFocus && !ScenarioActive && !Session.FUN_0069BBE0()
		&& VisibleSurface && static_cast<DSurface *>(VisibleSurface)->Uses_Window_Presentation()
		&& VisibleSurface->Get_Rect() == window && AlternateSurface->Bytes_Per_Pixel() == 2
		&& ODRComponentMask == 0xf800 && ODGComponentMask == 0x07e0 && ODBComponentMask == 0x001f
		&& !YR::Display::Menu_Backdrop_Ready(dialog) && WS_Top_Window() == dialog
		&& IsWindowVisible(dialog) && !Is_Web_Browser_Visible()) {
		// Independent pages start with their own freshly painted AlternateSurface.
		// The previous dialog remains visible outside the two animation rectangles.
		const int begin = reverse ? first_visible_step : 0;
		const int end = !reverse && last_visible_step >= 0 ? last_visible_step + 1 : steps;
		const bool stripOnly = Opening_Settings_Strip(dialog, WS_Top_Window_ID());
		YR::Display::MenuTransition transition;
		const YR::Display::MenuTransition::Layout layout{
			{OwnerDraw::SmallButtonAnimShape, button_convert}, {DAT_00B0F9DC, drawer},
			{DAT_00B0FAF8, drawer}, {DAT_00B0FAC0, drawer},
			{DAT_00B0FB00, main_screen_convert}, {DAT_00B0FB34, main_screen_convert},
			button_row, button_panel, top_background, top_panel, main_screen,
			any ? DAT_00B0FC28->Y - button_row.Height : 0, VideoModeWidth >= DAT_007F5BE4 ? 0x50 : 0,
			animate_buttons, animate_top_panel, animate_main_screen};
		auto* const target = AlternateSurface;
		auto* const visible = VisibleSurface;
		const auto copy = [&] {
			return YR::Display::Copy_Menu_Frame(*VisibleSurface, *AlternateSurface, true,
				to, from, animate_main_screen ? &main_destination : nullptr, animate_main_screen ? &main_source : nullptr);
		};
		const auto submit = [&](const YR::Display::MenuPaint &list) {
			return YR::Display::Set_Menu_Paint(dialog, Transition_Item(), list, YR::Display::MenuPlane::Transition);
		};
		int next = begin;
		bool retained = false;
		try {
			transition.Build(layout, from, count, buttons, any, reverse, order, end);
			next = transition.Play(begin, end, submit,
				[&] { return copy().edges != YR::Display::FrameDamage::Full().edges; },
				[&](int) {
					{
						YR::Display::MenuStripOnly scope(stripOnly ? dialog : nullptr);
						static_cast<DSurface *>(VisibleSurface)->Present_Window_Frame();
					}
					Audio_Update();
					Sleep(30);
				});
			if (next == end && begin < end && WS_Top_Window() == dialog
				&& AlternateSurface == target && VisibleSurface == visible
				&& AlternateSurface->Get_Rect() == window && VisibleSurface->Get_Rect() == window) {
				retained = transition.Finish(*AlternateSurface, dialog, Transition_Item(), submit);
			}
		} catch (const std::bad_alloc &) {
		}
		if (retained) {
			steps = 0;
		} else {
			YR::Display::Remove_Game_Menu_Item(Transition_Item());
			// A reset in the final present also needs the last copy, but
			// must not repeat presentation, audio, delays or notifications.
			replayUntil = next;
			if (next == end) recoverLast = end - 1;
		}
	}
	if (gpuSlide && !YR::Display::Menu_Backdrop_Ready(dialog)) {
		// Previously presented pixels can belong to the outgoing menu. Only
		// the original strip under the moving rows is needed for index zero.
		if (from.X < 0 || from.Y < 0 || from.Width <= 0 || from.Height <= 0
			|| from.X + from.Width > window.Width || from.Y + from.Height > window.Height) {
			gpuSlide = false;
		} else if (auto *base = AlternateSurface->Lock(Point2D(from.X, from.Y))) {
			try {
				slide.paint.Image({from.X, from.Y, from.X + from.Width, from.Y + from.Height},
					{from.Width, from.Height}, base, AlternateSurface->Stride());
			} catch (const std::bad_alloc &) {
				gpuSlide = false;
			}
			AlternateSurface->Unlock();
		} else gpuSlide = false;
	}
#endif
	for (int step = 0; step < steps; step++) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!reverse && last_visible_step >= 0 && step > last_visible_step) break;
#endif
#if defined(YR_X64_DX11)
		if (gpuSlide) {
			try {
				slide.Step(OwnerDraw::SmallButtonAnimShape, button_convert, button_row, count, buttons,
					any, DAT_00B0FC28->Y - button_row.Height, reverse, step, order);
				if (!slide.paint.failed && reverse && step < first_visible_step) continue;
				if (YR::Display::Set_Menu_Paint(dialog, slideItem, slide.paint, YR::Display::MenuPlane::Control)) {
					static_cast<DSurface *>(VisibleSurface)->Present_Window_Frame();
					Audio_Update();
					Sleep(30);
					continue;
				}
			} catch (const std::bad_alloc &) {
			}
			// Recover accumulated transparent rows in the software surface.
			// Do not replay presentation, audio, timing or notifications.
			YR::Display::Remove_Game_Menu_Item(slideItem);
			YR::Display::Fail_Menu_Backdrop(dialog);
			gpuSlide = false;
			replayUntil = step;
			step = 0;
		}
#endif
		if (animate_buttons) {
			Point2D point = FUN_0072A9C0(&button_panel);
			int phase = Slide_Phase(step - order[button_panel_index]);
			if (phase == -1) {
				Draw_Shape(*AlternateSurface, *drawer, button_panel_shape, reverse ? 6 : 0, point, window, SHAPE_WIN_REL);
			} else if (phase == -2) {
				if (!reverse) {
					Draw_Shape(*AlternateSurface, *drawer, button_panel_shape, 6, point, window, SHAPE_WIN_REL);
				}
			}
		}
		if (animate_top_panel) {
			Point2D point = FUN_0072A9C0(&top_panel);
			int phase = Slide_Phase(step - order[top_panel_index]);
			if (phase == -1) {
				Draw_Shape(*AlternateSurface, *drawer, top_background_shape, !reverse, point, window, SHAPE_WIN_REL);
			} else if (phase == -2) {
				Draw_Shape(*AlternateSurface, *drawer, top_background_shape, reverse ? 1 : 0, point, window, SHAPE_WIN_REL);
			} else {
				point = FUN_0072A9C0(&top_background);
				Draw_Shape(*AlternateSurface, *drawer, top_background_shape, 1, point, window, SHAPE_WIN_REL);
				point = FUN_0072A9C0(&top_panel);
				Draw_Shape(*AlternateSurface, *drawer, top_panel_shape, phase * dir + top_panel_frame, point, window, SHAPE_WIN_REL);
			}
		}
		if (animate_buttons) {
			Point2D point = FUN_0072A9C0(&button_panel);
			int phase = Slide_Phase(step - order[button_panel_index]);
			if (phase == -2) {
				if (reverse) {
					Draw_Shape(*AlternateSurface, *drawer, button_panel_shape, 0, point, window, SHAPE_WIN_REL);
				}
			} else {
				Draw_Shape(*AlternateSurface, *drawer, button_panel_shape, phase * dir + button_panel_frame, point, window, SHAPE_WIN_REL);
			}
		}
		int k;
		for (k = 0; k < buttons; k++) {
			Point2D point(button_row.X, k * button_row.Height + top);
			int phase = Slide_Phase(step - order[k]);
			if (phase == -1) {
				Draw_Shape(*AlternateSurface, *button_convert, button_shape, reverse ? 10 : 1, point, window, SHAPE_WIN_REL);
			} else if (phase == -2) {
				Draw_Shape(*AlternateSurface, *button_convert, button_shape, reverse ? 1 : 10, point, window, SHAPE_WIN_REL);
			} else {
				Draw_Shape(*AlternateSurface, *button_convert, button_shape, phase * dir + button_frame, point, window, SHAPE_WIN_REL);
			}
		}
		for (k = buttons; k < last; k++) {
			Point2D point(button_row.X, k * button_row.Height + top);
			int phase = Slide_Phase(step - order[k]);
			if (phase == -1) {
				Draw_Shape(*AlternateSurface, *button_convert, button_shape, reverse ? 10 : 0, point, window, SHAPE_WIN_REL);
			} else if (phase == -2) {
				Draw_Shape(*AlternateSurface, *button_convert, button_shape, reverse ? 0 : 10, point, window, SHAPE_WIN_REL);
			} else {
				Draw_Shape(*AlternateSurface, *button_convert, button_shape, phase * dir + empty_row_frame, point, window, SHAPE_WIN_REL);
			}
		}
		if (any) {
			Point2D point(button_row.X, DAT_00B0FC28->Y - button_row.Height);
			int phase = Slide_Phase(step - order[count - 1]);
			if (phase == -1) {
				Draw_Shape(*AlternateSurface, *button_convert, button_shape, reverse ? 10 : 1, point, window, SHAPE_WIN_REL);
			} else if (phase == -2) {
				Draw_Shape(*AlternateSurface, *button_convert, button_shape, reverse ? 1 : 10, point, window, SHAPE_WIN_REL);
			} else {
				Draw_Shape(*AlternateSurface, *button_convert, button_shape, phase * dir + button_frame, point, window, SHAPE_WIN_REL);
			}
		}
		if (animate_main_screen) {
			Point2D point = FUN_0072A9C0(&main_screen);
			int phase = Slide_Phase(step - order[main_screen_index]);
			if (phase == -1) {
				if (!reverse) {
					if (VideoModeWidth >= DAT_007F5BE4) point.X += 0x50;
				}
				Draw_Shape(*AlternateSurface, *main_screen_convert, (reverse ? (ShapeSet const *)DAT_00B0FB34 : main_screen_shape), 0, point, window, SHAPE_WIN_REL);
			} else if (phase == -2) {
				if (reverse) {
					if (VideoModeWidth >= DAT_007F5BE4) point.X += 0x50;
				}
				Draw_Shape(*AlternateSurface, *main_screen_convert, (reverse ? main_screen_shape : (ShapeSet const *)DAT_00B0FB34), 0, point, window, SHAPE_WIN_REL);
			} else {
				if (VideoModeWidth >= DAT_007F5BE4) point.X += 0x50;
				Draw_Shape(*AlternateSurface, *main_screen_convert, main_screen_shape, phase * dir + main_screen_frame, point, window, SHAPE_WIN_REL);
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (reverse && step < first_visible_step) continue;
#if defined(YR_X64_DX11)
		if (step < replayUntil && step != recoverLast) continue;
#endif
#endif
#if defined(YR_X64_DX11)
		YR::Display::Copy_Menu_Frame(*VisibleSurface, *AlternateSurface, !ScenarioActive && !Session.FUN_0069BBE0(),
			to, from, animate_main_screen ? &main_destination : nullptr, animate_main_screen ? &main_source : nullptr);
		if (step == recoverLast) continue;
#else
		VisibleSurface->Lock();
		AlternateSurface->Lock();
		VisibleSurface->Blit_From(to, *AlternateSurface, from, false, true);
		if (animate_main_screen) {
			VisibleSurface->Blit_From(main_destination, *AlternateSurface, main_source, false, true);
		}
		AlternateSurface->Unlock();
		VisibleSurface->Unlock();
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		static_cast<DSurface *>(VisibleSurface)->Present_Window_Frame();
#endif
		Audio_Update();
		Sleep(30);
	}
#if defined(YR_X64_DX11)
	if (gpuSlide) YR::Display::Remove_Game_Menu_Item(slideItem);
#endif
	delete [] order;
	if (reverse) {
		VocClass::PlayGlobal(Rule->ShellButtonSlideSound, 1.0f, 0x2000);
		while (MouseCursor->Get_Mouse_State()) {
			MouseCursor->Show_Mouse();
		}
		SendMessageA(dialog, 0x4ec, 0, 0);
	} else {
		SendMessageA(dialog, 0x4ed, 0, 0);
	}
}

// FUNCTION: GAMEMD 0x00607FD0
void FUN_00607FD0(HWND dialog)
{
	OwnerDraw::WinData *data = Find_Data(dialog);
	if (data != NULL && data->HasFadeAnimation) {
		HWND item = GetDlgItem(dialog, 0x71a);
#if defined(YR_X64_DX11)
		const bool hold = item && data->DialogID == IDD_MAIN_MENU && YR::Display::Menu_Movie_Ready(dialog);
		if (hold) YR::Display::Hold_Menu_Movie_Frame(dialog, true);
#endif
		if (item != NULL) {
			SendMessage(item, 0x4e2, 0, 0);
		}
		OwnerDraw::DrawCampaignMenuTransition(dialog, false);
#if defined(YR_X64_DX11)
		if (hold) YR::Display::Hold_Menu_Movie_Frame(dialog, false);
#endif
		data->HasFadeAnimation = 0;
	}
}

bool __fastcall Main_Loop_Flag(void);
void __fastcall Windows_Message_Handler(void);
bool __fastcall FUN_00602490(HWND parent, HWND child);
namespace OwnerDraw {
BOOL CALLBACK ClassifyLayoutBand(HWND window, LPARAM lparam);
BOOL CALLBACK ResetControlDrawModeAndTimerProc(HWND window, LPARAM lparam);
BOOL CALLBACK InitCompactDialogControlsProc(HWND window, LPARAM lparam);
}

// FUNCTION: GAMEMD 0x00608070
bool FUN_00608070(HWND dialog)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExit::Quick_Exit_Requested()) return false;
#endif
	if (Session.FUN_0069BBE0()) {
		return false;
	}
	OwnerDraw::WinData *data = Get_Data(dialog);
	if (data == NULL) {
		return false;
	}
	bool armed = data->HasOpenAnimation && data->LayoutBand == 1;
	bool visible = IsWindowVisible(dialog) != 0;
	if (!armed || !visible) {
		return false;
	}
	VocClass::PlayGlobal(Rule->GUIMoveOutSound, 1.0f, 0x2000);
	bool wasEnabled = IsWindowEnabled(dialog) != 0;
	EnableWindow(dialog, FALSE);
	EnumChildWindows(dialog, FUN_00606800, 1);
	data = Get_Data(dialog);
	if (data == NULL) {
		return false;
	}
	data->HasFadeAnimation = 1;
	InvalidateRect(dialog, NULL, FALSE);
	DWORD start = GetTickCount();
	do {
		Windows_Message_Handler();
		if (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH || Session.NetOpen || Session.Suspended) {
			Call_Back();
		} else if (!Main_Loop_Flag() && Main_Loop()) {
			break;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExit::Quick_Exit_Requested()) break;
#endif
		int done = data->HasFadeAnimation == 0;
		if ((int)(GetTickCount() - start) > 5000 || done) {
			break;
		}
	} while (true);
	EnumChildWindows(dialog, FUN_00606800, 0);
	EnableWindow(dialog, wasEnabled);
	return true;
}

// FUNCTION: GAMEMD 0x00608260
bool RunOpenAnimationIfNeeded(HWND dialog)
{
	OwnerDraw::WinData *data = NULL;

	if (Session.FUN_0069BBE0()) {
		return false;
	}
	bool armed;
	{
		HWND key = dialog;
		if (!OwnerDraw::Dialogs.getPointer(key, &data) || data == NULL) {
			return false;
		}
		armed = data->HasOpenAnimation && data->LayoutBand == 1;
	}
	bool visible = IsWindowVisible(dialog) != 0;
	if (!armed || !visible) {
		return false;
	}
	VocClass::PlayGlobal(Rule->GUIMoveInSound, 1.0f, 0x2000);
	bool wasEnabled = IsWindowEnabled(dialog) != 0;
	EnableWindow(dialog, FALSE);
	EnumChildWindows(dialog, FUN_00606800, 1);
	OwnerDraw::DrawCampaignMenuTransition(dialog, true);
	EnumChildWindows(dialog, FUN_00606800, 0);
	EnableWindow(dialog, wasEnabled);
	InvalidateRect(dialog, NULL, FALSE);
	return true;
}

// FUNCTION: GAMEMD 0x00608380
void FUN_00608380(HWND dialog)
{
	OwnerDraw::WinData *data = NULL;

	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		data->HasOpenAnimation = 1;
	}
}

// FUNCTION: GAMEMD 0x006083E0
void FUN_006083E0(HWND dialog)
{
	OwnerDraw::WinData *data = NULL;

	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		data->HasOpenAnimation = 0;
	}
}

// FUNCTION: GAMEMD 0x00608440
void FUN_00608440(HWND dialog)
{
	OwnerDraw::WinData *data = NULL;

	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		data->Unknown_0D4 = 1;
	}
}

// FUNCTION: GAMEMD 0x006084A0
void FUN_006084A0(HWND dialog)
{
	OwnerDraw::WinData *data = NULL;

	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		data->Unknown_0D4 = 0;
	}
}

extern int DAT_007F5BE0;
extern int DAT_007F5BE4;
extern int WideScreenThreshold;

inline int Get_Layout_Dialog_Type(HWND dialog)
{
	OwnerDraw::WinData *data = NULL;
	HWND key = dialog;

	OwnerDraw::Dialogs.getPointer(key, &data);
	if (data != NULL) {
		return data->DialogID;
	}
	return 0;
}

// FUNCTION: GAMEMD 0x00608500
bool __fastcall FUN_00608500(HWND parent, HWND child, Rect *out)
{
	Rect *rect = NULL;
	int type;

	type = Get_Layout_Dialog_Type(parent);
	int id = GetDlgCtrlID(child);
	if (type == 0x94) {
		if (VideoModeWidth >= DAT_007F5BE4) {
			if (id == 0x6ea) {
				rect = new Rect(0x8d, 0x3a, 0x15c, 0x88);
			} else if (id == 0x6ec) {
				rect = new Rect(0x8d, 0x16c, 0x15c, 0x88);
			} else if (id == 0x50f) {
				rect = new Rect(0xb1, 0x109, 0x110, 0x16);
			} else if (id == 0x71e) {
				rect = new Rect(0xb1, 0x123, 0x8d, 0x14);
			} else if (id == 0x670) {
				rect = new Rect(0x135, 0x123, 0x8d, 0x14);
			} else if (id == 0x7a7) {
				rect = new Rect(0xa, 0xc6, 0x262, 0x14);
			} else if (id == 0x7a8) {
				rect = new Rect(0xa, 0x1f9, 0x262, 0x14);
			}
		}
	} else if (type == 0x103) {
		if (id == 0x72b) {
			int side = Scen->PlayerSideIndex;
			if (VideoModeWidth >= DAT_007F5BE4) {
				if (side == 0) {
					rect = new Rect(0x68, 0x8e, 0x1a8, 0xdc);
				} else if (side == 1) {
					rect = new Rect(0x67, 0x82, 0x1a8, 0xe6);
				} else {
					rect = new Rect(0x67, 0x82, 0x1a8, 0xe6);
				}
			} else {
				if (side == 0) {
					rect = new Rect(0x18, 0x8e, 0x1a8, 0xdc);
				} else if (side == 1) {
					rect = new Rect(0x17, 0x82, 0x1a8, 0xe6);
				} else {
					rect = new Rect(0x17, 0x82, 0x1a8, 0xe6);
				}
			}
		}
	} else if (type == 0xbc7) {
		if (id == 0x72b) {
			int side = Scen->PlayerSideIndex;
			if (VideoModeWidth >= DAT_007F5BE4) {
				if (side == 0) {
					rect = new Rect(0x68, 0x8e, 0x1a8, 0xdc);
				} else if (side == 1) {
					rect = new Rect(0x67, 0x82, 0x1a8, 0xe6);
				} else {
					rect = new Rect(0x67, 0x82, 0x1a8, 0xe6);
				}
			} else {
				if (side == 0) {
					rect = new Rect(0x18, 0x8e, 0x1a8, 0xdc);
				} else if (side == 1) {
					rect = new Rect(0x17, 0x82, 0x1a8, 0xe6);
				} else {
					rect = new Rect(0x17, 0x82, 0x1a8, 0xe6);
				}
			}
		}
	} else if (type == 0xbc) {
		if (id == 0x72f) {
			if (VideoModeWidth == DAT_007F5BE0) {
				rect = new Rect(0x34, 0x4e, 0x18c, 0x8f);
			} else if (VideoModeWidth == DAT_007F5BE4 || VideoModeWidth == WideScreenThreshold) {
				rect = new Rect(0x3c, 0x62, 0x21c, 0x8f);
			}
		} else if (id == 0x732) {
			if (VideoModeWidth == DAT_007F5BE0) {
				rect = new Rect(0x6e, 0xd7, 0x10a, 0x15);
			} else if (VideoModeWidth == DAT_007F5BE4 || VideoModeWidth == WideScreenThreshold) {
				rect = new Rect(0xb4, 0xd7, 0x10a, 0x16);
			}
		} else if (id == 0x78e) {
			if (VideoModeWidth == DAT_007F5BE0) {
				rect = new Rect(0x50, 0xbe, 0x4b, 0x14);
			} else if (VideoModeWidth == DAT_007F5BE4 || VideoModeWidth == WideScreenThreshold) {
				rect = new Rect(0xaa, 0xbe, 0x4b, 0x14);
			}
		} else if (id == 0x78d) {
			if (VideoModeWidth == DAT_007F5BE0) {
				rect = new Rect(0xe4, 0xbe, 0x4b, 0x14);
			} else if (VideoModeWidth == DAT_007F5BE4 || VideoModeWidth == WideScreenThreshold) {
				rect = new Rect(0x127, 0xbe, 0x4b, 0x14);
			}
		} else if (id == 0x78c) {
			if (VideoModeWidth == DAT_007F5BE0) {
				rect = new Rect(0x15a, 0xbe, 0x4b, 0x14);
			} else if (VideoModeWidth == DAT_007F5BE4 || VideoModeWidth == WideScreenThreshold) {
				rect = new Rect(0x1ae, 0xbe, 0x4b, 0x14);
			}
		}
	} else if (type == 0xbd) {
		if (id == 0x72f) {
			if (VideoModeWidth == DAT_007F5BE0) {
				rect = new Rect(0x34, 0x4e, 0x18c, 0x8f);
			} else if (VideoModeWidth == DAT_007F5BE4 || VideoModeWidth == WideScreenThreshold) {
				rect = new Rect(0x3c, 0x62, 0x21c, 0x8f);
			}
		} else if (id == 0x732) {
			if (VideoModeWidth == DAT_007F5BE0) {
				rect = new Rect(0x6e, 0xd7, 0x10a, 0x15);
			} else if (VideoModeWidth == DAT_007F5BE4 || VideoModeWidth == WideScreenThreshold) {
				rect = new Rect(0xb4, 0xd7, 0x10a, 0x16);
			}
		} else if (id == 0x78e) {
			if (VideoModeWidth == DAT_007F5BE0) {
				rect = new Rect(0x50, 0xbe, 0x4b, 0x14);
			} else if (VideoModeWidth == DAT_007F5BE4 || VideoModeWidth == WideScreenThreshold) {
				rect = new Rect(0xaa, 0xbe, 0x4b, 0x14);
			}
		} else if (id == 0x78d) {
			if (VideoModeWidth == DAT_007F5BE0) {
				rect = new Rect(0xe4, 0xbe, 0x4b, 0x14);
			} else if (VideoModeWidth == DAT_007F5BE4 || VideoModeWidth == WideScreenThreshold) {
				rect = new Rect(0x127, 0xbe, 0x4b, 0x14);
			}
		} else if (id == 0x78c) {
			if (VideoModeWidth == DAT_007F5BE0) {
				rect = new Rect(0x15a, 0xbe, 0x4b, 0x14);
			} else if (VideoModeWidth == DAT_007F5BE4 || VideoModeWidth == WideScreenThreshold) {
				rect = new Rect(0x1ae, 0xbe, 0x4b, 0x14);
			}
		}
	} else if (type == 0xc2) {
		if (id == 0x72f) {
			if (VideoModeWidth == DAT_007F5BE0) {
				rect = new Rect(0x34, 0x4e, 0x18c, 0x8f);
			} else if (VideoModeWidth == DAT_007F5BE4 || VideoModeWidth == WideScreenThreshold) {
				rect = new Rect(0x3c, 0x62, 0x21c, 0x8f);
			}
		} else if (id == 0x732) {
			if (VideoModeWidth == DAT_007F5BE0) {
				rect = new Rect(0x6e, 0xd7, 0x10a, 0x16);
			} else if (VideoModeWidth == DAT_007F5BE4 || VideoModeWidth == WideScreenThreshold) {
				rect = new Rect(0xb4, 0xd7, 0x10a, 0x15);
			}
		} else if (id == 0x78e) {
			if (VideoModeWidth == DAT_007F5BE0) {
				rect = new Rect(0x50, 0xbe, 0x4b, 0x14);
			} else if (VideoModeWidth == DAT_007F5BE4 || VideoModeWidth == WideScreenThreshold) {
				rect = new Rect(0xaa, 0xbe, 0x4b, 0x14);
			}
		} else if (id == 0x78d) {
			if (VideoModeWidth == DAT_007F5BE0) {
				rect = new Rect(0xe4, 0xbe, 0x4b, 0x14);
			} else if (VideoModeWidth == DAT_007F5BE4 || VideoModeWidth == WideScreenThreshold) {
				rect = new Rect(0x127, 0xbe, 0x4b, 0x14);
			}
		} else if (id == 0x78c) {
			if (VideoModeWidth == DAT_007F5BE0) {
				rect = new Rect(0x15a, 0xbe, 0x4b, 0x14);
			} else if (VideoModeWidth == DAT_007F5BE4 || VideoModeWidth == WideScreenThreshold) {
				rect = new Rect(0x1ae, 0xbe, 0x4b, 0x14);
			}
		}
	} else if (type == 0xc9) {
		if (id == 0x72f) {
			if (VideoModeWidth == DAT_007F5BE0) {
				rect = new Rect(0x34, 0x4e, 0x18c, 0x8f);
			} else if (VideoModeWidth == DAT_007F5BE4 || VideoModeWidth == WideScreenThreshold) {
				rect = new Rect(0x3c, 0x62, 0x21c, 0x8f);
			}
		} else if (id == 0x732) {
			if (VideoModeWidth == DAT_007F5BE0) {
				rect = new Rect(0x6e, 0xd7, 0x10a, 0x15);
			} else if (VideoModeWidth == DAT_007F5BE4 || VideoModeWidth == WideScreenThreshold) {
				rect = new Rect(0xb4, 0xd7, 0x10a, 0x16);
			}
		} else if (id == 0x78e) {
			if (VideoModeWidth == DAT_007F5BE0) {
				rect = new Rect(0x50, 0xbe, 0x4b, 0x14);
			} else if (VideoModeWidth == DAT_007F5BE4 || VideoModeWidth == WideScreenThreshold) {
				rect = new Rect(0xaa, 0xbe, 0x4b, 0x14);
			}
		} else if (id == 0x78d) {
			if (VideoModeWidth == DAT_007F5BE0) {
				rect = new Rect(0xe4, 0xbe, 0x4b, 0x14);
			} else if (VideoModeWidth == DAT_007F5BE4 || VideoModeWidth == WideScreenThreshold) {
				rect = new Rect(0x127, 0xbe, 0x4b, 0x14);
			}
		} else if (id == 0x78c) {
			if (VideoModeWidth == DAT_007F5BE0) {
				rect = new Rect(0x15a, 0xbe, 0x4b, 0x14);
			} else if (VideoModeWidth == DAT_007F5BE4 || VideoModeWidth == WideScreenThreshold) {
				rect = new Rect(0x1ae, 0xbe, 0x4b, 0x14);
			}
		}
	}
	if (rect != NULL) {
		*out = *rect;
		delete rect;
		return true;
	}
	return false;
}

// FUNCTION: GAMEMD 0x00608CD0
bool __fastcall FUN_00608CD0(HWND parent, HWND child)
{
	OwnerDraw::WinData *data = NULL;
	int type;

	if (OwnerDraw::Dialogs.getPointer(parent, &data) && data != NULL) {
		type = data->DialogID;
	} else {
		type = 0;
	}
	int id = GetDlgCtrlID(child);
	if ((type == 0x10c ||
			type == 0x94 ||
			type == 0xa3 ||
			type == 0x73 ||
			type == 0xd8 ||
			type == 0xbbb ||
			type == 0xf5 ||
			type == 0x105 ||
			type == 0xe2 ||
			type == 0xd5 ||
			type == 0x2b5 ||
			type == 0xb7 ||
			type == 0x2b4 ||
			type == 0xbc7 ||
			type == 0x101 ||
			type == 0x129 ||
			type == 0xbc6 ||
			type == 0xd7 ||
			type == 0x108 ||
			type == 0xbc ||
			type == 0xbd ||
			type == 0xbb ||
			type == 0xb5 ||
			type == 0xbba ||
			type == 0xff ||
			type == 0x6b ||
			type == 0x100 ||
			type == 0x102 ||
			type == 0xb8 ||
			type == 0xd6 ||
			type == 0x103 ||
			type == 0x125 ||
			type == 0xe7 ||
			type == 0x116 ||
			type == 0xc2 ||
			type == 0xc9 ||
			type == 0x11d ||
			type == 0x11c ||
			type == 0x114 ||
			type == 0x2bc ||
			type == 0x113 ||
			type == 0x109 ||
			type == 0x10f ||
			type == 0x117 ||
			type == 0xe6 ||
			type == 0xf3 ||
			type == 0xf4 ||
			type == 0x10e ||
			type == 0x112) && id == 0x694) {
		return true;
	}
	if ((type == 0x94 ||
			type == 0xd8 ||
			type == 0xf5 ||
			type == 0xe2 ||
			type == 0xd5 ||
			type == 0x101 ||
			type == 0x129 ||
			type == 0xd7 ||
			type == 0xbb ||
			type == 0x100 ||
			type == 0xd6 ||
			type == 0x125 ||
			type == 0x122 ||
			type == 0x112 ||
			type == 0xe7 ||
			type == 0x116 ||
			type == 0x11d ||
			type == 0x11c ||
			type == 0xfe ||
			type == 0x10f ||
			type == 0x117 ||
			type == 0x114 ||
			type == 0xe6 ||
			type == 0xf3 ||
			type == 0xf4 ||
			type == 0x2bc ||
			type == 0x10e ||
			type == 0x108 ||
			type == 0xbc6 ||
			type == 0xbc7) && id == 0x71c) {
		return true;
	}
	if ((type == 0xbc ||
			type == 0xbd ||
			type == 0x102 ||
			type == 0xc2 ||
			type == 0xc9 ||
			type == 0xbc6 ||
			type == 0x105 ||
			type == 0x6b ||
			type == 0x113) && id == 0x468) {
		return true;
	}
	if (type == 0xe2) {
		return id == 0x686 ||
			id == 0x578 ||
			id == 0x55c ||
			id == 0x683 ||
			id == 0x55f ||
			id == 0x684;
	}
	if (type == 0x101) {
		return id == 0x68e ||
			id == 0x68d ||
			id == 0x68f;
	}
	if (type == 0x129) {
		return id == 0x745;
	}
	if (type == 0x100) {
		return id == 0x689 ||
			id == 0x688 ||
			id == 0x579;
	}
	if (type == 0x94) {
		return id == 0x40e;
	}
	if (type == 0xb7) {
		return id == 0x40f;
	}
	if (type == 0x2b4) {
		return id == 0x6c7;
	}
	if (type == 0x2b5) {
		return id == 0x6c8;
	}
	if (type == 0x105) {
		return id == 0x6c4 ||
			id == 0x6c2 ||
			id == 0x6c3 ||
			id == 0x6c5;
	}
	if (type == 0x102) {
		return id == 0x6ec ||
			id == 0x5aa ||
			id == 0x5a8 ||
			id == 0x617;
	}
	if (type == 0xb5) {
		return id == 0x522 ||
			id == 0x521 ||
			id == 0x51e ||
			id == 0x51f ||
			id == 0x520;
	}
	if (type == 0xbba) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (id == IDC_SAVE_GAME) return true;
#endif
		return id == 0x522 ||
			id == 0x521;
	}
	if (type == 0xbbb) {
		return id == 0x52c ||
			id == 0x52d;
	}
	if (type == 0xd5) {
		return id == 0x5ce ||
			id == 0x5cd;
	}
	if (type == 0xfb) {
		return id == 0x6 ||
			id == 0x1;
	}
	if (type == 0xd8) {
		return id == 0x6cb;
	}
	if (type == 0xd7) {
		return id == 0x1;
	}
	if (type == 0xbc || type == 0xc2) {
		return id == 0x6ec ||
			id == 0x588 ||
			id == 0x5aa ||
			id == 0x5a8 ||
			id == 0x5c2;
	}
	if (type == 0xbd || type == 0xc9) {
		return id == 0x59f ||
			id == 0x6ec ||
			id == 0x5a8 ||
			id == 0x5c2;
	}
	if (type == 0xbb) {
		return id == 0x6cd ||
			id == 0x6cc ||
			id == 0x6ce;
	}
	if (type == 0xb6) {
		return id == 0x6c9 ||
			id == 0x712 ||
			id == 0x524;
	}
	if (type == 0x6b) {
		return id == 0x583 ||
			id == 0x6c5;
	}
	if (type == 0xbc6) {
		return id == 0x6d1 ||
			id == 0x6ec ||
			id == 0x5a8;
	}
	if (type == 0x10f || type == 0x11d) {
		return id == 0x539 ||
			id == 0x6ec ||
			id == 0x6eb;
	}
	if (type == 0x109) {
		return id == 0x1 ||
			id == 0x625 ||
			id == 0x53b;
	}
	if (type == 0x10e || type == 0x11c) {
		return id == 0x6e0 ||
			id == 0x6e1 ||
			id == 0x6e2 ||
			id == 0x6e4 ||
			id == 0x771 ||
			id == 0x55f;
	}
	if (type == 0x114) {
		return id == 0x687 ||
			id == 0x6ec ||
			id == 0x6eb ||
			id == 0x688 ||
			id == 0x7a3;
	}
	if (type == 0x113) {
		return id == 0x61f ||
			id == 0x688 ||
			id == 0x7a3 ||
			id == 0x7a6 ||
			id == 0x689 ||
			id == 0x62d ||
			id == 0x62b ||
			id == 0x53d ||
			id == 0x5c2;
	}
	if (type == 0x2bc) {
		return id == 0x1 ||
			id == 0x63a;
	}
	if (type == 0x116) {
		return id == 0x62b ||
			id == 0x62d ||
			id == 0x5c2 ||
			id == 0x702 ||
			id == 0x703;
	}
	if (type == 0xff) {
		return id == 0x521 ||
			id == 0x522;
	}
	if (type == 0x122) {
		return id == 0x1;
	}
	if (type == 0x112) {
		return id == 0x1;
	}
	if (type == 0xe7) {
		return id == 0x1 ||
			id == 0x576;
	}
	if (type == 0xfe) {
		return id == 0x1;
	}
	if (type == 0xe6 || type == 0xf3 || type == 0xf4) {
		return id == 0x1;
	}
	return false;
}

// FUNCTION: GAMEMD 0x006096A0
bool FUN_006096A0(HWND parent, HWND child)
{
	if ((GetWindowLong(child, GWL_STYLE) & BS_OWNERDRAW) == BS_OWNERDRAW) {
		HWND key = child;
		OwnerDraw::WinData *data = NULL;
		OwnerDraw::Dialogs.getPointer(key, &data);
		if (data != NULL && data->ControlType == 0) {
			return FUN_00608CD0(parent, child);
		}
	}
	return false;
}

// FUNCTION: GAMEMD 0x00609730
bool FUN_00609730(HWND dialog, HWND control)
{
	OwnerDraw::WinData *data = NULL;
	int type;

	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		type = data->DialogID;
	} else {
		type = 0;
	}
	int id = GetDlgCtrlID(control);
	if (type == 0xe2) {
		return id == 0x3ee;
	}
	if (type == 0x73 || type == 0x10c || type == 0x103) {
		return id == 0x423;
	}
	if (type == 0x108 || type == 0xbc7) {
		return id == 0x6d1;
	}
	if (type == 0x94 || type == 0xb6 || type == 0xa3 || type == 0xd8 || type == 0xbbb ||
		type == 0xf5 || type == 0xd5 || type == 0x2b5 || type == 0xb7 || type == 0x2b4 ||
		type == 0x101 || type == 0x129 || type == 0xb5 || type == 0xbba || type == 0x100 ||
		type == 0xb8 || type == 0xd6 || type == 0x125 || type == 0x116 || type == 0x11d ||
		type == 0x11c || type == 0x113 || type == 0x109 || type == 0x10f || type == 0x114 ||
		type == 0x10e) {
		return id == 0x686;
	}
	if (type == 0x102 || type == 0x105 || type == 0x6b || type == 0xbb || type == 0x117 || type == 0xbc6) {
		return id == 0x5c0;
	}
	if (type == 0xbc || type == 0xbd || type == 0xea || type == 0xd7 || type == 0xc2 ||
		type == 0xc9 || type == 0x2bc || type == 0xe7 || type == 0xe6 || type == 0xf3 ||
		type == 0xf4 || type == 0x122 || type == 0x112 || type == 0xfe || type == 0xfc) {
		return id == 2;
	}
	if (type == 0xd4) {
		return id == 1;
	}
	if (type == 0xfb) {
		return id == 7;
	}
	if (type == 0xff) {
		return id == 0x675;
	}
	return false;
}

// FUNCTION: GAMEMD 0x00609AA0
bool FUN_00609AA0(HWND parent, HWND child)
{
	if (Is_Plain_Control(child)) {
		return FUN_00609730(parent, child);
	}
	return false;
}

// FUNCTION: GAMEMD 0x00609B30
bool FUN_00609B30(HWND dialog, HWND control)
{
	OwnerDraw::WinData *data = Find_Data(dialog);
	int type = data ? data->DialogID : 0;
	int id = GetDlgCtrlID(control);
	if (Is_Owner_Draw_Message(type) && id == 0x695) {
		return true;
	}
	return false;
}

// FUNCTION: GAMEMD 0x00609BC0
bool FUN_00609BC0(HWND parent, HWND child)
{
	if (Session.FUN_0069BBE0()) {
		return false;
	}
	if (FUN_006096A0(parent, child)) {
		return true;
	}
	if (Is_Plain_Control(child) && FUN_00609730(parent, child)) {
		return true;
	}
	return false;
}

// FUNCTION: GAMEMD 0x00609CF0
bool FUN_00609CF0(HWND parent, HWND child)
{
	if (!Session.FUN_0069BBE0()) {
		return false;
	}
	if (FUN_006096A0(parent, child)) {
		return true;
	}
	if (Is_Plain_Control(child) && FUN_00609730(parent, child)) {
		return true;
	}
	return false;
}

// FUNCTION: GAMEMD 0x00609E20
bool FUN_00609E20(HWND dialog, HWND control)
{
	OwnerDraw::WinData *data = NULL;
	int type;

	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		type = data->DialogID;
	} else {
		type = 0;
	}
	int id = GetDlgCtrlID(control);
	if (type == 0x10d) {
		return id == 0x5c1 || id == 0x5c0;
	}
	if (type == 0xd9) {
		return id == 0x5c1 || id == 0x6ca;
	}
	if (type == 0xa3) {
	#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		return id == 0x4cf || YR::Input::Hotkey_Content_Button(id);
	#else
		return id == 0x4cf || id == 0x4d0;
	#endif
	}
	if (type == 0x105) {
		return id == 0x620 || id == 0x621;
	}
	if (type == 0xf0) {
		return id == 0x5c0;
	}
	if (type == 0xce) {
		return id == 0x5ae;
	}
	if (type == 0x120) {
		return id == 0x5ae || id == 2;
	}
	if (type == 0x121) {
		return id == 0x5ae || id == 0x5af || id == 2;
	}
	if (type == 0xea) {
		return id == 0x640 || id == 0x642 || id == 0x641 || id == 0x643 || id == 0x644 || id == 0x645 || id == 0x646 || id == 0x647;
	}
	if (type == 0xb8) {
		return id == 0x531 || id == 0x535;
	}
	if (type == 0x11f) {
		return id == 0x5c0;
	}
	if (type == 0x115) {
		return id == 0x702 || id == 0x686;
	}
	if (type == 0xd3) {
		return id == 2;
	}
	if (type == 0xcf) {
		return id == 0x5c2 || id == 2;
	}
	if (type == 0xc3) {
		return id == 1 || id == 2;
	}
	if (type == 0x11b) {
		return id == 0x5c2 || id == 0x686;
	}
	if (type == 0xe1) {
		return id == 1 || id == 2;
	}
	if (type == 0x11e) {
		return id == 0x5c2 || id == 0x686;
	}
	if (type == 0xc4) {
		return id == 0x58d || id == 0x58e;
	}
	if (type == 0xd0) {
		return id == 1;
	}
	if (type == 0xfc) {
		return id == 1 || id == 2;
	}
	if (type == 0x126) {
		return id == 6 || id == 7;
	}
	return false;
}

// FUNCTION: GAMEMD 0x0060A100
bool FUN_0060A100(HWND dialog, HWND control)
{
	OwnerDraw::WinData *data = Find_Data(dialog);
	int type = data ? data->DialogID : 0;
	int id = GetDlgCtrlID(control);
	if (type == 0xe2) {
		return id == 0x71d;
	}
	return false;
}

int DAT_00AC1CAC;
int DAT_00AC4894;

// FUNCTION: GAMEMD 0x0060A180
BOOL CALLBACK FUN_0060A180(HWND window, LPARAM lparam)
{
	HWND parent = GetParent(window);
	OwnerDraw::WinData *data = NULL;

	if ((GetWindowLong(window, GWL_STYLE) & 0xb) == 0xb) {
		HWND key = window;
		if (OwnerDraw::Dialogs.getPointer(key, &data) && data != NULL && data->ControlType == 0) {
			if (FUN_00608CD0(parent, window) && IsWindowVisible(window)) {
				DAT_00AC1CAC++;
			}
		}
	}
	return TRUE;
}

// FUNCTION: GAMEMD 0x0060A230
int __fastcall FUN_0060A230(HWND dialog)
{
	DAT_00AC1CAC = 0;
	EnumChildWindows(dialog, FUN_0060A180, 0);
	return DAT_00AC1CAC;
}

// FUNCTION: GAMEMD 0x0060A250
BOOL CALLBACK FUN_0060A250(HWND window, LPARAM lparam)
{
	HWND parent = GetParent(window);
	OwnerDraw::WinData *data = NULL;

	if ((GetWindowLong(window, GWL_STYLE) & 0xb) == 0xb) {
		HWND key = window;
		if (OwnerDraw::Dialogs.getPointer(key, &data) && data != NULL && data->ControlType == 0) {
			if (FUN_00609730(parent, window) && IsWindowVisible(window)) {
				DAT_00AC4894++;
			}
		}
	}
	return TRUE;
}

// FUNCTION: GAMEMD 0x0060A300
int __fastcall FUN_0060A300(HWND dialog)
{
	DAT_00AC4894 = 0;
	EnumChildWindows(dialog, FUN_0060A250, 0);
	return DAT_00AC4894 >= 1;
}

namespace OwnerDraw {
// FUNCTION: GAMEMD 0x0060A330
// OwnerDraw::ClassifyLayoutBand
BOOL CALLBACK ClassifyLayoutBand(HWND window, LPARAM lparam)
{
	WinData *data = Find_Data(window);
	if (data != NULL) {
		HWND parent = GetParent(window);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Match only the stock button's artwork. Keep separate draw state.
		if (GetDlgCtrlID(window) == YR::PauseFooter::About && YR::PauseFooter::Button(parent) == window)
			window = GetDlgItem(parent, YR::PauseFooter::Controls);
#endif
		if (FUN_00609BC0(parent, window)) {
			data->LayoutBand = 1;
			return TRUE;
		}
		if (FUN_00609CF0(parent, window)) {
			data->LayoutBand = 2;
			return TRUE;
		}
		if (FUN_00609E20(parent, window)) {
			data->LayoutBand = 3;
		}
	}
	return TRUE;
}
}

// FUNCTION: GAMEMD 0x0060A5A0
void __fastcall FUN_0060A5A0(HWND dialog)
{
	EnumChildWindows(dialog, OwnerDraw::ClassifyLayoutBand, 0);
}

// FUNCTION: GAMEMD 0x0060AA50
void __fastcall FUN_0060AA50(HWND dialog)
{
	EnumChildWindows(dialog, OwnerDraw::ResetControlDrawModeAndTimerProc, 0);
}

namespace OwnerDraw {
// FUNCTION: GAMEMD 0x0060AA60
// OwnerDraw::SendTransitionCompleteToCustomTextChildProc
BOOL CALLBACK SendTransitionCompleteToCustomTextChildProc(HWND window, LPARAM lparam)
{
	HWND parent = GetParent(window);
	if (FUN_00602490(parent, window)) {
		SendMessage(window, 0x4ee, 0, 0);
	}
	return TRUE;
}
}

// FUNCTION: GAMEMD 0x0060AAA0
void __fastcall FUN_0060AAA0(HWND dialog)
{
	EnumChildWindows(dialog, OwnerDraw::SendTransitionCompleteToCustomTextChildProc, 0);
}

namespace OwnerDraw {
// FUNCTION: GAMEMD 0x0060AAB0
// OwnerDraw::InitCompactDialogControlsProc
BOOL CALLBACK InitCompactDialogControlsProc(HWND window, LPARAM lparam)
{
	HWND parent = GetParent(window);
	WinData *data = Find_Data(window);
	if (data != NULL) {
		data->ExtraWidth = Control_Sound_Slot(parent, window);
		data->alpha = FUN_00603AA0(parent, window);
	}
	return TRUE;
}
}

// FUNCTION: GAMEMD 0x0060AF40
void __fastcall FUN_0060AF40(HWND dialog)
{
	EnumChildWindows(dialog, OwnerDraw::InitCompactDialogControlsProc, 0);
}

extern int DAT_007F5BE4;
extern int DAT_007F5BF0;

inline int Centre_Y(int span, bool compact)
{
	int offset = 0;
	if (!compact) {
		int half = (span - DAT_007F5BF0) / 2;
		offset = (((span - DAT_007F5BF0) / 2) < 0) ? 0 : half;
	}
	return offset;
}

// FUNCTION: GAMEMD 0x0060AF50
void __fastcall FUN_0060AF50(HWND window, Rect *rect)
{
	HWND parent = GetParent(window);
	bool compact = Session.FUN_0069BBE0();
	RECT frame;
	GetWindowRect(parent, &frame);
	int span = frame.right - frame.left;
	int dx = 0;
	if (!compact) {
		int hh = (span - DAT_007F5BE4) / 2;
		dx = (((span - DAT_007F5BE4) / 2) < 0) ? 0 : hh;
	}
	int spanY = frame.bottom - frame.top;
	int dy = 0;
	if (!compact) {
		int hv = (spanY - DAT_007F5BF0) / 2;
		dy = (((spanY - DAT_007F5BF0) / 2) < 0) ? 0 : hv;
	}
	MoveWindow(window, rect->X + dx, rect->Y + dy, rect->Width, rect->Height, FALSE);
	InvalidateRect(window, NULL, FALSE);
}

extern Rect *DAT_00B0FC28;
extern Rect *DAT_00B0FC50;
extern int SidebarWidth;

#include "msanim.h"
namespace OwnerDraw {
extern SHPStruct *SmallButtonAnimShape;
SHPStruct *SideButtonShape;
}
extern Rect *DAT_00B0FC24;
extern Rect *DAT_00B0FC4C;

extern Rect *DAT_00B0FC48;

// FUNCTION: GAMEMD 0x0060B000
void __fastcall FUN_0060B000(HWND window, Point2D const &size)
{
	HWND parent = GetParent(window);
	bool compact = Session.FUN_0069BBE0();
	RECT parent_rect;
	RECT rect;
	GetWindowRect(parent, &parent_rect);
	GetWindowRect(window, &rect);
	Rect area(parent_rect.left, parent_rect.top, parent_rect.right - parent_rect.left, parent_rect.bottom - parent_rect.top);
	int offset = 0;
	if (!compact) {
		offset = (area.Width - DAT_007F5BE4) / 2;
		offset = offset < 0 ? 0 : offset;
	}
	int frameHeight = parent_rect.bottom - parent_rect.top;
	int shift = 0;
	if (!compact) {
		shift = Centre_Y(frameHeight, compact);
		shift -= Centre_Y(size.Y, compact);
	}
	int x;
	int y;
	int width;
	int height;
	if (compact) {
		width = OwnerDraw::SideButtonShape->Get_Width();
		height = OwnerDraw::SideButtonShape->Get_Height();
		Rect *strip = DAT_00B0FC48;
		x = parent_rect.right - offset - parent_rect.left - 147;
		HWND dialog = GetParent(window);
		RECT parent2;
		RECT rect2;
		GetWindowRect(dialog, &parent2);
		GetWindowRect(window, &rect2);
		int top = rect2.top - parent2.top;
		y = ((rect2.bottom - parent2.top - top) / 2 - 198 + top) / 44 * height + strip->Y;
	} else {
		width = OwnerDraw::SmallButtonAnimShape->Get_Width();
		height = OwnerDraw::SmallButtonAnimShape->Get_Height();
		Rect *strip = DAT_00B0FC24;
		x = parent_rect.right - offset - parent_rect.left - 156;
		int top = strip->Y;
		int pos = rect.top - top - parent_rect.top + shift;
		int row = pos / strip->Height;
		int prod = strip->Height * row;
		int up = abs(strip->Height - pos + prod);
		int down = abs(pos - prod);
		y = (down < up ? row : row + 1) * strip->Height + top;
	}
	MoveWindow(window, x, y, width, height, FALSE);
}

static inline int Sidebar_Margin(HWND window, int width)
{
	OwnerDraw::WinData *data = Get_Data(window);
	if (data && data->ExtraWidth) {
		return data->ExtraWidth;
	}
	return (SidebarWidth - width) / 2;
}

// FUNCTION: GAMEMD 0x0060B1D0
void __fastcall FUN_0060B1D0(HWND window, Point2D const &size)
{
	HWND parent = GetParent(window);
	bool compact = Session.FUN_0069BBE0();
	RECT parent_rect;
	RECT rect;
	GetWindowRect(parent, &parent_rect);
	GetWindowRect(window, &rect);
	Rect area(parent_rect.left, parent_rect.top, parent_rect.right - parent_rect.left, parent_rect.bottom - parent_rect.top);
	int offset = 0;
	if (!compact) {
		int excess = (area.Width - DAT_007F5BE4) / 2;
		offset = excess < 0 ? 0 : excess;
	}
	int frameHeight = parent_rect.bottom - parent_rect.top;
	int shift = 0;
	if (!compact) {
		shift = MAX(0, (frameHeight - DAT_007F5BF0) / 2);
		shift -= MAX(0, (size.Y - DAT_007F5BF0) / 2);
	}
	int width = rect.right - rect.left;
	int height = rect.bottom - rect.top;
	MoveWindow(window, parent_rect.right - Sidebar_Margin(window, width) - width - offset - parent_rect.left, rect.top - parent_rect.top + shift, width, height, FALSE);
}

// FUNCTION: GAMEMD 0x0060B350
void __fastcall FUN_0060B350(HWND window)
{
	HWND parent = GetParent(window);
	bool compact = Session.FUN_0069BBE0();
	RECT frame;
	RECT own;
	GetWindowRect(parent, &frame);
	GetWindowRect(window, &own);
	int span = frame.right - frame.left;
	int dx = 0;
	if (!compact) {
		int half = (span - DAT_007F5BE4) / 2;
		dx = (((span - DAT_007F5BE4) / 2) < 0) ? 0 : half;
	}
	int w;
	int h;
	int x;
	int y;
	if (compact) {
		goto compact_button;
	}
	w = OwnerDraw::SmallButtonAnimShape->Get_Width();
	h = OwnerDraw::SmallButtonAnimShape->Get_Height();
	x = frame.right - dx - frame.left - 156;
	{
		int top = DAT_00B0FC24->Y;
		int height = DAT_00B0FC24->Height;
		y = top + ((DAT_00B0FC28->Y - top) / height - 1) * height;
	}
move_button:
	MoveWindow(window, x, y, w, h, FALSE);
	return;
compact_button:
	w = OwnerDraw::SideButtonShape->Get_Width();
	h = OwnerDraw::SideButtonShape->Get_Height();
	x = frame.right - dx - frame.left - 147;
	y = DAT_00B0FC4C->Y - h;
	goto move_button;
}

// FUNCTION: GAMEMD 0x0060B420
void __fastcall FUN_0060B420(HWND window)
{
	HWND parent = GetParent(window);
	bool compact = Session.FUN_0069BBE0();
	RECT client;
	RECT own;
	GetClientRect(parent, &client);
	GetWindowRect(window, &own);
	int span = client.right - client.left;
	int dx = 0;
	if (!compact) {
		int hh = (span - DAT_007F5BE4) / 2;
		dx = (((span - DAT_007F5BE4) / 2) < 0) ? 0 : hh;
	}
	int w = own.right - own.left;
	int h = own.bottom - own.top;
	int half = Sidebar_Margin(window, w);
	int x = client.right - half - w - dx - client.left;
	MoveWindow(window, x, compact ? DAT_00B0FC50->Y - h : DAT_00B0FC28->Y - h, w, h, FALSE);
}

// FUNCTION: GAMEMD 0x0060B550
void __fastcall FUN_0060B550(HWND window)
{
	HWND parent = GetParent(window);
	bool compact = Session.FUN_0069BBE0();
	RECT client;
	RECT own;
	GetClientRect(parent, &client);
	GetWindowRect(window, &own);
	int span = client.right - client.left;
	int dx = 0;
	if (!compact) {
		int hh = (span - DAT_007F5BE4) / 2;
		dx = (((span - DAT_007F5BE4) / 2) < 0) ? 0 : hh;
	}
	int spanY = client.bottom - client.top;
	int dy = 0;
	if (!compact) {
		int hv = (spanY - DAT_007F5BF0) / 2;
		dy = (((spanY - DAT_007F5BF0) / 2) < 0) ? 0 : hv;
	}
	int h = own.bottom - own.top;
	int w = own.right - own.left;
	MoveWindow(window, dx + client.left + 10, client.bottom - h - dy - 1, w, h, FALSE);
}

// FUNCTION: GAMEMD 0x0060B610
void __fastcall FUN_0060B610(HWND window)
{
	HWND parent = GetParent(window);
	bool compact = Session.FUN_0069BBE0();
	RECT client;
	RECT own;
	GetClientRect(parent, &client);
	GetWindowRect(window, &own);
	int span = client.right - client.left;
	int dx = 0;
	if (!compact) {
		int hh = (span - DAT_007F5BE4) / 2;
		dx = (((span - DAT_007F5BE4) / 2) < 0) ? 0 : hh;
	}
	int w = own.right - own.left;
	int h = own.bottom - own.top;
	int half = Sidebar_Margin(window, w);
	int x = client.right - half - w - dx - client.left;
	MoveWindow(window, x, compact ? DAT_00B0FC50->Height + DAT_00B0FC50->Y - h : DAT_00B0FC28->Height + DAT_00B0FC28->Y - h, w, h, FALSE);
}

namespace OwnerDraw {
HWND CurrentDialogHwnd;
}

// FUNCTION: GAMEMD 0x0060B740
void __fastcall FUN_0060B740(HWND window)
{
	HWND parent = GetParent(window);
	RECT frame;
	RECT own;
	GetWindowRect(parent, &frame);
	GetWindowRect(window, &own);
	MoveWindow(window, own.left - frame.left, own.top - frame.top, own.right - own.left, own.bottom - own.top, FALSE);
}

// FUNCTION: GAMEMD 0x0060B7A0
void __fastcall FUN_0060B7A0(HWND window)
{
	HWND parent = GetParent(window);
	if (Session.FUN_0069BBE0()) {
		RECT own;
		RECT frame;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!parent || !GetWindowRect(window, &own) || !GetClientRect(parent, &frame)) return;
		POINT origin{own.left, own.top};
		// MoveWindow positions a child relative to its parent's client area.
		if (!ScreenToClient(parent, &origin)) return;
#else
		GetWindowRect(window, &own);
		GetWindowRect(parent, &frame);
#endif
		int spanX = frame.right - frame.left;
		int dx = 0;
		if (spanX > DAT_007F5BE4) {
			int half = (spanX - DAT_007F5BE4) / 2;
			dx = (half < 0) ? 0 : half;
		} else if (spanX < DAT_007F5BE4) {
			dx = (spanX - DAT_007F5BE4) / 2;
		}
		int spanY = frame.bottom - frame.top;
		int dy = 0;
		if (spanY > DAT_007F5BF0) {
			int half = (spanY - DAT_007F5BF0) / 2;
			dy = (half < 0) ? 0 : half;
		} else if (spanY < DAT_007F5BF0) {
			dy = (spanY - DAT_007F5BF0) / 2;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		int x = origin.x + dx;
		int y = origin.y + dy;
#else
		int x = own.left + dx;
		int y = own.top + dy;
#endif
		int w = own.right - own.left;
		int h = own.bottom - own.top;
		if (x < 0) {
			x = 0;
		}
		if (y < 0) {
			y = 0;
		}
		MoveWindow(window, x, y, w, h, FALSE);
	}
}

// FUNCTION: GAMEMD 0x0060B880
bool __fastcall FUN_0060B880(HWND dialog, HWND control)
{
	OwnerDraw::WinData *data = Find_Data(dialog);
	int type = data ? data->DialogID : 0;
	GetDlgCtrlID(control);
	if (type == 0xb7 || type == 0x2b4 || type == 0xbbb || type == 0xf5 || type == 0x2b5 || type == 0xb8 ||
		type == 0xa3 || type == 0xb6 || type == 0x10c || type == 0x73 || type == 0xff || type == 0xea) {
		return true;
	}
	return false;
}


extern int DAT_007F5BEC;

inline bool Is_Multiplayer_Lobby(int type)
{
	return type == 0xc2 || type == 0xc9 || type == 0x113;
}

// FUNCTION: GAMEMD 0x0060B950
void __fastcall FUN_0060B950(HWND window)
{
	HWND parent = GetParent(window);
	RECT frame;
	RECT own;
	GetWindowRect(parent, &frame);
	GetWindowRect(window, &own);
	int x = own.left - frame.left;
	int y = own.top - frame.top;
	int w = own.right - own.left;
	int h = own.bottom - own.top;
	int type = FUN_0060D320(parent);
	int id = GetDlgCtrlID(window);
	int old_x = x;
	int old_y = y;
	int old_w = w;
	int old_h = h;
	if (Is_General_Dialog_Type(type) && id == 0x694) {
		if (Is_Flag_Control_A_Type(type)) {
			if (Has_Top_Panel_Animation(type)) {
				if (!Session.FUN_0069BBE0()) {
					y += 1;
				}
			} else {
				if (!Session.FUN_0069BBE0()) {
					y += 7;
					h += 1;
				}
			}
		} else if (Is_Owner_Draw_Subset_Message(type)) {
			if (!Is_Multiplayer_Lobby(type)) {
				y += 2;
			}
		}
	} else if (type == 0x102) {
		if (id == 0x50c) {
			y -= 1;
		} else if (id == 0x54e || id == 0x693 || id == 0x696 || id == 0x69a) {
			x -= 1;
		} else if (id == 0x6a0) {
			x += 1;
			w += 1;
		}
	} else if (type == 0xbb) {
		if (id == 0x540) {
			w -= 1;
		}
	} else if (type == 0xbc || type == 0xbd) {
		if (id == 0x53f) {
			w += 1;
		} else if (id == 0x54f) {
			y -= 1;
		} else if (id == 0x54e || id == 1000 || id == 0x54d || id == 0x69a) {
			x -= 1;
		} else if (id == 0x402) {
			y -= 1;
		}
	} else if (type == 0x103) {
		if (Is_Quick_Control_A(id)) {
			if (VideoModeWidth >= DAT_007F5BE4) {
				y += 10 - (DAT_007F5BF0 - DAT_007F5BEC) / 2;
			}
		}
	} else if (type == 0xbc7) {
	} else if (type == 0x108) {
		if (id == 0x793 || id == 0x794 || id == 0x792 || id == 0x795) {
			y += 1;
		}
		if (id == 0x797 || id == 0x796 || id == 0x798) {
			y += 2;
		}
		if (id == 0x790 || id == 0x791 || id == 0x78f || id == 0x792 || id == 0x793 || id == 0x794 || id == 0x795 || id == 0x796 || id == 0x797 || id == 0x798) {
			x += 1;
		}
	} else if (type == 0x113) {
		if (id == 0x768) {
			x += 1;
		} else if (id == 0x53f) {
			w -= 1;
		}
	} else if (type == 0x10e) {
		if (id == 0x79f) {
			x += 1;
		}
	}
	if (type == 0x102) {
		x += 0;
	}
	if (x != old_x || y != old_y || w != old_w || h != old_h) {
		MoveWindow(window, x, y, w, h, FALSE);
	}
}

// FUNCTION: GAMEMD 0x0060C0C0
BOOL CALLBACK FUN_0060C0C0(HWND window, LPARAM lparam)
{
	HWND parent = GetParent(window);
	if (OwnerDraw::CurrentDialogHwnd == parent) {
		Rect rect;
		rect.X = 0;
		rect.Y = 0;
		rect.Width = 0;
		rect.Height = 0;
		if (FUN_00608500(parent, window, &rect)) {
			FUN_0060AF50(window, &rect);
		} else if (FUN_006096A0(parent, window)) {
			FUN_0060B000(window, *(Point2D const *)lparam);
		} else if (FUN_00608CD0(parent, window)) {
			FUN_0060B1D0(window, *(Point2D const *)lparam);
		} else if (FUN_00609AA0(parent, window)) {
			FUN_0060B350(window);
		} else if (FUN_00609730(parent, window)) {
			FUN_0060B420(window);
		} else if (FUN_00609B30(parent, window)) {
			FUN_0060B550(window);
		} else if (FUN_0060A100(parent, window)) {
			FUN_0060B610(window);
		} else if (FUN_0060B880(parent, window)) {
			FUN_0060B7A0(window);
		} else {
			FUN_0060B740(window);
		}
		FUN_0060B950(window);
	}
	return TRUE;
}

namespace OwnerDraw {
// FUNCTION: GAMEMD 0x0060C4A0
// OwnerDraw::UpdateControlPosition
void __fastcall UpdateControlPosition(HWND dialog, LPARAM lparam)
{
	MoveWindow(dialog, 0, 0, VideoModeWidth, VideoModeHeight, FALSE);
	OwnerDraw::CurrentDialogHwnd = dialog;
	EnumChildWindows(dialog, FUN_0060C0C0, lparam);
}
}

// FUNCTION: GAMEMD 0x0060C4E0
ConvertClass *__fastcall FUN_0060C4E0(HWND dialog)
{
	OwnerDraw::WinData *data = NULL;
	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		return data->StaticShapeDrawer;
	}
	return 0;
}

namespace OwnerDraw {
// FUNCTION: GAMEMD 0x0060C540
// OwnerDraw::TrySetDialogLayoutBand1
bool __fastcall TrySetDialogLayoutBand1(HWND dialog)
{
	OwnerDraw::WinData *data = Get_Data(dialog);
	if (data == NULL) {
		return false;
	}
	int type = data->DialogID;
	bool match = type == 0x10c || type == 0x94 || type == 0xb6 || type == 0xa3 || type == 0x73 ||
		type == 0xd8 || type == 0xbbb || type == 0xf5 || type == 0x105 || type == 0xd5 ||
		type == 0xe2 || type == 0x2b5 || type == 0xb7 || type == 0x2b4 || type == 0x101 ||
		type == 0x129 || type == 0xbc6 || type == 0xbc7 || type == 0x10b || type == 0xd7 ||
		type == 0x108 || type == 0xbc || type == 0xbd || type == 0xbb || type == 0xb5 ||
		type == 0xbba || type == 0xff || type == 0xea || type == 0x6b || type == 0x100 ||
		type == 0x102 || type == 0xb8 || type == 0xd6 || type == 0x103 || type == 0xd4 ||
		type == 0x125 || type == 0x122 || type == 0x112 || type == 0xe7 || type == 0x116 ||
		Is_Multiplayer_Lobby(type) || type == 0xfe || type == 0x10f ||
		type == 0x11d || type == 0x11c || type == 0x117 || type == 0x114 || type == 0xe6 ||
		type == 0xf3 || type == 0xf4 || type == 0x2bc || type == 0x10e || type == 0xfb;
	if (match) {
		data->LayoutBand = 1;
		data->HasOpenAnimation = true;
	}
	return match;
}
}

namespace OwnerDraw {
// FUNCTION: GAMEMD 0x0060C7D0
// OwnerDraw::TrySetDialogLayoutBand2
bool __fastcall TrySetDialogLayoutBand2(HWND dialog)
{
	OwnerDraw::WinData *data = Find_Data(dialog);
	if (data == NULL) {
		return false;
	}
	int type = data->DialogID;
	bool match = type == 0x10d || type == 0xd9 || type == 0xf0 || type == 0xce || type == 0x120 || type == 0x121 ||
		type == 0x115 || type == 0xd3 || type == 0xcf || type == 0x11f || type == 0xc3 || type == 0x11b ||
		type == 0xe1 || type == 0x11e || type == 0xc4 || type == 0x130 || type == 0xd0 || type == 0xfc ||
		type == 0x126;
	if (match) {
		data->LayoutBand = 2;
	}
	return match;
}
}

// FUNCTION: GAMEMD 0x0060C8D0
unsigned char __fastcall FUN_0060C8D0(HWND dialog)
{
	OwnerDraw::WinData *data = Get_Data(dialog);
	if (data != NULL) {
		return data->HasButtonAnimation;
	}
	return 0;
}

// FUNCTION: GAMEMD 0x0060C930
bool __fastcall FUN_0060C930(HWND dialog)
{
	OwnerDraw::WinData *data = Find_Data(dialog);
	if (data == NULL) {
		return false;
	}
	data->HasButtonAnimation = Has_Button_Animation(data->DialogID);
	return data->HasButtonAnimation;
}

// FUNCTION: GAMEMD 0x0060C9D0
void __fastcall FUN_0060C9D0(HWND dialog)
{
	OwnerDraw::WinData *data = Get_Data(dialog);
	if (data != NULL) {
		data->HasButtonAnimation = 1;
	}
}

// FUNCTION: GAMEMD 0x0060CA30
void __fastcall FUN_0060CA30(HWND dialog)
{
	OwnerDraw::WinData *data = Get_Data(dialog);
	if (data != NULL) {
		data->HasButtonAnimation = 0;
	}
}

// FUNCTION: GAMEMD 0x0060CA90
unsigned char __fastcall FUN_0060CA90(HWND dialog)
{
	OwnerDraw::WinData *data = Get_Data(dialog);
	if (data != NULL) {
		return data->HasTopPanelAnimation;
	}
	return 0;
}

// FUNCTION: GAMEMD 0x0060CAF0
bool __fastcall FUN_0060CAF0(HWND dialog)
{
	OwnerDraw::WinData *data = Find_Data(dialog);
	if (data == NULL) {
		return false;
	}
	int type = data->DialogID;
	data->HasTopPanelAnimation = Has_Top_Panel_Animation(type);
	return data->HasTopPanelAnimation;
}

// FUNCTION: GAMEMD 0x0060CBA0
void __fastcall FUN_0060CBA0(HWND dialog)
{
	OwnerDraw::WinData *data = Get_Data(dialog);
	if (data != NULL) {
		data->HasTopPanelAnimation = 1;
	}
}

// FUNCTION: GAMEMD 0x0060CC00
void __fastcall FUN_0060CC00(HWND dialog)
{
	OwnerDraw::WinData *data = Get_Data(dialog);
	if (data != NULL) {
		data->HasTopPanelAnimation = 0;
	}
}

// FUNCTION: GAMEMD 0x0060CC60
unsigned char __fastcall FUN_0060CC60(HWND dialog)
{
	OwnerDraw::WinData *data = NULL;
	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		return data->HasMainScreenAnimation;
	}
	return 0;
}

// FUNCTION: GAMEMD 0x0060CCC0
bool __fastcall FUN_0060CCC0(HWND dialog)
{
	OwnerDraw::WinData *data = Find_Data(dialog);
	if (data == NULL) {
		return false;
	}
	data->HasMainScreenAnimation = Has_Main_Screen_Animation(data->DialogID);
	return data->HasMainScreenAnimation;
}

// FUNCTION: GAMEMD 0x0060CD50
unsigned char __fastcall FUN_0060CD50(HWND dialog)
{
	OwnerDraw::WinData *data = Get_Data(dialog);
	if (data != NULL) {
		return data->FlagD8;
	}
	return 0;
}

// FUNCTION: GAMEMD 0x0060CDB0
bool __fastcall FUN_0060CDB0(HWND dialog)
{
	OwnerDraw::WinData *data = Find_Data(dialog);
	if (data == NULL) {
		return false;
	}
	data->FlagD8 = Has_Flag_D8(data->DialogID);
	return data->FlagD8;
}

// FUNCTION: GAMEMD 0x0060CE40
SHPStruct *__fastcall FUN_0060CE40(HWND dialog)
{
	OwnerDraw::WinData *data = NULL;
	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		return data->DialogBackground;
	}
	return 0;
}

// FUNCTION: GAMEMD 0x0060CEA0
SHPStruct *__fastcall FUN_0060CEA0(HWND dialog)
{
	OwnerDraw::WinData *data = NULL;
	if (OwnerDraw::Dialogs.getPointer(dialog, &data) && data != NULL) {
		return data->DialogBackgroundEx;
	}
	return 0;
}

ConvertClass * __fastcall FUN_0072B9D0(void);
ConvertClass * __fastcall FUN_0072BBB0(void);
ConvertClass * __fastcall FUN_0072BD90(void);
ConvertClass * __fastcall FUN_0072BF70(void);
ConvertClass * __fastcall FUN_0072C150(void);
ConvertClass * __fastcall FUN_0072C330(void);
ConvertClass * __fastcall FUN_0072C510(void);
ConvertClass * __fastcall FUN_0072C6F0(void);
ConvertClass * __fastcall FUN_0072C8D0(void);
ConvertClass * __fastcall FUN_0072CAB0(void);
ConvertClass * __fastcall FUN_0072CE50(void);
ConvertClass * __fastcall FUN_0072D030(void);
ConvertClass * __fastcall FUN_0072D210(void);
ConvertClass * __fastcall FUN_0072D820(void);
ConvertClass * __fastcall FUN_0072DAE0(void);
extern SHPStruct * DAT_00B0F9E8;
extern SHPStruct * DAT_00B0FA04;
extern SHPStruct * DAT_00B0FA18;
extern SHPStruct * DAT_00B0FA30;
extern SHPStruct * DAT_00B0FA4C;
extern SHPStruct * DAT_00B0FA60;
extern SHPStruct * DAT_00B0FA64;
extern SHPStruct * DAT_00B0FA6C;
extern SHPStruct * DAT_00B0FA98;
extern SHPStruct * DAT_00B0FA9C;
extern SHPStruct * DAT_00B0FAAC;
extern SHPStruct * DAT_00B0FAB8;
extern SHPStruct * DAT_00B0FB0C;
extern SHPStruct * DAT_00B0FB1C;
extern SHPStruct * DAT_00B0FB2C;
extern SHPStruct *DAT_00B0FB34;
extern SHPStruct * DAT_00B0FB50;
extern SHPStruct * DAT_00B0FB54;

// FUNCTION: GAMEMD 0x0060CF00
void __fastcall FUN_0060CF00(HWND dialog)
{
	OwnerDraw::WinData *data = Get_Data(dialog);
	if (data == NULL) {
		return;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// These members move on x64 because WinData contains native pointers.
	const int type = data->DialogID;
	auto &drawer = data->StaticShapeDrawer;
	auto &background = data->DialogBackground;
	auto &background_ex = data->DialogBackgroundEx;
	if (type == 0x94) {
		drawer = FUN_0072DAE0();
		background = DAT_00B0FA6C;
		background_ex = DAT_00B0FA6C;
	} else if (type == 0x103) {
		drawer = FUN_0072D450();
		background = DAT_00B0FB34;
		background_ex = DAT_00B0FB34;
	} else if (type == 0x108) {
		drawer = FUN_0072D820();
		background = DAT_00B0FB1C;
		background_ex = DAT_00B0FB1C;
	} else if (type == 0xbc6) {
		drawer = FUN_0072D450();
		background = DAT_00B0FB34;
		background_ex = DAT_00B0FB34;
	} else if (type == 0xbc7) {
		drawer = FUN_0072D450();
		background = DAT_00B0FB34;
		background_ex = DAT_00B0FB34;
	} else if (type == 0x6b) {
		drawer = FUN_0072D210();
		background = DAT_00B0FB50;
		background_ex = DAT_00B0FAB8;
	} else if (type == 0x102 || type == 0xbc || type == 0xbd || type == 0xc2 || type == 0xc9) {
		drawer = FUN_0072D030();
		background = DAT_00B0FB50;
		background_ex = DAT_00B0FA18;
	} else if (type == 0x113) {
		drawer = FUN_0072CE50();
		background = DAT_00B0FB50;
		background_ex = DAT_00B0FAAC;
	} else if (type == 0x114) {
		drawer = FUN_0072CAB0();
		background = DAT_00B0FB50;
		background_ex = DAT_00B0FA60;
	} else if (type == 0x10e || type == 0x11c) {
		drawer = FUN_0072C8D0();
		background = DAT_00B0FB50;
		background_ex = DAT_00B0F9E8;
	} else if (type == 0x10f || type == 0x11d) {
		drawer = FUN_0072C6F0();
		background = DAT_00B0FB50;
		background_ex = DAT_00B0FB0C;
	} else if (type == 0xe6 || type == 0xf3 || type == 0xf4) {
		drawer = FUN_0072C510();
		background = DAT_00B0FB50;
		background_ex = DAT_00B0FA64;
	} else if (type == 0xe7) {
		drawer = FUN_0072C330();
		background = DAT_00B0FB50;
		background_ex = DAT_00B0FA30;
	} else if (type == 0x116) {
		drawer = FUN_0072C150();
		background = DAT_00B0FB50;
		background_ex = DAT_00B0FA4C;
	} else if (type == 0x117) {
		drawer = FUN_0072BF70();
		background = DAT_00B0FB50;
		background_ex = DAT_00B0FA9C;
	} else if (type == 0x112) {
		drawer = FUN_0072BD90();
		background = DAT_00B0FB50;
		background_ex = DAT_00B0FA98;
	} else if (type == 0x2bc) {
		drawer = FUN_0072BBB0();
		background = DAT_00B0FB50;
		background_ex = DAT_00B0FB2C;
	} else if (type == 0xd6) {
		drawer = FUN_0072B9D0();
		background = DAT_00B0FB50;
		background_ex = DAT_00B0FB54;
	} else {
		drawer = FUN_0072E280();
		background = DAT_00B0FB50;
		background_ex = DAT_00B0FA04;
	}
#else
	char *p = (char *)data;
	int type = *(int *)(p + 0x6c);
	if (type == 0x94) {
		*(ConvertClass **)(p + 0x74) = FUN_0072DAE0();
		*(SHPStruct **)(p + 0xe0) = DAT_00B0FA6C;
		*(SHPStruct **)(p + 0xe4) = DAT_00B0FA6C;
	} else if (type == 0x103) {
		*(int *)(p + 0x74) = (int)FUN_0072D450();
		*(int *)(p + 0xe0) = (int)DAT_00B0FB34;
		*(int *)(p + 0xe4) = (int)DAT_00B0FB34;
	} else if (type == 0x108) {
		*(ConvertClass **)(p + 0x74) = FUN_0072D820();
		*(SHPStruct **)(p + 0xe0) = DAT_00B0FB1C;
		*(SHPStruct **)(p + 0xe4) = DAT_00B0FB1C;
	} else if (type == 0xbc6) {
		*(int *)(p + 0x74) = (int)FUN_0072D450();
		*(int *)(p + 0xe0) = (int)DAT_00B0FB34;
		*(int *)(p + 0xe4) = (int)DAT_00B0FB34;
	} else if (type == 0xbc7) {
		*(int *)(p + 0x74) = (int)FUN_0072D450();
		*(int *)(p + 0xe0) = (int)DAT_00B0FB34;
		*(int *)(p + 0xe4) = (int)DAT_00B0FB34;
	} else if (type == 0x6b) {
		*(ConvertClass **)(p + 0x74) = FUN_0072D210();
		*(SHPStruct **)(p + 0xe0) = DAT_00B0FB50;
		*(SHPStruct **)(p + 0xe4) = DAT_00B0FAB8;
	} else if (type == 0x102 || type == 0xbc || type == 0xbd || type == 0xc2 || type == 0xc9) {
		*(ConvertClass **)(p + 0x74) = FUN_0072D030();
		*(SHPStruct **)(p + 0xe0) = DAT_00B0FB50;
		*(SHPStruct **)(p + 0xe4) = DAT_00B0FA18;
	} else if (type == 0x113) {
		*(ConvertClass **)(p + 0x74) = FUN_0072CE50();
		*(SHPStruct **)(p + 0xe0) = DAT_00B0FB50;
		*(SHPStruct **)(p + 0xe4) = DAT_00B0FAAC;
	} else if (type == 0x114) {
		*(ConvertClass **)(p + 0x74) = FUN_0072CAB0();
		*(SHPStruct **)(p + 0xe0) = DAT_00B0FB50;
		*(SHPStruct **)(p + 0xe4) = DAT_00B0FA60;
	} else if (type == 0x10e || type == 0x11c) {
		*(ConvertClass **)(p + 0x74) = FUN_0072C8D0();
		*(SHPStruct **)(p + 0xe0) = DAT_00B0FB50;
		*(SHPStruct **)(p + 0xe4) = DAT_00B0F9E8;
	} else if (type == 0x10f || type == 0x11d) {
		*(ConvertClass **)(p + 0x74) = FUN_0072C6F0();
		*(SHPStruct **)(p + 0xe0) = DAT_00B0FB50;
		*(SHPStruct **)(p + 0xe4) = DAT_00B0FB0C;
	} else if (type == 0xe6 || type == 0xf3 || type == 0xf4) {
		*(ConvertClass **)(p + 0x74) = FUN_0072C510();
		*(SHPStruct **)(p + 0xe0) = DAT_00B0FB50;
		*(SHPStruct **)(p + 0xe4) = DAT_00B0FA64;
	} else if (type == 0xe7) {
		*(ConvertClass **)(p + 0x74) = FUN_0072C330();
		*(SHPStruct **)(p + 0xe0) = DAT_00B0FB50;
		*(SHPStruct **)(p + 0xe4) = DAT_00B0FA30;
	} else if (type == 0x116) {
		*(ConvertClass **)(p + 0x74) = FUN_0072C150();
		*(SHPStruct **)(p + 0xe0) = DAT_00B0FB50;
		*(SHPStruct **)(p + 0xe4) = DAT_00B0FA4C;
	} else if (type == 0x117) {
		*(ConvertClass **)(p + 0x74) = FUN_0072BF70();
		*(SHPStruct **)(p + 0xe0) = DAT_00B0FB50;
		*(SHPStruct **)(p + 0xe4) = DAT_00B0FA9C;
	} else if (type == 0x112) {
		*(ConvertClass **)(p + 0x74) = FUN_0072BD90();
		*(SHPStruct **)(p + 0xe0) = DAT_00B0FB50;
		*(SHPStruct **)(p + 0xe4) = DAT_00B0FA98;
	} else if (type == 0x2bc) {
		*(ConvertClass **)(p + 0x74) = FUN_0072BBB0();
		*(SHPStruct **)(p + 0xe0) = DAT_00B0FB50;
		*(SHPStruct **)(p + 0xe4) = DAT_00B0FB2C;
	} else if (type == 0xd6) {
		*(ConvertClass **)(p + 0x74) = FUN_0072B9D0();
		*(SHPStruct **)(p + 0xe0) = DAT_00B0FB50;
		*(SHPStruct **)(p + 0xe4) = DAT_00B0FB54;
	} else {
		*(int *)(p + 0x74) = (int)FUN_0072E280();
		*(SHPStruct **)(p + 0xe0) = DAT_00B0FB50;
		*(SHPStruct **)(p + 0xe4) = DAT_00B0FA04;
	}
#endif
}

// FUNCTION: GAMEMD 0x0060D2C0
void __fastcall FUN_0060D2C0(HWND dialog, int id)
{
	OwnerDraw::WinData *data = Find_Data(dialog);
	if (data != NULL) {
		data->DialogID = id;
	}
}

// FUNCTION: GAMEMD 0x0060D320
int __fastcall FUN_0060D320(HWND dialog)
{
	OwnerDraw::WinData *data = Find_Data(dialog);
	return data ? data->DialogID : 0;
}

void __fastcall FUN_0052B9B0(HWND dialog);
namespace UI {
	HWND __fastcall BeginDialog(int resource, DLGPROC proc, int param);
	void __fastcall EndDialog(HWND window);
}

// FUNCTION: GAMEMD 0x0060D380
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR __fastcall FUN_0060D380(int resource, DLGPROC proc, bool focus)
{
	INT_PTR result = 0;
	HWND dialog = UI::BeginDialogWithContext(resource, proc, 0, &result);
	if (dialog != nullptr) {
#else
int __fastcall FUN_0060D380(int resource, DLGPROC proc, bool focus)
{
	int result;
	HWND dialog = UI::BeginDialog(resource, proc, 0);
	result = 0;
	if (dialog != NULL) {
		SetWindowLong(dialog, 8, (LONG)&result);
#endif
#if defined(YR_X64_DX11)
		OwnerDraw::Display_Dialog(dialog);
#else
		ShowWindow(dialog, 1);
		SetForegroundWindow(dialog);
		Keyboard->Clear();
#endif
		if (focus) {
			FUN_0052B9B0(dialog);
		}
		while (result == 0) {
			Windows_Message_Handler();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (GameExit::Quick_Exit_Requested()) {
				// Finish both score dialogs through EndDialog, not a forced window destroy.
				if (resource == 0x103 || resource == 0x108) result = IDOK;
				break;
			}
#endif
			if (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH || Session.NetOpen || Session.Suspended) {
				Call_Back();
			} else if (!Main_Loop_Flag() && Main_Loop()) {
				break;
			}
		}
		UI::EndDialog(dialog);
	}
	return result;
}

// FUNCTION: GAMEMD 0x0060D430
void FUN_0060D430(void)
{
}

// FUNCTION: GAMEMD 0x0060D440
void FUN_0060D440(void)
{
}

int DAT_00AC48CC;
namespace OwnerDraw { LRESULT CALLBACK ComboDropWindowHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam); }
LRESULT CALLBACK FUN_0060D520(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
namespace UI { void RegisterComboDropAndNewEditClasses(void); }

// FUNCTION: GAMEMD 0x0060D450
// UI::RegisterComboDropAndNewEditClasses
void UI::RegisterComboDropAndNewEditClasses(void)
{
	if (DAT_00AC48CC == 1) {
		return;
	}
	DAT_00AC48CC = 1;
	WNDCLASS wc;
	memset(&wc, 0, sizeof(wc));
	wc.style = CS_HREDRAW | CS_VREDRAW;
	wc.lpfnWndProc = OwnerDraw::ComboDropWindowHandler;
	wc.cbClsExtra = 0;
	wc.cbWndExtra = 0;
	wc.hInstance = ProgramInstance;
	wc.hIcon = NULL;
	wc.hCursor = NULL;
	wc.hbrBackground = NULL;
	wc.lpszMenuName = "ComboDropWin";
	wc.lpszClassName = "ComboDropWin";
	RegisterClass(&wc);
	memset(&wc, 0, sizeof(wc));
	wc.style = 0x83;
	wc.lpfnWndProc = FUN_0060D520;
	wc.cbClsExtra = 0;
	wc.cbWndExtra = 0;
	wc.hInstance = ProgramInstance;
	wc.hIcon = NULL;
	wc.hCursor = NULL;
	wc.hbrBackground = NULL;
	wc.lpszMenuName = NULL;
	wc.lpszClassName = "NewEdit";
	RegisterClass(&wc);
}

// FUNCTION: GAMEMD 0x0060D520
LRESULT CALLBACK FUN_0060D520(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	return DefWindowProc(window, message, wparam, lparam);
}

struct NewEditLink {
	const char *className;
	LONG style;
};

// FUNCTION: GAMEMD 0x0060F320
BOOL CALLBACK FUN_0060F320(HWND edit, LPARAM lparam)
{
	LONG style = GetWindowLong(edit, GWL_STYLE);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	SetWindowLongPtr(edit, GWLP_USERDATA, 0);
#else
	SetWindowLong(edit, GWL_USERDATA, 0);
#endif
	if ((style & WS_VISIBLE) && !(style & WS_DISABLED)) {
		char name[128];
		GetClassName(edit, name, sizeof(name));
		if (strcmp(name, "Edit") == 0) {
			HWND parent = GetParent(edit);
			RECT rect;
			RECT parent_rect;
			Get_Display_Rect(edit, &rect);
			Get_Display_Rect(parent, &parent_rect);
			int x = rect.left - parent_rect.left;
			int y = rect.top - parent_rect.top;
			DWORD flags = 0x40000110;
			if (style & WS_TABSTOP) {
				flags = 0x40010110;
			}
			HWND list = CreateWindowEx(0, "ListBox", NULL, flags, x, y, rect.right - rect.left, rect.bottom - rect.top, parent, NULL, ProgramInstance, NULL);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!list) return TRUE;
#endif
			NewEditLink *link = new NewEditLink;
			link->className = "NewEdit";
			link->style = GetWindowLong(edit, GWL_STYLE);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			SetLastError(ERROR_SUCCESS);
			if (!WindowData::Write_Pointer(list, GWLP_USERDATA, link) && GetLastError() != ERROR_SUCCESS) {
				delete link;
				DestroyWindow(list);
				return TRUE;
			}
#else
			SetWindowLong(list, GWL_USERDATA, (LONG)link);
#endif
			EnableWindow(edit, FALSE);
			ShowWindow(edit, SW_HIDE);
			EnableWindow(list, TRUE);
			ShowWindow(list, SW_SHOWNORMAL);
			LONG id = GetWindowLong(edit, GWL_ID);
			SetWindowLong(edit, GWL_ID, GetWindowLong(list, GWL_ID));
			SetWindowLong(list, GWL_ID, id);
		}
	}
	return TRUE;
}

namespace OwnerDraw {
BOOL CALLBACK SetUserData2(HWND window, LPARAM lparam);
BOOL CALLBACK InitializeCtrl(HWND window, LPARAM lparam);

// FUNCTION: GAMEMD 0x0060F4B0
// OwnerDraw::PrepareDialogChildControls
bool __fastcall PrepareDialogChildControls(HWND dialog, int mode)
{
	UI::RegisterComboDropAndNewEditClasses();
	CurrentDialogHwnd = dialog;
	EnumChildWindows(dialog, SetUserData2, 1);
	SetUserData2(dialog, 1);
	EnumChildWindows(dialog, FUN_0060F320, 1);
	EnumChildWindows(dialog, InitializeCtrl, mode);
	InitializeCtrl(dialog, mode);
	EnumChildWindows(dialog, SetUserData2, 0);
	SetUserData2(dialog, 0);
	return true;
}
}


void __fastcall FUN_0053E3C0(HWND window);
void ODCacheImages(void);
namespace OwnerDraw {
LRESULT CALLBACK ScrollBarHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK ListBoxHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK ComboBoxHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK TrackBarHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK StaticHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK SysTabHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK OwnerDrawButtonHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK AutoRadioButtonHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK DefaultHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

// FUNCTION: GAMEMD 0x0060F760
// OwnerDraw::SetUserData2
BOOL CALLBACK SetUserData2(HWND window, LPARAM lparam)
{
	WinData *data = NULL;
	if (!Dialogs.getPointer(window, &data)) {
		WinData temp;
		Dialogs.add(window, temp);
		Dialogs.getPointer(window, &data);
	}
	data->paintDisabled = lparam;
	return TRUE;
}


// FUNCTION: GAMEMD 0x0060F9A0
// OwnerDraw::InitializeCtrl
BOOL CALLBACK InitializeCtrl(HWND window, LPARAM lparam)
{
	char class_name[128];
	GetClassName(window, class_name, sizeof(class_name));
	LONG style = GetWindowLong(window, GWL_STYLE);
	RECT rect1;
	Get_Display_Rect(window, &rect1);
	RECT rect2;
	GetClientRect(window, &rect2);
	FUN_0053E3C0(window);
	Initialize();
	if (!PCXInitialized) {
		ODInitMasks();
		ODCacheImages();
		PCXInitialized = 1;
	}
	WNDPROC customProc = NULL;
	int controlType = 11;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	NewEditLink *link = WindowData::Read_Pointer<NewEditLink*>(window, GWLP_USERDATA);
#else
	NewEditLink *link = (NewEditLink *)GetWindowLong(window, GWL_USERDATA);
#endif
	if (link) {
		strcpy(class_name, link->className);
	}
	if (strcmp(class_name, "ScrollBar") == 0) {
		customProc = ScrollBarHandler;
		controlType = 8;
	} else if (strcmp(class_name, "ListBox") == 0) {
		customProc = ListBoxHandler;
		controlType = 4;
	} else if (strcmp(class_name, "ComboBox") == 0) {
		customProc = ComboBoxHandler;
		controlType = 3;
	} else if (strcmp(class_name, TRACKBAR_CLASS) == 0) {
		customProc = TrackBarHandler;
		controlType = 7;
	} else if (strcmp(class_name, PROGRESS_CLASS) == 0) {
		customProc = ProgressHandler;
		controlType = 6;
	} else if (strcmp(class_name, "NewEdit") == 0) {
		customProc = NewEditHandler;
		controlType = 1;
	} else if (strcmp(class_name, "Edit") == 0) {
		customProc = EditHandler;
		controlType = 1;
	} else if (strcmp(class_name, "Static") == 0) {
		customProc = StaticHandler;
		controlType = 2;
	} else if (strcmp(class_name, "SysTabControl32") == 0) {
		customProc = SysTabHandler;
		controlType = 10;
	} else if (strcmp(class_name, "Button") == 0) {
		if ((style & BS_GROUPBOX) == BS_GROUPBOX) {
			customProc = GroupBoxButtonHandler;
			controlType = 0;
		} else if ((style & BS_OWNERDRAW) == BS_OWNERDRAW) {
			customProc = OwnerDrawButtonHandler;
			controlType = 0;
		} else if ((style & BS_AUTOCHECKBOX) == BS_AUTOCHECKBOX) {
			customProc = CheckBoxButtonHandler;
			controlType = 0;
		} else {
			if ((style & BS_AUTORADIOBUTTON) == BS_AUTORADIOBUTTON) {
				customProc = AutoRadioButtonHandler;
			}
			controlType = 0;
		}
	} else if (strcmp(class_name, HOTKEY_CLASS) == 0) {
		customProc = HotkeyHandler;
		controlType = 9;
	} else {
		customProc = SysListViewHandler;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!DialogProcs.contains(window)) {
		auto originalProc = reinterpret_cast<WNDPROC>(WindowData::Write_Pointer(window, GWLP_WNDPROC, DefaultHandler));
		if (!originalProc) return TRUE;
		DialogProcs.add(window, originalProc);
	}
	if (!SubclassProcs.contains(window)) {
		SubclassProcs.add(window, customProc);
	}
#else
	WNDPROC originalProc = (WNDPROC)SetWindowLong(window, GWL_WNDPROC, (LONG)DefaultHandler);
	if (!SubclassProcs.contains(window)) {
		SubclassProcs.add(window, customProc);
	}
	if (!DialogProcs.contains(window)) {
		DialogProcs.add(window, originalProc);
	}
#endif
	WinData *data = NULL;
	if (!Dialogs.getPointer(window, &data)) {
		WinData temp;
		Dialogs.add(window, temp);
		Dialogs.getPointer(window, &data);
	}
	data->userData = lparam;
	data->ControlType = controlType;
	if (link) {
		data->styleFlags = link->style;
	}
	WNDPROC proc = NULL;
	DialogProcs.getValue(window, proc);
	char text[2048];
	text[0] = 0;
	CallWindowProc(proc, window, WM_GETTEXT, sizeof(text), (LPARAM)text);
	if (text[0]) {
		data->Set_Text(StringTable::LoadString(text, NULL, "D:\\ra2mdpost\\ownrdraw.cpp", 0x1ce0));
	} else {
		data->Set_Text((wchar_t const *)NULL);
	}
	data->hasText = 0;
	SendMessage(window, OD_SUBCLASSED, 0, 0);
	return TRUE;
}
}

int DAT_00AC48D8;
void __fastcall ODDrawBevelDarken(Rect const & rect, Surface & surface, int xpos, int ypos);
namespace OwnerDraw {
int __fastcall PrintTextFixedLength(unsigned color, BitFont * font, Rect const & rect, wchar_t const * text, int length, int x_alignment, int y_alignment, Surface * surface, int unknown);
void DrawBeveledBorder(Surface & surface, Rect const & rect, int offset, int color);
}

void __fastcall FUN_0053E420(HWND window);
BOOL CALLBACK ODRemoveFromDict(HWND window, LPARAM lparam);

// FUNCTION: GAMEMD 0x00610360
BOOL __fastcall ODCleanupDicts(HWND window)
{
	EnumChildWindows(window, ODRemoveFromDict, 0);
	ODRemoveFromDict(window, 0);
	return TRUE;
}

// FUNCTION: GAMEMD 0x00610570
BOOL CALLBACK ODRemoveFromDict(HWND window, LPARAM lparam)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	WNDPROC original = nullptr;
	if (IsWindow(window) && OwnerDraw::DialogProcs.getValue(window, original)
		&& !WindowData::Restore_Window_Proc(window, OwnerDraw::DefaultHandler, original) && !lparam) {
		// Keep the original procedure available if another subclass still calls us.
		return TRUE;
	}
#endif
	OwnerDraw::DialogProcs.remove(window);
	OwnerDraw::Dialogs.remove(window);
	OwnerDraw::SubclassProcs.remove(window);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto *userdata = WindowData::Read_Pointer<NewEditLink*>(window, GWLP_USERDATA);
	SetWindowLongPtr(window, GWLP_USERDATA, 0);
	delete userdata;
#else
	void *userdata = (void *)GetWindowLong(window, GWL_USERDATA);
	if (userdata != NULL) {
		delete userdata;
	}
	SetWindowLong(window, GWL_USERDATA, 0);
#endif
	FUN_0053E420(window);
	return TRUE;
}

union ODColorBits {
	struct {
		unsigned int red : 8;
		unsigned int green : 8;
		unsigned int blue : 8;
		unsigned int a : 8;
	};
	int v;
};

// SYNTHETIC: GAMEMD 0x006107A0 SYMBOL
// _$E119
OwnerDraw::Tooltip ODTooltip;

#if defined(YR_X64_DX11)
static bool MenuTooltipActive;
static HWND Menu_Tooltip_Item() { return reinterpret_cast<HWND>(&ODTooltip); }
static bool Try_Menu_Tooltip();
#endif

// FUNCTION: GAMEMD 0x006107E0
OwnerDraw::Tooltip::Tooltip(void)
{
	bounds.Set(0, 0, 0, 0);
	background = NULL;
	text[0] = L'\0';
	isActive = false;
	isHidden = false;
	window = (HWND)NULL;
}

// FUNCTION: GAMEMD 0x00610810
bool OwnerDraw::Start_Tooltip(Rect const & rect, wchar_t const * text, HWND window)
{
	OwnerDraw::End_Tooltip();

	DAT_00AC48D8 = time(NULL);

	swprintf(ODTooltip.text, StringTable::LoadString("GUI:ToolTip", NULL, "D:\\ra2mdpost\\ownrdraw.cpp", 0x1d21));

	if (text != NULL) {
		wcscpy(ODTooltip.text, text);
	}

	ODTooltip.bounds = rect;
	ODTooltip.isActive = true;
	ODTooltip.window = window;

	return OwnerDraw::DrawTooltip(true);
}

// FUNCTION: GAMEMD 0x00610950
// OwnerDraw::DrawTooltip
bool OwnerDraw::DrawTooltip(bool save_background)
{
	if (ODTooltip.isActive == false) {
		return false;
	}

#if defined(YR_X64_DX11)
	if (!ODTooltip.background) {
		if (Try_Menu_Tooltip()) {
			MenuTooltipActive = true;
			ODTooltip.isHidden = false;
			return true;
		}
		MenuTooltipActive = false;
		save_background = true;
	}
#endif
	if (save_background) {
		if (ODTooltip.background != NULL) {
			delete ODTooltip.background;
		}
		ODTooltip.background = NULL;

		Surface * backgd = new BSurface(ODTooltip.bounds.Width, ODTooltip.bounds.Height, 2);
		ODTooltip.background = backgd;

		Rect drect(0, 0, ODTooltip.bounds.Width, ODTooltip.bounds.Height);
		backgd->Blit_From(drect, *VisibleSurface, ODTooltip.bounds, false, true);
#if defined(YR_X64_DX11)
		Read_Menu_Transition(ODTooltip.bounds, backgd);
#endif
	}

	ODTooltip.isHidden = false;

	Rect rect = ODTooltip.bounds;

	int color;
	if (OwnerDraw::TooltipBackgroundColor == -1) {
		color = -1;
	} else {
		ODColorBits *c = (ODColorBits *)&OwnerDraw::TooltipBackgroundColor;
		color = DSurface::Build_Hicolor_Pixel(c->red, c->green, c->blue);
	}

	VisibleSurface->Lock();
	VisibleSurface->Fill_Rect(rect, color);
	VisibleSurface->Unlock();

	ODDrawBevelDarken(rect, *VisibleSurface, 8, 4);

	OwnerDraw::PrintTextFixedLength(OwnerDraw::PrimaryTextColor, 0, rect, ODTooltip.text, wcslen(ODTooltip.text), 1, 1, VisibleSurface, 0);
	rect.X += 1;
	rect.Y += 1;
	rect.Width -= 2;
	rect.Height -= 2;
	OwnerDraw::DrawBeveledBorder(*VisibleSurface, rect, 1, -1);

	return true;
}

// FUNCTION: GAMEMD 0x00610B50
// OwnerDraw::RestoreTooltipBackground
bool OwnerDraw::RestoreTooltipBackground(void)
{
	if (ODTooltip.isActive == false) {
		return false;
	}

	if (ODTooltip.isHidden == (int)true) {
		return false;
	}

#if defined(YR_X64_DX11)
	if (MenuTooltipActive) {
		YR::Display::Remove_Game_Menu_Item(Menu_Tooltip_Item());
		MenuTooltipActive = false;
		ODTooltip.isHidden = true;
		return true;
	}
#endif
	if (ODTooltip.background == NULL) {
		return false;
	}

	Rect drect = ODTooltip.bounds;
	Rect srect(0, 0, ODTooltip.bounds.Width, ODTooltip.bounds.Height);
	VisibleSurface->Blit_From(drect, *ODTooltip.background, srect, false, true);
	ODTooltip.isHidden = true;
	return true;
}

// FUNCTION: GAMEMD 0x00610BF0
bool OwnerDraw::End_Tooltip(void)
{
	if (ODTooltip.isActive == false) {
		return false;
	}

	OwnerDraw::RestoreTooltipBackground();

	if (ODTooltip.background != NULL) {
		delete ODTooltip.background;
	}
	ODTooltip.background = NULL;

	ODTooltip.isActive = false;
	ODTooltip.isHidden = false;
	return true;
}

namespace OwnerDraw {
int CachedSurfaceCount;
HWND ComboDropActiveDropHwnd;
HWND ComboDropActiveParentHwnd;
int __fastcall ServiceIMEMessage(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
int GetIMEResult(void);
void CancelIMEComposition(void);
void UpdateIMECompositionString(void);
}
void __fastcall WideToCharString(char * dest, wchar_t const * src, int count);
bool __fastcall Is_Web_Browser_Visible(void);

#if defined(YR_X64_DX11)
// Pause_Scenario leaves ScenarioActive set. Only these settings dialogs
// can submit tracks over the paused frame, never the tactical HUD.
static bool Is_Pause_Slider_Dialog(int id)
{
	return id == IDD_OPT_CTRL_GAME_MP || id == IDD_OPT_CTRL_GAME_SP
		|| id == IDD_SOUND_OPTIONS_DIALOG || id == 255; // Internet game controls
}

HWND YR::Display::Active_Game_Menu(RECT (&occlusion)[2]) noexcept
{
	HWND dialog = WS_Top_Window();
	if (!dialog || !IsWindowVisible(dialog) || Is_Web_Browser_Visible()) return nullptr;
	const int id = WS_Top_Window_ID();
	if (ScenarioActive && !Is_Pause_Slider_Dialog(id) && !Pause_Dialog(id) && !Confirmation_Dialog(id)) {
		const auto* data = Find_Data(dialog);
		if (!data || data->LayoutBand != 2 || !Session.FUN_0069BBE0()) return nullptr;
	}
	// The first child paints precede the opening slide. Only the right
	// panel is presented until DefaultHandler copies the settings page.
	// During the closing slide the settings background is already visible.
	if (Opening_Settings_Strip(dialog, id) && MenuStripOnly::current != dialog) return nullptr;
	if (OwnerDraw::ComboDropActiveDropHwnd) {
		Get_Display_Rect(OwnerDraw::ComboDropActiveDropHwnd, &occlusion[0]);
		const auto *drop = Find_Data(OwnerDraw::ComboDropActiveDropHwnd);
		if (drop && reinterpret_cast<UINT_PTR>(drop->attachedWindow) > 1) {
			occlusion[0].right += drop->scrollBarWidth;
		}
	}
	if (ODTooltip.isActive && !ODTooltip.isHidden && !MenuTooltipActive) {
		const Rect &bounds = ODTooltip.bounds;
		occlusion[1] = {bounds.X, bounds.Y, bounds.X + bounds.Width, bounds.Y + bounds.Height};
	}
	return dialog;
}

static HWND Menu_Paint_Dialog(HWND control, bool pauseSlider = false)
{
	if (!YR::Display::Game_Menu_Enabled() || !GameInFocus || (ScenarioActive && !pauseSlider) || !VisibleSurface
		|| !static_cast<DSurface *>(VisibleSurface)->Uses_Window_Presentation()) return nullptr;
	HWND dialog = GetParent(control);
	if (!dialog || dialog != WS_Top_Window() || (!IsWindowEnabled(dialog) && !YR::Display::Menu_Backdrop_Ready(dialog))
		|| !IsWindowVisible(control) || Is_Web_Browser_Visible()) return nullptr;
	return dialog;
}

// During the slide the outgoing page is still visible outside its two
// rectangles. Only the enclosing dialog paint may reveal the shifted row.
// Child blits continue to publish software edits under the retained layer.
static void Publish_Menu_Frame(const Rect &to, const Rect &from)
{
	using namespace YR::Display;
	const HWND dialog = WS_Top_Window();
	if (Menu_Backdrop_Ready(dialog)) return;
	const auto damage = Copy_Menu_Frame(*VisibleSurface, *AlternateSurface,
		!ScenarioActive && !Session.FUN_0069BBE0(), to, from);
	if (auto* end = MenuHandoff::current; end && end->dialog == dialog) {
		if (damage.edges == FrameDamage::Full().edges) {
			// A failed borrow did not publish the requested software pixels.
			InvalidateRect(dialog, nullptr, FALSE);
		} else if (!(to == from) || !end->Matches(AlternateSurface, AlternateSurface->Get_Width(), AlternateSurface->Get_Height())
			|| !end->Publish(AlternateSurface, {from.X, from.Y, from.X + from.Width, from.Y + from.Height})) {
			Remove_Game_Menu_Item(end->item);
		}
	}
}

static thread_local YR::Display::MenuPaint MenuCommands;

template<class Paint>
static bool Try_Menu_Paint(HWND window, HWND dialog, Surface *surface, Paint draw,
	YR::Display::MenuPlane plane = YR::Display::MenuPlane::Control)
{
	using namespace YR::Display;
	if (dialog && surface && !MenuCapture::current && ODRComponentMask == 0xf800
		&& ODGComponentMask == 0x07e0 && ODBComponentMask == 0x001f) {
		auto &commands = MenuCommands;
		commands.Reset();
		try {
			MenuCapture capture(commands, surface);
			draw(commands);
			if (Set_Menu_Paint(dialog, window, commands, plane)) return true;
		} catch (const std::bad_alloc &) {
			// No captured command has modified the software backing surface.
		}
	}
	if (MenuHandoff::current && surface == AlternateSurface && plane == MenuPlane::Control) {
		RECT area;
		if (Get_Display_Rect(window, &area))
			Read_Menu_Transition({area.left, area.top, area.right - area.left, area.bottom - area.top});
	}
	Remove_Game_Menu_Item(window);
	if (window != dialog && plane == MenuPlane::Control) Fail_Menu_Backdrop(dialog);
	return false;
}

static void Remove_Menu_Item_On_Window_Change(HWND control, UINT message, WPARAM wparam, LPARAM lparam)
{
	if (message == WM_SHOWWINDOW && !wparam) {
		YR::Display::Remove_Game_Menu_Item(control);
	} else if (message == WM_WINDOWPOSCHANGED && lparam) {
		const auto &position = *reinterpret_cast<const WINDOWPOS *>(lparam);
		constexpr UINT unchanged = SWP_NOMOVE | SWP_NOSIZE;
		if (position.flags & SWP_HIDEWINDOW || (position.flags & unchanged) != unchanged) {
			YR::Display::Remove_Game_Menu_Item(control);
		}
	}
}
#endif

void __fastcall FUN_0072AA10(Rect * rect, int dx, int dy);

// FUNCTION: GAMEMD 0x00610CA0
LRESULT CALLBACK OwnerDraw::DefaultHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
#if defined(YR_X64_DX11)
	Remove_Menu_Item_On_Window_Change(window, message, wparam, lparam);
#endif
	static POINT min_update_rect = {0xFFFFFF, 0xFFFFFF};
	static POINT max_update_rect;
	static int num_rect_updates;
	static bool was_in_focus = true;
	static char in_programmatic_reorder;

	if (message == WM_SETCURSOR) {
#if defined(YR_X64_DX11)
		if (LOWORD(lparam) == HTCLIENT && !::GetCursor())
			WindowPresentation::Restore_Menu_Pointer(MainWindow);
#endif
		return(1);
	}

	if (OwnerDraw::ServiceIMEMessage(window, message, wparam, lparam)) {
		return(OwnerDraw::GetIMEResult());
	}

	WNDPROC specific_proc = NULL;
	OwnerDraw::SubclassProcs.getValue(window, specific_proc);

	WNDPROC original_proc = NULL;
	OwnerDraw::DialogProcs.getValue(window, original_proc);

	if (message == WM_SYSKEYUP && wparam == VK_TAB) {
		SendMessage(MainWindow, message, wparam, lparam);
	}

	LRESULT result = 0;
	BOOL show_tooltip = FALSE;
	BOOL call_proc = TRUE;
	int anim_state = 0;

	static Dictionary<CtrlMsgData, bool> ctrlmessages(Hash_CtrlMsg);

	CtrlMsgData key;
	key.window = window;
	key.message = message;

	RECT display_rect;
	Get_Display_Rect(window, &display_rect);
	RECT window_rect;
	GetWindowRect(window, &window_rect);
	int offset_x = window_rect.left - display_rect.left;
	int offset_y = window_rect.top - display_rect.top;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (VisibleSurface && static_cast<DSurface *>(VisibleSurface)->Uses_Window_Presentation()) {
		offset_x = 0;
		offset_y = 0;
	}
#endif

	bool mouse_over = false;

	static ArrayList<HWND> hwndarray;

	if (hwndarray.length() != 0) {
		HWND topwindow = NULL;
		hwndarray.getTail(topwindow);

		BOOL allow = FALSE;
		BOOL forward = FALSE;
		if (GetParent(window) == NULL) {
			allow = TRUE;
		}
		if (GetWindowLong(window, GWL_ID) <= 0) {
			allow = TRUE;
		}

		HWND parent = window;
		while (parent) {
			if (parent == topwindow) {
				allow = TRUE;
				break;
			}
			parent = GetParent(parent);
		}

		if (message < WM_MOUSEMOVE || message > WM_MBUTTONDBLCLK) {
			forward = TRUE;
		}
		if (message >= WM_NCMOUSEMOVE && message <= WM_NCMBUTTONDBLCLK) {
			forward = FALSE;
		}
		if (message >= WM_KEYFIRST && message <= WM_KEYLAST) {
			forward = FALSE;
		}
		if (message == WM_SYSKEYUP || message == WM_SYSKEYDOWN || message == WM_SYSCOMMAND || message == WM_SYSCHAR) {
			forward = TRUE;
		}
		if (message == OD_GETTIPTEXT || message == WM_TIMER || message == OD_GETCELLTIP) {
			forward = FALSE;
		}
		if (!allow && !forward) {
			return(0);
		}
	}

	if (ctrlmessages.contains(key)) {
		if (message != WM_COMMAND && message != WM_SYSKEYDOWN && message != WM_SYSKEYUP
			&& message != WM_SYSCOMMAND && message != WM_SYSCHAR) {
			return(0);
		}
	}

	ctrlmessages.remove(key);
	bool processing = true;
	ctrlmessages.add(key, processing);

	RECT client_rect;
	GetClientRect(window, &client_rect);
	RECT disp_rect;
	Get_Display_Rect(window, &disp_rect);

	bool is_paint = false;
	if (message == WM_PAINT) {
		is_paint = true;
		if (!GameInFocus) {
			ValidateRect(window, NULL);
			ctrlmessages.remove(key);
			return(0);
		}
	}

	if (GameInFocus == true && !was_in_focus) {
		InvalidateRect(MainWindow, NULL, FALSE);
	}
	was_in_focus = GameInFocus;

	RECT update_rect;
	if (is_paint) {
		++num_rect_updates;
		GetUpdateRect(window, &update_rect, FALSE);
		update_rect.left += disp_rect.left;
		update_rect.right += disp_rect.left;
		update_rect.top += disp_rect.top;
		update_rect.bottom += disp_rect.top;
	}

	WinData *data = Find_Data(window);

	if (message == OD_HASATTACHED) {
		result = (data && data->attachedWindow);
		call_proc = FALSE;
	} else if (message == OD_SAVEDC && data) {
		HDC hdc = (HDC)lparam;
		HGDIOBJ old = SelectObject(hdc, GetStockObject(SYSTEM_FONT));
		data->font = (HFONT)old;
		SelectObject(hdc, old);
		data->bkMode = GetBkMode(hdc);
		data->bkColor = GetBkColor(hdc);
		data->textColor = GetTextColor(hdc);
		result = 1;
		call_proc = FALSE;
	} else if (message == OD_RESTOREDC && data) {
		HDC hdc = (HDC)lparam;
		SelectObject(hdc, data->font);
		SetBkMode(hdc, data->bkMode);
		SetBkColor(hdc, data->bkColor);
		SetTextColor(hdc, data->textColor);
		result = 1;
		call_proc = FALSE;
	} else if (message == OD_DISABLEPAINT && data) {
		result = data->paintDisabled;
		data->paintDisabled = lparam;
		if (data->attachedWindow) {
			WinData *linkeddata = NULL;
			OwnerDraw::Dialogs.getPointer(data->attachedWindow, &linkeddata);
			if (linkeddata) {
				linkeddata->paintDisabled = lparam;
			}
		}
	} else if (message == OD_SETTOP) {
		HWND found = NULL;
		hwndarray.getTail(found);
		result = (LRESULT)found;

		HWND target = window;
		if (wparam) {
			target = (HWND)wparam;
		}

		for (int index = 0, scan = 0; index < hwndarray.length(); index++) {
			hwndarray.get(found, scan);
			if (found == target) {
				hwndarray.remove(scan);
			} else {
				scan++;
			}
		}

		if (lparam) {
			hwndarray.addTail(target);
			in_programmatic_reorder = 1;
			SetWindowPos(target, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
			in_programmatic_reorder = 0;
		}
		call_proc = FALSE;
	} else if (hwndarray.length() != 0 && message == WM_WINDOWPOSCHANGING) {
		if (in_programmatic_reorder != 1) {
			HWND found = NULL;
			for (int index = 0; index < hwndarray.length(); index++) {
				hwndarray.get(found, index);
				if (found == window) {
					WINDOWPOS *wp = (WINDOWPOS *)lparam;
					if (index == hwndarray.length() - 1 && wp->hwndInsertAfter && (wp->flags & SWP_NOZORDER) == 0) {
						wp->hwndInsertAfter = NULL;
						InvalidateRect(window, NULL, FALSE);
						result = 0;
					} else {
						wp->flags |= SWP_NOOWNERZORDER | SWP_NOZORDER;
						InvalidateRect(window, NULL, FALSE);
						result = 0;
					}
					call_proc = FALSE;
					break;
				}
			}
		}
	} else {
		if (hwndarray.length() != 0 && message == WM_DESTROY) {
			HWND found = NULL;
			for (int index = 0, scan = 0; index < hwndarray.length(); index++) {
				hwndarray.get(found, scan);
				if (found == window) {
					hwndarray.remove(scan);
				} else {
					scan++;
				}
			}
		}

		if (window == ODTooltip.window
			&& (message == WM_NCDESTROY || message == WM_SHOWWINDOW || message == WM_KILLFOCUS)) {
			OwnerDraw::End_Tooltip();
		}

		if (message == WM_ERASEBKGND) {
			result = 1;
			call_proc = FALSE;
		} else {
			if (message == WM_SETFOCUS) {
				if (specific_proc == OwnerDraw::OwnerDrawButtonHandler || specific_proc == OwnerDraw::ListBoxHandler) {
					SetFocus((HWND)wparam);
				}
				if (data && !data->hasFocus) {
					OwnerDraw::CancelIMEComposition();
					data->hasFocus = TRUE;
				}
			} else if (message == WM_KILLFOCUS) {
				data->hasFocus = FALSE;
			} else if (message == WM_SHOWWINDOW) {
				if (wparam == 0 && data) {
					data->animState = 0;
				}
			}

			if (data && message == OD_SETIMAGE) {
				result = (LRESULT)data->image;
				data->image = (Surface *)lparam;
				call_proc = FALSE;
			} else if (data && message == OD_SETALTIMAGE) {
				result = (LRESULT)data->altImage;
				data->altImage = (Surface *)lparam;
				call_proc = FALSE;
			} else if (data && message == OD_TOOLTIPS) {
				result = data->toolTipsEnabled;
				data->toolTipsEnabled = lparam;
				call_proc = FALSE;
			} else {
				if (data && data->toolTipsEnabled) {
					if (message == WM_TIMER || (message >= WM_MOUSEMOVE && message <= WM_MOUSELAST)) {
						Rect corner;
						GetWindowRect(window, (LPRECT)&corner);
						if (WindowFromPoint(*(POINT *)&corner) == window) {
							mouse_over = true;
						}
					}
				}

				if (message == WM_SETTEXT) {
					call_proc = FALSE;
				} else if (message == WM_GETTEXT) {
					call_proc = FALSE;
					result = 0;
				} else if (message == LB_GETTEXT) {
					call_proc = FALSE;
					result = 0;
				} else if (message == CB_ADDSTRING) {
					call_proc = FALSE;
					result = -1;
				} else if (message == CB_FINDSTRING) {
					call_proc = FALSE;
					result = -1;
				} else if (message == CB_FINDSTRINGEXACT) {
					call_proc = FALSE;
					result = -1;
				} else if (message == CB_SELECTSTRING) {
					call_proc = FALSE;
					result = -1;
				} else if (message == CB_INSERTSTRING) {
					call_proc = FALSE;
					result = -1;
				} else if (message == CB_GETLBTEXT) {
					call_proc = FALSE;
					result = -1;
				} else if (message == LB_ADDSTRING) {
					call_proc = FALSE;
					result = -1;
				} else if (message == LB_FINDSTRING) {
					call_proc = FALSE;
					result = -1;
				} else if (message == LB_FINDSTRINGEXACT) {
					call_proc = FALSE;
					result = -1;
				} else if (message == LB_SELECTSTRING) {
					call_proc = FALSE;
					result = -1;
				} else if (message == LB_INSERTSTRING) {
					call_proc = FALSE;
					result = -1;
				}

				if (data && message == 0x4ce) {
					call_proc = FALSE;
					result = (data->hasText == 0);
				} else if (data && message == 0x4b5) {
					char *buffer = (char *)lparam;
					if (buffer) {
						*buffer = '\0';
						if (data->text) {
							::WideToCharString(buffer, data->text, wparam);
							if (wparam > 0) {
								buffer[wparam - 1] = '\0';
							}
						}
					}
				} else if (data && message == 0x4b3) {
					wchar_t *buffer = (wchar_t *)lparam;
					if (buffer) {
						*buffer = L'\0';
						if (data->text) {
							wcsncpy(buffer, data->text, wparam);
							if ((int)wparam > 0) {
								buffer[wparam - 1] = L'\0';
							}
						}
					}
				} else if (data && message == 0x4eb) {
					data->rejectChars = (wchar_t *)lparam;
				} else if (data && message == 0x4b4) {
					data->Set_Text((char const *)lparam);
					data->hasText = TRUE;
				} else if (data && message == 0x4d1) {
					result = data->asciiOnly;
					data->asciiOnly = wparam;
					call_proc = FALSE;
				} else if (data && message == 0x4b2) {
					wchar_t const *old_text = data->text;
					wchar_t const *new_text = (wchar_t const *)lparam;
					bool either = (old_text || new_text);
					bool added = (!old_text && new_text);
					bool removed = (old_text && !new_text);
					bool changed = added || removed || (either && wcscmp(old_text, new_text) != 0);
					data->Set_Text(new_text);
					data->hasText = FALSE;
					if (changed && data->StaticDrawMode == 1 && data->StaticAnimationRunning) {
						KillTimer(window, 0);
						data->StaticAnimationRunning = false;
						SendMessage(window, 0x4ee, 0, 0);
					}
				} else if (message == WM_MOUSEMOVE) {
					HWND parent = GetParent(window);
					HWND tip = GetDlgItem(parent, 0x695);
					if (tip) {
						WideWstring text;
						text = FUN_00603FC0(parent, window, LOWORD(lparam), HIWORD(lparam));
						if (!wcscmp(text.get(), DAT_00887734)) {
							text = FUN_00603F60(parent, window);
							if (!wcscmp(text.get(), DAT_00887734)) {
								text = FUN_00604060(parent, window);
							}
						}
						SendMessage(tip, 0x4b2, 0, (LPARAM)text.text());
					}
				}

				if (is_paint && data) {
					if (data->paintDisabled) {
						ValidateRect(window, NULL);
						result = CallWindowProc(specific_proc, window, OD_REFRESHNOPAINT, wparam, lparam);
					} else {
						RECT intersect;
						RECT sibling_rect;
						RECT tooltip_rect;
						tooltip_rect.left = ODTooltip.bounds.X;
						tooltip_rect.top = ODTooltip.bounds.Y;
						tooltip_rect.right = ODTooltip.bounds.Width + ODTooltip.bounds.X + 1;
						tooltip_rect.bottom = ODTooltip.bounds.Height + ODTooltip.bounds.Y + 1;
						if (num_rect_updates == 1 && IntersectRect(&intersect, &disp_rect, &tooltip_rect)
							&& OwnerDraw::RestoreTooltipBackground()) {
							show_tooltip = TRUE;
						}

						if (min_update_rect.x >= disp_rect.left) {
							min_update_rect.x = disp_rect.left;
						}
						if (min_update_rect.y >= disp_rect.top) {
							min_update_rect.y = disp_rect.top;
						}
						if (max_update_rect.x <= disp_rect.right) {
							max_update_rect.x = disp_rect.right;
						}
						if (max_update_rect.y <= disp_rect.bottom) {
							max_update_rect.y = disp_rect.bottom;
						}

						HWND owner = window;
						while (owner) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							if (GetWindowLongPtr(owner, DWLP_DLGPROC) != 0) {
#else
							if (GetWindowLong(owner, DWL_DLGPROC) != 0) {
#endif
								break;
							}
							owner = GetParent(owner);
						}

						WinData *ownerdata = NULL;
						if (owner) {
							OwnerDraw::Dialogs.getPointer(owner, &ownerdata);
						}

						if (owner != window) {
							if (ownerdata) {
								anim_state = ownerdata->animState;
							}
						} else if (ownerdata->animState < 1) {
							anim_state = 1;
						} else {
							anim_state = ownerdata->animState;
						}

						if (anim_state < 1) {
							ValidateRect(window, NULL);
							result = 1;
						} else {
							result = CallWindowProc(specific_proc, window, message, wparam, lparam);
							if (ownerdata) {
								ownerdata->animState = anim_state;
							}

							ArrayList<HWND> children;
							EnumChildWindows(window, (WNDENUMPROC)ODAddWindowToList, (LPARAM)&children);

							HWND child = NULL;
							HWND combo_owner = NULL;
							for (int index = 0; index < children.length(); index++) {
								children.get(child, index);

								WNDPROC childproc = NULL;
								OwnerDraw::DialogProcs.getValue(child, childproc);

								if (childproc != (WNDPROC)OwnerDraw::ComboDropWindowHandler) {
									InvalidateRect(child, NULL, FALSE);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
									// The pause screen is composed in game pixels. The native button
									// may be outside the visible desktop even though DX11 shows it.
									if (window == owner && (data->DialogID == 181 || data->DialogID == 255 || data->DialogID == 3002) &&
										childproc == OwnerDraw::OwnerDrawButtonHandler && IsWindowVisible(child)) {
										SendMessage(child, WM_PAINT, 0, 0);
									} else {
										UpdateWindow(child);
									}
#else
									UpdateWindow(child);
#endif
								} else {
									combo_owner = child;
								}
							}

							if (combo_owner) {
								InvalidateRect(combo_owner, NULL, FALSE);
								UpdateWindow(combo_owner);
							} else if (OwnerDraw::ComboDropActiveDropHwnd
								&& OwnerDraw::ComboDropActiveParentHwnd == owner) {
								RECT drop_rect;
								Get_Display_Rect(OwnerDraw::ComboDropActiveDropHwnd, &drop_rect);
								RECT overlap;
								if (IntersectRect(&overlap, &disp_rect, &drop_rect)) {
									InvalidateRect(OwnerDraw::ComboDropActiveDropHwnd, NULL, FALSE);
									UpdateWindow(OwnerDraw::ComboDropActiveDropHwnd);
								}
							}
						}

						HWND sibling = owner;
						if (anim_state > 0) {
							while (window == owner || num_rect_updates == 1) {
								if (sibling == NULL) {
									break;
								}
								sibling = GetWindow(sibling, GW_HWNDPREV);
								if (sibling == NULL) {
									break;
								}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								if (GetWindowLongPtr(sibling, DWLP_DLGPROC)) {
#else
								if (GetWindowLong(sibling, DWL_DLGPROC)) {
#endif
									Get_Display_Rect(sibling, &sibling_rect);
									if (IntersectRect(&intersect, &disp_rect, &sibling_rect)) {
										InvalidateRect(sibling, NULL, FALSE);
										UpdateWindow(sibling);
										break;
									}
								}
							}
						}
					}
					call_proc = FALSE;
				}
			}
		}
	}

	if (call_proc) {
		if (specific_proc) {
			result = CallWindowProc(specific_proc, window, message, wparam, lparam);
		}
	}

	if (message == WM_NCDESTROY) {
#if defined(YR_X64_DX11)
		YR::Display::Destroy_Game_Menu_Item(window);
#endif
		On_WM_NCDESTROY(window);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ODRemoveFromDict(window, TRUE);
#else
		ODRemoveFromDict(window, 0);
#endif
	}

	ctrlmessages.remove(key);

	if (data && is_paint) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GetWindowLongPtr(window, DWLP_DLGPROC)) {
#else
		if (GetWindowLong(window, DWL_DLGPROC)) {
#endif
			if (num_rect_updates > 1) {
				data->animState = 2;
			}
		}

		if (--num_rect_updates == 0) {
			if (!data->paintDisabled && anim_state >= 1 && !Is_Web_Browser_Visible()) {

				Rect rect2(min_update_rect.x, min_update_rect.y, max_update_rect.x - min_update_rect.x, max_update_rect.y - min_update_rect.y);
				Rect screen_rect;
				screen_rect = rect2;

				if (data->animState == 1) {
					data->animState = 2;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (GetWindowLongPtr(window, DWLP_DLGPROC) && RunOpenAnimationIfNeeded(window)) {
#else
					if (GetWindowLong(window, DWL_DLGPROC) && RunOpenAnimationIfNeeded(window)) {
#endif
						data->animState = 3;
					}

					Rect whole_rect(min_update_rect.x, min_update_rect.y, max_update_rect.x - min_update_rect.x, max_update_rect.y - min_update_rect.y);
					screen_rect = whole_rect;
					screen_rect.X += offset_x;
					screen_rect.Y += offset_y;
#if defined(YR_X64_DX11)
					Publish_Menu_Frame(screen_rect, whole_rect);
#else
						VisibleSurface->Lock();
						AlternateSurface->Lock();
						VisibleSurface->Blit_From(screen_rect, *AlternateSurface, whole_rect, false, true);
						AlternateSurface->Unlock();
						VisibleSurface->Unlock();
#endif

					ArrayList<HWND> children;
					EnumChildWindows(window, (WNDENUMPROC)ODAddWindowToList, (LPARAM)&children);
					HWND child = NULL;
					for (int index = 0; index < children.length(); index++) {
						children.get(child, index);
						SendMessage(child, OD_ACTIVATE, 0, 0);
					}

				} else {
					screen_rect = rect2;
					screen_rect.X += offset_x;
					screen_rect.Y += offset_y;

					char class_name[128];
					GetClassName(window, class_name, sizeof(class_name));
					if (strcmp(class_name, "ComboBox") == 0) {
						FUN_0072AA10(&rect2, -1, -1);
						FUN_0072AA10(&screen_rect, -1, -1);
					}
#if defined(YR_X64_DX11)
					Publish_Menu_Frame(screen_rect, rect2);
#else
						VisibleSurface->Lock();
						AlternateSurface->Lock();
						VisibleSurface->Blit_From(screen_rect, *AlternateSurface, rect2, false, true);
						AlternateSurface->Unlock();
						VisibleSurface->Unlock();
#endif
				}
			}

			min_update_rect.x = 0xFFFFFF;
			min_update_rect.y = 0xFFFFFF;
			max_update_rect.x = 0;
			max_update_rect.y = 0;
		}
	}

	if (show_tooltip) {
		OwnerDraw::DrawTooltip(true);
	}

	if (message == WM_INITDIALOG) {
		result = 0;
	}
	return(result);
}

// SYNTHETIC: GAMEMD 0x00612910 SYMBOL
// _$E123

// SYNTHETIC: GAMEMD 0x00612930 SYMBOL
// _$E122

// FUNCTION: GAMEMD 0x00612A60
// OwnerDraw::SysListViewHandler
LRESULT CALLBACK OwnerDraw::SysListViewHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	WNDPROC original = NULL;
	WNDPROC *found = NULL;
	OwnerDraw::WinData *data = NULL;
	RECT display;
	RECT client;

	if (OwnerDraw::DialogProcs.getPointer(window, &found) && found) {
		original = *found;
	}
	Get_Display_Rect(window, &display);
	GetClientRect(window, &client);
	OwnerDraw::Dialogs.getPointer(window, &data);

	if (message == WM_CTLCOLOREDIT) {
		SetTextColor((HDC)wparam, OD_CONTROL_COLOR(Edit, OwnerDraw::PrimaryTextColor));
		SetBkMode((HDC)wparam, TRANSPARENT);
		return (LRESULT)GetStockObject(NULL_BRUSH);
	}
	return CallWindowProc(original, window, message, wparam, lparam);
}

namespace OwnerDraw {
void __fastcall BlendGradientRect(Rect const & rect, Surface & surface, int color, int amount);
void __fastcall CopyDimmedBackground(Rect const & rect, HWND hWnd, int alpha);
}

void __fastcall ODFillRectTrans(Rect * rect, Surface * surface, unsigned short color, int alpha);
namespace OwnerDraw {
int __fastcall DrawWideText(Surface * surface, wchar_t const * text, LTRBStruct * rect, BitFont * font, unsigned color, int style, int p5, int p6, int p7, int p8);
}

int __fastcall FUN_006149B0(HWND window, wchar_t *out, int size, int *cursor);
void __fastcall FUN_00623880(Surface * surface, Rect * rect, wchar_t * text, int cursor, BitFont * font, unsigned color, int * scroll, int focused, int mask, int draw, int unknown);
namespace OwnerDraw {
void __fastcall DrawBeveledBorder(Surface & surface, Rect const & rect, int offset, int color);
}

namespace OwnerDraw {
SHPStruct *CloseButtonShape;
ConvertClass *GetSideButtonConvert(void);
}
ConvertClass *FUN_0072B050(void);
extern RGBClass DAT_00B0FA94;

#if defined(YR_X64_DX11)
#include "game/menu_controls.h"

static void Paint_Menu_Edit(HWND window, OwnerDraw::WinData &data, bool combo, Rect area,
	wchar_t *text, int cursor, bool password);

static bool Try_Menu_Tooltip()
{
	HWND dialog = WS_Top_Window();
	if (!YR::Display::Game_Menu_Enabled() || !dialog || !GameInFocus || ScenarioActive || !VisibleSurface
		|| !IsWindowEnabled(dialog) || !IsWindowVisible(dialog) || Is_Web_Browser_Visible()
		|| !static_cast<DSurface *>(VisibleSurface)->Uses_Window_Presentation()) return false;
	const int color = OwnerDraw::TooltipBackgroundColor;
	const int pixel = color == -1 ? 0xffff : DSurface::Build_Hicolor_Pixel(GetRValue(color),
		GetGValue(color), GetBValue(color));
	return Try_Menu_Paint(Menu_Tooltip_Item(), dialog, VisibleSurface, [&](YR::Display::MenuPaint &paint) {
		YR::Display::Menu_Tooltip(paint, ODTooltip.bounds, pixel, ODTooltip.text, VisibleSurface);
	}, YR::Display::MenuPlane::Tooltip);
}

static bool Try_Menu_Button(HWND window, OwnerDraw::WinData &data, RECT rect, int state, LONG style, bool radio)
{
	return Try_Menu_Paint(window, Menu_Paint_Dialog(window), AlternateSurface, [&](YR::Display::MenuPaint &paint) {
		Surface *image = data.image && (state & 1) && data.altImage ? data.altImage : data.image;
		YR::Display::Menu_Button(paint, rect, data.cachedSurface, image, data.text, data.Font,
			AlternateSurface, (state & 1) != 0, (style & WS_DISABLED) != 0, radio);
	});
}
#endif

// FUNCTION: GAMEMD 0x00612B70
LRESULT CALLBACK OwnerDraw::OwnerDrawButtonHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	WNDPROC original = NULL;
	WNDPROC *found = NULL;
	if (OwnerDraw::DialogProcs.getPointer(window, &found) && found) {
		original = *found;
	}

	RECT drect;
	memset(&drect, 0, sizeof(drect));
	Get_Display_Rect(window, &drect);

	Rect origin;
	origin.X = drect.left;
	origin.Y = drect.top;
	origin.Width = drect.right - drect.left;
	origin.Height = drect.bottom - drect.top;

	RECT crect;
	memset(&crect, 0, sizeof(crect));
	GetClientRect(window, &crect);

	OwnerDraw::WinData *data = Find_Data(window);
	if (data == NULL) {
		return CallWindowProc(original, window, message, wparam, lparam);
	}

	int state = data->Button.state;
	LONG style = GetWindowLong(window, GWL_STYLE);

	switch (message) {
	case WM_TIMER:
		data->ButtonAlternateFrame = !data->ButtonAlternateFrame;
		InvalidateRect(window, NULL, TRUE);
		break;

	case WM_USER + 220: {
		OwnerDraw::Dialogs.getPointer(window, &data);
		bool on = lparam == 1;
		if (on && !data->ButtonTimerActive) {
			data->ButtonTimerActive = true;
			SetTimer(window, 0, 1000, NULL);
		} else if (!on && data->ButtonTimerActive) {
			data->ButtonTimerActive = false;
			data->ButtonAlternateFrame = false;
			KillTimer(window, 0);
			InvalidateRect(window, NULL, TRUE);
		}
		break;
	}

	case WM_LBUTTONDOWN:
	case WM_LBUTTONDBLCLK:
		if (data->skipDraw) {
			return 0;
		}
		VocClass::PlayGlobal(Rule->GUIMainButtonSound, 1.0f, 0x2000);
		break;

	case WM_ACTIVATE:
	case WM_KILLFOCUS:
	case WM_MOUSEACTIVATE:
		return 0;

	case WM_PAINT: {
		if (data->skipDraw) {
#if defined(YR_X64_DX11)
			YR::Display::Remove_Game_Menu_Item(window);
#endif
			ValidateRect(window, NULL);
			return 0;
		}

		Rect rect = origin;
		unsigned color = OD_CONTROL_COLOR(Button, OwnerDraw::PrimaryTextColor);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if ((style & WS_DISABLED) && AresUI::DialogColors.ButtonDisabled >= 0)
			color = AresUI::DialogColors.ButtonDisabled;
#endif
		Surface *image;

		if (data->cachedSurface == NULL) {
			Surface *surface = new BSurface(crect.right + 1, crect.bottom + 1, 2);
			data->cachedSurface = surface;
			OwnerDraw::CachedSurfaceCount++;

			Rect dest(0, 0, crect.right + 1, crect.bottom + 1);
			Rect src(drect.left, drect.top, crect.right + 1, crect.bottom + 1);

#if defined(YR_X64_DX11)
			Read_Menu_Transition(src);
#endif
			surface->Blit_From(dest, *AlternateSurface, src);
		}

		if (data->LayoutBand != 0) {
			ConvertClass *convert = NULL;
			ShapeSet const *shape = NULL;
			int frame = 0;

			if (data->LayoutBand == 1) {
				convert = OwnerDraw::GetSmallButtonAnimConvert();
				shape = (ShapeSet const *)OwnerDraw::SmallButtonAnimShape;
				int f = 2;
				if (state & 1) {
					f = 4;
				} else if (data->ButtonAlternateFrame) {
					f = 3;
				}
				frame = f;
			} else if (data->LayoutBand == 2) {
				convert = OwnerDraw::GetSideButtonConvert();
				shape = (ShapeSet const *)OwnerDraw::SideButtonShape;
				int f = 0;
				if (state & 1) {
					f = 1;
				} else if (data->ButtonAlternateFrame) {
					f = 2;
				}
				frame = f;
			} else if (data->LayoutBand == 3) {
				convert = FUN_0072B050();
				shape = (ShapeSet const *)OwnerDraw::CloseButtonShape;
				int f = 0;
				if (state & 1) {
					f = 1;
				} else if (data->ButtonAlternateFrame) {
					f = 2;
				}
				frame = f;
			}

			if ((style & WS_DISABLED) && OD_CONTROL_COLOR(ButtonDisabled, -1) < 0) {
				int pixel;
				if (Session.FUN_0069BBE0()) {
					int side = Scen->PlayerSideIndex;
					if (side == 0) {
						pixel = DSurface::Build_Hicolor_Pixel(DAT_00B0F9FC);
					} else if (side == 1) {
						pixel = DSurface::Build_Hicolor_Pixel(DAT_00B0FB14);
					} else {
						pixel = DSurface::Build_Hicolor_Pixel(DAT_00B0FB19);
					}
				} else {
					pixel = DSurface::Build_Hicolor_Pixel(DAT_00B0FA94);
				}
				RGBClass rgb = DSurface::Deconstruct_Hicolor_Pixel(pixel);
				color = PALETTERGB(rgb.Get_Red(), rgb.Get_Green(), rgb.Get_Blue());
			}

			Point2D point = FUN_0072A9C0(&rect);
			Rect window_rect = AlternateSurface->Get_Rect();
#if defined(YR_X64_DX11)
			if (Try_Menu_Paint(window, Menu_Paint_Dialog(window), AlternateSurface, [&](YR::Display::MenuPaint &paint) {
				YR::Display::Menu_Shape(paint, reinterpret_cast<const SHPStruct *>(shape), convert, frame,
					point, YR::Display::Menu_Rect(window_rect));
				if (!data->image && data->text) {
					RECT clip{origin.X + ((state & 1) ? 2 : 0), origin.Y + ((state & 1) ? 5 : 1),
						origin.X + origin.Width - 2, origin.Y + origin.Height};
					DrawWideText(AlternateSurface, data->text, (LTRBStruct *)&clip, data->Font, color, 5, 12, 0, 0, 0);
				}
			})) {
				ValidateRect(window, NULL);
				return 0;
			}
#endif
			if (convert && shape) {
				Draw_Shape(*AlternateSurface, *convert, shape, frame, point, window_rect, SHAPE_WIN_REL);
			}

		} else if (data->image != NULL) {
#if defined(YR_X64_DX11)
			if (Try_Menu_Button(window, *data, drect, state, style, false)) {
				ValidateRect(window, NULL);
				return 0;
			}
#endif
			image = data->image;
			if ((state & 1) && data->altImage != NULL) {
				image = data->altImage;
			}

			Rect src = rect;
			src.X = 0;
			src.Y = 0;
			AlternateSurface->Blit_From(rect, *image, src);

		} else {
			static char _prev_state = 'u';

			char updown = 'u';
			if (state & 1) {
				updown = 'd';
			}
			if (style & WS_DISABLED) {
				updown = 'u';
			} else if (updown == 'd' && _prev_state == 'u') {
				VocClass::PlayGlobal(Rule->GenericClick, 1.0f, 0x2000);
			}
			_prev_state = updown;
#if defined(YR_X64_DX11)
			if (Try_Menu_Button(window, *data, drect, state, style, false)) {
				ValidateRect(window, NULL);
				return 0;
			}
#endif

			int widths[2] = {7, 7};
			int margins[2] = {10, 10};
			int heights[2] = {24, 30};

			int index = 0;
			for (unsigned int i = 0; i < 2; i++) {
				if (heights[i] > rect.Height && i != 0) {
					break;
				}
				index = i;
			}

			int height = heights[index];
			int w = widths[index];
			int margin = margins[index];

			if (data->cachedSurface != NULL) {
				Rect cachesrc(0, 0, crect.right + 1, crect.bottom + 1);
				Rect cachedest(drect.left, drect.top, crect.right + 1, crect.bottom + 1);
				AlternateSurface->Blit_From(cachedest, *data->cachedSurface, cachesrc);
				InvalidateRect(window, NULL, FALSE);
			}

			origin.Y += (rect.Height - height) / 2;
			if (state & 1) {
				origin.Y += 2;
			}

			Rect destrect;
			Rect sourcerect;
			char buffer[40];

			sprintf(buffer, "b%c%c_li%d.pcx", updown, 'e', height);
			image = SurfaceCache.GetSurface(buffer);
			origin.Height = image->Get_Height();
			destrect = origin;
			destrect.Width = w;
			sourcerect.Y = 0;
			sourcerect.X = 0;
			destrect.Height = height;
			sourcerect.Width = w;
			sourcerect.Height = height;
			AlternateSurface->Blit_From(destrect, *image, sourcerect);

			sprintf(buffer, "b%c%c_mi%d.pcx", updown, 'e', height);
			image = SurfaceCache.GetSurface(buffer);
			Rect midrect = origin;
			midrect.X += w;
			midrect.Width -= margin;
			midrect.Height = image->Get_Height();
			SurfaceCache.Draw(midrect, *AlternateSurface, *image, 0, 0);

			sprintf(buffer, "b%c%c_ri%d.pcx", updown, 'e', height);
			image = SurfaceCache.GetSurface(buffer);
			destrect = origin;
			destrect.X += origin.Width - margin;
			destrect.Width = margin;
			destrect.Height = image->Get_Height();
			sourcerect.Height = destrect.Height;
			sourcerect.Y = 0;
			sourcerect.X = 0;
			sourcerect.Width = destrect.Width;
			AlternateSurface->Blit_From(destrect, *image, sourcerect);
		}

		if (data->image == NULL && data->text) {
			RECT client;
			GetClientRect(window, &client);

			Rect text_rect(
				origin.X,
				origin.Y + 1,
				origin.Width + origin.X - 2,
				origin.Height + origin.Y);
			if (state & 1) {
				text_rect.X += 2;
				text_rect.Y += 4;
			}
			OwnerDraw::DrawWideText(AlternateSurface, data->text, (LTRBStruct *)&text_rect, data->Font, color, 5, 0xc, 0, 0, 0);
		}

		if (data->LayoutBand == 0 && (style & WS_DISABLED)) {
			ODFillRectTrans(&rect, AlternateSurface, 0, 128);
		}
		ValidateRect(window, NULL);
		return 0;
	}
	}

	return CallWindowProc(original, window, message, wparam, lparam);
}

// FUNCTION: GAMEMD 0x006137D0
// OwnerDraw::SysTabHandler
LRESULT CALLBACK OwnerDraw::SysTabHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	static char string1[64];
	static wchar_t string2[256];

	LRESULT result = 0;
	WNDPROC proc = NULL;
	WinData * data = NULL;
	Dialogs.getPointer(window, &data);
	DialogProcs.getValue(window, proc);

	if (message == WM_ERASEBKGND) {
		return(1);
	}

	if (message == WM_NCPAINT) {
		return(0);
	}

	if (message == OD_SUBCLASSED) {
		RECT rect;
		Get_Display_Rect(window, &rect);

		Surface * surf = SurfaceCache.GetSurface("tab_tlu.pcx");
		SendMessage(window, TCM_SETITEMSIZE, 0, MAKELPARAM(89, surf->Get_Height() - 1));

	}

	if (message == WM_PAINT) {
		RECT winrect;
		Get_Display_Rect(window, &winrect);

		TabCtrl_GetItemCount(window);

		RECT tabrect;
		TabCtrl_GetItemRect(window, 0, &tabrect);
		TabCtrl_GetItemRect(window, 0, &tabrect);

		winrect.top += (tabrect.bottom - tabrect.top) + 3;
		Rect dimrect;
		dimrect.X = winrect.left;
		dimrect.Y = winrect.top;
		dimrect.Width = winrect.right - winrect.left;
		dimrect.Height = winrect.bottom - winrect.top;

		CopyDimmedBackground(dimrect, window, 0);
		ValidateRect(window, NULL);

		dimrect.X = winrect.left;
		dimrect.Y = winrect.top;
		dimrect.Width = winrect.right - winrect.left;
		dimrect.Height = winrect.bottom - winrect.top;

		Surface * image = SurfaceCache.GetSurface("tab_fml.pcx");
		if (image) {
			image->Get_Height();
			int width = image->Get_Width();
			SurfaceCache.Draw(Rect(Point2D(winrect.left, winrect.top), width, winrect.bottom - winrect.top), *AlternateSurface, *image, 0, 0);
		}

		image = SurfaceCache.GetSurface("tab_fmr.pcx");
		if (image) {
			image->Get_Height();
			int width = image->Get_Width();
			SurfaceCache.Draw(Rect(winrect.right - width, winrect.top, width, winrect.bottom - winrect.top), *AlternateSurface, *image, 0, 0);
		}

		image = SurfaceCache.GetSurface("tab_ftm.pcx");
		if (image) {
			int height = image->Get_Height();
			image->Get_Width();
			SurfaceCache.Draw(Rect(Point2D(winrect.left, winrect.top), winrect.right - winrect.left, height), *AlternateSurface, *image, 0, 0);
		}

		image = SurfaceCache.GetSurface("tab_fbm.pcx");
		if (image) {
			int height = image->Get_Height();
			image->Get_Width();
			SurfaceCache.Draw(Rect(winrect.left, winrect.bottom - height, winrect.right - winrect.left, height), *AlternateSurface, *image, 0, 0);
		}

		image = SurfaceCache.GetSurface("tab_ftl.pcx");
		if (image) {
			int height = image->Get_Height();
			int width = image->Get_Width();
			AlternateSurface->Blit_From(Rect(Point2D(winrect.left, winrect.top), width, height), *image, Rect(0, 0, width, height));
		}

		image = SurfaceCache.GetSurface("tab_ftr.pcx");
		if (image) {
			int height = image->Get_Height();
			int width = image->Get_Width();
			AlternateSurface->Blit_From(Rect(winrect.right - width, winrect.top, width, height), *image, Rect(0, 0, width, height));
		}

		image = SurfaceCache.GetSurface("tab_fbl.pcx");
		if (image) {
			int height = image->Get_Height();
			int width = image->Get_Width();
			AlternateSurface->Blit_From(Rect(winrect.left, winrect.bottom - height, width, height), *image, Rect(0, 0, width, height));
		}

		image = SurfaceCache.GetSurface("tab_fbr.pcx");
		if (image) {
			int height = image->Get_Height();
			int width = image->Get_Width();
			AlternateSurface->Blit_From(Rect(Point2D(winrect.right - width, winrect.bottom - height), width, height), *image, Rect(0, 0, width, height));
		}

		int current = TabCtrl_GetCurSel(window);
		Get_Display_Rect(window, &winrect);
		int itab = current + 1;

		RECT itemrect;
		while (true) {
			int tab = itab;

			if (TabCtrl_GetItemRect(window, tab, &itemrect)) {
				TC_ITEM item;
				memset(&item, 0, sizeof(item));
				item.pszText = string1;
				item.cchTextMax = sizeof(string1);
				strcpy(string1, "Title");
				item.mask = TCIF_TEXT;
				TabCtrl_GetItem(window, tab, &item);

				char state = 'd';
				if (tab == current) {
					state = 'u';
				}

				dimrect.X = winrect.left + (itemrect.left - MIN(itemrect.left, 6));
				dimrect.Y = itemrect.top + winrect.top;
				dimrect.Width = itemrect.right + (MIN(itemrect.left, 6) - itemrect.left);
				dimrect.Height = itemrect.bottom - itemrect.top;

				char fname[80];
				Surface * tab_lu = SurfaceCache.GetSurface("tab_tlu.pcx");
				sprintf(fname, "tab_tm%c.pcx", state);
				image = SurfaceCache.GetSurface(fname);
				if (image) {
					int height = image->Get_Height();
					image->Get_Width();
					int width = dimrect.Width - 2 * tab_lu->Get_Width();
					int draw_y = dimrect.Y;
					int draw_x = dimrect.X + tab_lu->Get_Width();
					SurfaceCache.Draw(Rect(draw_x, draw_y, width, height), *AlternateSurface, *image, 0, 0);
				}

				sprintf(fname, "tab_tl%c.pcx", state);
				image = SurfaceCache.GetSurface(fname);
				if (image) {
					int height = image->Get_Height();
					int width = image->Get_Width();
					ODColorBits transparent;
					transparent.v = RGB(255, 0, 255);
					SurfaceCache.DrawTrans(Rect(Point2D(dimrect.X, dimrect.Y), width, height), *AlternateSurface, *image, DSurface::Build_Hicolor_Pixel(transparent.red, transparent.green, transparent.blue));
				}

				sprintf(fname, "tab_tr%c.pcx", state);
				image = SurfaceCache.GetSurface(fname);
				if (image) {
					int height = image->Get_Height();
					int width = image->Get_Width();
					Rect trrect;
					trrect.X = dimrect.X + dimrect.Width - width;
					trrect.Y = dimrect.Y;
					trrect.Width = width;
					trrect.Height = height;
					ODColorBits transparent;
					transparent.v = RGB(255, 0, 255);
					SurfaceCache.DrawTrans(trrect, *AlternateSurface, *image, DSurface::Build_Hicolor_Pixel(transparent.red, transparent.green, transparent.blue));
				}

				if (item.pszText) {
					strcpy(string1, item.pszText);
				}

				LTRBStruct text_rect;
				text_rect.Left = dimrect.X;
				text_rect.Right = dimrect.X + dimrect.Width;
				text_rect.Top = dimrect.Y + 6;
				text_rect.Bottom = dimrect.Y + dimrect.Height;

				COLORREF color = SelectedTabTextColor;
				if (itab == current) {
					color = PrimaryTextColor;
				}
				swprintf(string2, L"%hs", string1);
				DrawWideText(AlternateSurface, string2, &text_rect, data->Font, color, 5, 0xc, 0, 0, 0);

				ValidateRect(window, &itemrect);
				if (itab == current) {
					break;
				}

				itab++;
			} else {
				itab = 0;
			}
		}

		ValidateRect(window, NULL);
	} else if (proc) {
		result = CallWindowProc(proc, window, message, wparam, lparam);
	}
	return(result);
}

static inline int Copy_Wide_Text(wchar_t *dest, wchar_t const *source, unsigned int capacity)
{
	wcsncpy(dest, source, capacity);
	dest[capacity - 1] = 0;
	return wcslen(dest);
}

// FUNCTION: GAMEMD 0x00614190
// OwnerDraw::EditHandler
LRESULT CALLBACK OwnerDraw::EditHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	WNDPROC proc = NULL;
	WNDPROC *found = NULL;
	if (OwnerDraw::DialogProcs.getPointer(window, &found) && found) {
		proc = *found;
	}

	OwnerDraw::WinData *data = Find_Data(window);
	if (data == NULL) {
		return CallWindowProc(proc, window, message, wparam, lparam);
	}

	if (GetFocus() == window && !data->Edit.focusEnabled) {
		data->Edit.focusPending = 1;
		SetFocus(MainWindow);
	}

	LONG style = GetWindowLong(window, GWL_STYLE);
	char class_name[32];
	char narrow[0x800];
	wchar_t wide[0x800];

	if ((message == WM_KEYUP || message == WM_KEYDOWN) && wparam == VK_TAB) {
		return(0);
	}

	if (message == OD_SUBCLASSED) {
		RECT window_rect;
		GetWindowRect(window, &window_rect);

		RECT client_rect;
		GetClientRect(window, &client_rect);

		RECT parent_rect;
		GetWindowRect(GetParent(window), &parent_rect);

		MoveWindow(window, window_rect.left - parent_rect.left + 1, window_rect.top - parent_rect.top + 1, client_rect.right - 2, client_rect.bottom - 2, FALSE);

		if (GetFocus() == window) {
			data->Edit.focusPending = 1;
			SetFocus(MainWindow);
		}

		if (style & WS_TABSTOP) {
			data->Edit.hadTabStop = 1;
			style &= ~WS_TABSTOP;
			SetWindowLong(window, GWL_STYLE, style);
		}
		return(0);
	}

	else if (message == WM_SETFOCUS) {
		SendMessage(window, EM_SETSEL, (WPARAM)-1, (LPARAM)-1);
		if (!data->Edit.focusEnabled) {
			PostMessage(window, OD_REFOCUS, 0, 0);
		}
		goto invalidate_and_default;
	}

	else if (message == WM_USER + 181 || message == WM_USER + 179 || message == WM_GETTEXTLENGTH) {
		wide[0] = 0;
		FUN_006149B0(window, wide, 0x800, NULL);
		if (message == WM_GETTEXTLENGTH) {
			return(wcslen(wide));
		}
		if (message == WM_USER + 179) {
			return Copy_Wide_Text((wchar_t *)lparam, wide, wparam);
		}
		::WideToCharString((char *)lparam, wide, wparam);
		((char *)lparam)[wparam - 1] = 0;
		return(strlen((char *)lparam));
	}

	else if (message == WM_USER + 180 || message == WM_USER + 178) {
		narrow[0] = 0;
		if (data->text != NULL) {
			WideCharToMultiByte(CP_ACP, 0, data->text, -1, narrow, sizeof(narrow), NULL, NULL);
		}
		return(CallWindowProc(proc, window, WM_SETTEXT, 0, (LPARAM)narrow));
	}

	else if (message == WM_CHAR) {
		if (wparam == VK_RETURN) {
			if (style & ES_MULTILINE) {
				WPARAM len = CallWindowProc(proc, window, WM_GETTEXTLENGTH, 0, 0) + 3;
				char * text = new char[len];
				CallWindowProc(proc, window, WM_GETTEXT, len, (LPARAM)text);
				strcat(text, "\r\n");
				CallWindowProc(proc, window, WM_SETTEXT, 0, (LPARAM)text);
				delete[] text;

				WPARAM command = (unsigned short)GetWindowLong(window, GWL_ID) | 0x5010000;
				SendMessage(GetParent(window), WM_COMMAND, command, (LPARAM)window);
				return(0);
			}
		} else if (wparam == VK_TAB) {
			HWND next = window;
			HWND parent = GetParent(next);
			HWND tab_item = GetNextDlgTabItem(parent, next, FALSE);
			if (tab_item != NULL) {
				next = tab_item;
			}
			SetFocus(next);
			return(0);
		}
		goto call_default;
	}

	else if (message == OD_ACTIVATE) {

		int focus_state = data->Edit.focusPending;
		data->Edit.focusEnabled = 1;
		if (focus_state) {
			SetFocus(window);
			data->Edit.focusPending = 0;
		}
		if (data->Edit.hadTabStop) {
			style |= WS_TABSTOP;
			SetWindowLong(window, GWL_STYLE, style);
		}
		return(0);
	}

	else {
		if (message == WM_PAINT || message == WM_ERASEBKGND) {
			RECT display_rect;
			Get_Display_Rect(window, &display_rect);

			GetClassName(GetParent(window), class_name, sizeof(class_name)/2);
			bool is_combo = strcmp(class_name, "ComboBox") == 0;

			RECT update_rect;
			if (message == WM_PAINT && GetUpdateRect(window, &update_rect, FALSE)) {
				update_rect.left += display_rect.left;
				update_rect.right += display_rect.left;
				update_rect.top += display_rect.top;
				update_rect.bottom += display_rect.top;
			}

			Rect draw_rect;
			draw_rect.X = display_rect.left;
			draw_rect.Y = display_rect.top;
			draw_rect.Width = display_rect.right - display_rect.left + 1;
			draw_rect.Height = display_rect.bottom - display_rect.top + 1;

			OwnerDraw::CopyDimmedBackground(draw_rect, window, data->alpha);
			if (!is_combo) {
				OwnerDraw::DrawBeveledBorder(*AlternateSurface, draw_rect, 2, -1);
			}

			static wchar_t _buffer[0x1400];
			int cursor = 0;
			FUN_006149B0(window, _buffer, 0x1400, &cursor);

			Rect text_rect;
			text_rect.X = display_rect.left;
			text_rect.Y = display_rect.top;
			text_rect.Width = display_rect.right - display_rect.left + 1;
			text_rect.Height = display_rect.bottom - display_rect.top + 1;

			LONG text_style = GetWindowLong(window, GWL_STYLE);
#if defined(YR_X64_DX11)
			Paint_Menu_Edit(window, *data, is_combo, text_rect, _buffer, cursor, (text_style & ES_PASSWORD) != 0);
#else
			FUN_00623880(AlternateSurface, &text_rect, _buffer, cursor, data->Font, OD_CONTROL_COLOR(Edit, OwnerDraw::PrimaryTextColor), &data->scrollStart, data->hasFocus, (text_style & ES_PASSWORD) != 0, 0, 0);
#endif

			ValidateRect(window, NULL);
		}

		if (message == WM_CONTEXTMENU) {
			return(1);
		}

		if (message == WM_MOUSEMOVE) {
			return(1);
		}

		if (message == WM_KEYDOWN || message == WM_KEYUP || message == WM_SYSKEYDOWN || message == WM_SYSKEYUP || message == WM_SYSCHAR || message == WM_SYSDEADCHAR || message == WM_KILLFOCUS || message == WM_LBUTTONDOWN) {
		invalidate_and_default:
			GetClassName(GetParent(window), class_name, sizeof(class_name));
			if (strcmp(class_name, "ComboBox") == 0) {
				InvalidateRect(GetParent(window), NULL, FALSE);
			}
			InvalidateRect(window, NULL, FALSE);
		}

	call_default:
		return(CallWindowProc(proc, window, message, wparam, lparam));
	}
	return(0);
}

// FUNCTION: GAMEMD 0x006149B0
int __fastcall FUN_006149B0(HWND window, wchar_t *out, int size, int *cursor)
{
	WNDPROC proc = NULL;
	WNDPROC *found = NULL;
	if (OwnerDraw::DialogProcs.getPointer(window, &found) && found) {
		proc = *found;
	}
	char buffer[0x400];
	DWORD sel_start;
	DWORD sel_end;
	unsigned int sel = 0;
	buffer[0] = 0;
	CallWindowProc(proc, window, WM_GETTEXT, sizeof(buffer), (LPARAM)buffer);
	if (cursor) {
		sel = (unsigned int)CallWindowProc(proc, window, EM_GETSEL, (WPARAM)&sel_start, (LPARAM)&sel_end) >> 16;
	}
	out[0] = 0;
	MultiByteToWideChar(0, 0, buffer, -1, out, size);
	if (cursor) {
		*cursor = _mbsnccnt((unsigned char *)buffer, sel);
	}
	if (size > 0) {
		out[size - 1] = 0;
	}
	int length = wcslen(out);
	wchar_t *clean = new wchar_t[length + 3];
	memset(clean, 0, (length + 3) * 2);
	int kept = 0;
	int i = 0;
	for (; i < length; ++i) {
		if (out[i] != L'\r' && out[i] != L'\n') {
			clean[kept++] = out[i];
		}
	}
	if (i != kept) {
		wcscat(clean, L"\r\n");
	}
	wcscpy(out, clean);
	delete clean;
	return wcslen(out);
}

int DAT_00AC48C8;
namespace OwnerDraw { wchar_t ConvertIMECharToWide(WPARAM, LPARAM); }

// FUNCTION: GAMEMD 0x00614B30
LRESULT CALLBACK OwnerDraw::NewEditHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	WNDPROC proc = NULL;
	int changed = 0;
	int handled = 0;
	if (message == WM_GETDLGCODE) {
		return DLGC_WANTALLKEYS;
	}
	DialogProcs.getValue(window, proc);
	WinData *data = NULL;
	Dialogs.getPointer(window, &data);
	HWND parent = GetParent(window);

	if ((message == WM_KEYUP || message == WM_KEYDOWN) && wparam == VK_TAB) {
		if (message == WM_KEYDOWN) {
			bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
			SendMessage(parent, WM_USER + 219, shift, (LPARAM)window);
		}
		return 0;
	}
	if (message == OD_SUBCLASSED) {
		RECT window_rect;
		GetWindowRect(window, &window_rect);
		RECT client_rect;
		GetClientRect(window, &client_rect);
		RECT parent_rect;
		GetWindowRect(parent, &parent_rect);
		SetWindowPos(window, NULL, window_rect.left - parent_rect.left + 1,
		window_rect.top - parent_rect.top + 1, client_rect.right - 2,
		client_rect.bottom - 2, SWP_SHOWWINDOW);
		return 0;
	} else if (message == EM_LIMITTEXT) {
		data->textLimit = wparam;
		if (wparam) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			data->editText->truncate(static_cast<unsigned int>(data->textLimit));
#else
			data->editText->truncate(wparam);
#endif
		}
	} else if (message == WM_USER + 181 || message == WM_USER + 179 || message == WM_GETTEXTLENGTH) {
		if (message == WM_GETTEXTLENGTH) {
			return data->editText->length();
		}
		WideWstring *query_text = data->editText;
		if (message == WM_USER + 179) {
			wcsncpy((wchar_t *)lparam, query_text->get(), wparam);
			((wchar_t *)lparam)[wparam - 1] = 0;
			return wcslen((wchar_t *)lparam);
		}
		WideToCharString((char *)lparam, query_text->get(), wparam);
		((char *)lparam)[wparam - 1] = 0;
		return strlen((char *)lparam);
	} else {
		if (message == WM_USER + 180 || message == WM_USER + 178) {
			data->editText->clear();
			data->caretIndex = 0;
			data->scrollStart = 0;
			if (data->text != NULL) {
				data->editText->set(data->text);
			}
			if (data->textLimit) {
				data->editText->truncate((unsigned int)data->textLimit);
			}
			data->caretIndex = data->editText->length();
		}
		if (message == WM_KEYDOWN) {
			if (wparam == VK_RETURN) {
				SendMessage(parent, WM_USER + 218, 0, (LPARAM)window);
				if (data->styleFlags & ES_MULTILINE) {
					*data->editText += L"\r\n";
					WPARAM command = (unsigned short)GetWindowLong(window, GWL_ID) | 0x5010000;
					SendMessage(parent, WM_COMMAND, command, (LPARAM)window);
				}
				return 0;
			}
		} else if (message == WM_SETFOCUS) {
			data->caretBlink = 0;
			SetTimer(window, 0, 1000, NULL);
		} else if (message == WM_KILLFOCUS) {
			KillTimer(window, 0);
		} else if (message == WM_TIMER) {
			data->caretBlink ^= 1;
			InvalidateRect(window, NULL, FALSE);
		} else {
			if (message == WM_PAINT || message == WM_ERASEBKGND) {
				RECT display_rect;
				Get_Display_Rect(window, &display_rect);
				char paint_class[80];
				GetClassName(parent, paint_class, sizeof(paint_class));
				bool is_combo = strcmp(paint_class, "ComboBox") == 0;
				RECT update_rect;
				if (message == WM_PAINT && GetUpdateRect(window, &update_rect, FALSE)) {
					update_rect.left += display_rect.left;
					update_rect.right += display_rect.left;
					update_rect.top += display_rect.top;
					update_rect.bottom += display_rect.top;
				}
				Rect draw_rect;
				draw_rect.X = display_rect.left;
				draw_rect.Y = display_rect.top;
				draw_rect.Width = display_rect.right - display_rect.left + 1;
				draw_rect.Height = display_rect.bottom - display_rect.top + 1;
				CopyDimmedBackground(draw_rect, window, data->alpha);
				if (!is_combo) {
					DrawBeveledBorder(*AlternateSurface, draw_rect, 2, -1);
				}
				display_rect.left += 2;
				Rect text_rect;
				text_rect.X = display_rect.left;
				text_rect.Y = display_rect.top;
				text_rect.Width = display_rect.right - display_rect.left + 1;
				text_rect.Height = display_rect.bottom - display_rect.top + 1;
				DAT_00AC48C8 = data->caretBlink;
#if defined(YR_X64_DX11)
				Paint_Menu_Edit(window, *data, is_combo, text_rect, data->editText->get(), data->caretIndex,
					(data->styleFlags & ES_PASSWORD) != 0);
#else
				FUN_00623880(AlternateSurface, &text_rect, data->editText->get(),
				data->caretIndex, data->Font, OD_CONTROL_COLOR(Edit, PrimaryTextColor),
				&data->scrollStart, data->hasFocus,
				(data->styleFlags & ES_PASSWORD) != 0, 0, 0);
#endif
				ValidateRect(window, NULL);
			}
			if (message == WM_CONTEXTMENU) {
				return 1;
			}
			if (message == WM_MOUSEMOVE) {
				return 1;
			}
		}
		if (message == WM_KEYDOWN || message == WM_SETFOCUS || message == WM_KILLFOCUS ||
		message == WM_KEYUP || message == WM_SYSKEYDOWN || message == WM_SYSKEYUP ||
		message == WM_SYSCHAR || message == WM_SYSDEADCHAR || message == WM_LBUTTONDOWN) {
			char class_name[32];
			GetClassName(parent, class_name, sizeof(class_name));
			if (strcmp(class_name, "ComboBox") == 0) {
				InvalidateRect(parent, NULL, FALSE);
			}
			InvalidateRect(window, NULL, FALSE);
		}
		wchar_t ch = 0;
		if (message == WM_CHAR) {
			if (wparam > 31) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				ch = wparam < 256 && !IsWindowUnicode(window)
					? YR::Input::LayoutCharacter(unsigned(wparam)) : wchar_t(wparam);
#else
				ch = (wchar_t)wparam;
#endif
			}
		} else if (message == WM_KEYDOWN) {
			switch (wparam) {
			case VK_DELETE:
				if (data->caretIndex < (int)data->editText->length()) {
					data->editText->remove(data->caretIndex, 1);
					changed = 1;
				}
				handled = 1;
				break;
			case VK_BACK:
				if (data->caretIndex > 0) {
					data->editText->remove(--data->caretIndex, 1);
					changed = 1;
				}
				handled = 1;
				break;
			case VK_LEFT:
				if (data->caretIndex > 0) {
					--data->caretIndex;
					return 0;
				}
				handled = 1;
				break;
			case VK_RIGHT:
				if (data->caretIndex < (int)data->editText->length()) {
					++data->caretIndex;
					return 0;
				}
				handled = 1;
				break;
			case VK_END:
				data->caretIndex = data->editText->length();
				return 0;
			case VK_HOME:
				data->caretIndex = 0;
				return 0;
			default:
				break;
			}
		} else if (message == WM_IME_CHAR) {
			ch = ConvertIMECharToWide(wparam, lparam);
			handled = 1;
		} else if (message == WM_USER + 217) {
			ch = (wchar_t)wparam;
			handled = 1;
		}
		if (ch) {
			if ((!data->rejectChars || !wcschr(data->rejectChars, ch)) &&
			(!data->textLimit || (int)data->editText->length() < data->textLimit) &&
			ch > 31 && (!data->asciiOnly || ch < 256)) {
				data->editText->insert(ch, data->caretIndex++);
				changed = 1;
			}
			handled = 1;
		}
		if (changed) {
			int id = (unsigned short)GetWindowLong(window, GWL_ID);
			SendMessage(parent, WM_COMMAND, id | (EN_CHANGE << 16), (LPARAM)window);
			SendMessage(parent, WM_COMMAND, id | (EN_UPDATE << 16), (LPARAM)window);
		}
		if (handled) {
			return 0;
		}
	}
	return CallWindowProc(proc, window, message, wparam, lparam);
}


// FUNCTION: GAMEMD 0x006163A0
// OwnerDraw::CheckBoxButtonHandler
LRESULT CALLBACK OwnerDraw::CheckBoxButtonHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	OwnerDraw::WinData *data = Find_Data(window);

	if (data != NULL) {
	switch (message) {
	case BM_GETCHECK:
		return data->CheckBox.checkState;

	case BM_SETCHECK:
		data->CheckBox.checkState = wparam;
		InvalidateRect(window, NULL, FALSE);
		return 0;

	case WM_PAINT:
		if (data->paintDisabled == 0) {
			RECT client;
			GetClientRect(window, &client);
			Rect drect;
			RECT disprect;
			RECT trect;
			Get_Display_Rect(window, &trect);
			Get_Display_Rect(window, &disprect);
			drect = Rect(disprect.left, disprect.top, disprect.right - disprect.left, disprect.bottom - disprect.top);
			drect.Width = 18;
			drect.Height = 18;
			int style = GetWindowLong(window, GWL_STYLE);
			bool checked = data->CheckBox.checkState == 1;
			unsigned char skinned = data->skinned;
			unsigned char variant = data->variant;
			char name[64];
			if (skinned) {
				if (checked) {
					if (variant) {
						strcpy(name, "cce_i.pcx");
					} else {
						strcpy(name, "cce_il.pcx");
					}
				} else {
					if (variant) {
						strcpy(name, "cce_ir.pcx");
					} else {
						strcpy(name, "cue_i.pcx");
					}
				}
			} else {
				char letter = 'u';
				if (checked) {
					letter = 'c';
				}
				sprintf(name, "c%ce_i.pcx", letter);
			}
			Surface *image = SurfaceCache.GetSurface(name, NULL);
#if defined(YR_X64_DX11)
			if (Try_Menu_Paint(window, Menu_Paint_Dialog(window), AlternateSurface, [&](YR::Display::MenuPaint &paint) {
				const bool disabled = (style & WS_DISABLED) != 0;
				YR::Display::Menu_Image(paint, YR::Display::Menu_Rect(drect), image, false, {}, {},
					disabled ? OwnerDraw::DisabledOverlayAlpha : -1);
				if (data->text) {
					RECT clip = trect;
					clip.left += 26;
					DrawWideText(AlternateSurface, data->text, (LTRBStruct *)&clip, data->Font,
						YR::Display::Menu_Checkbox_Color(disabled), 4, 12, 0, 0, 0);
				}
			})) {
				ValidateRect(window, NULL);
				return 0;
			}
#endif
			int image_height = image->Get_Height();
			Rect srect(0, 0, image->Get_Width(), image_height);
			AlternateSurface->Blit_From(drect, *image, srect, false, true);
			if (style & WS_DISABLED) {
				ODFillRectTrans(&drect, AlternateSurface, 0, OwnerDraw::DisabledOverlayAlpha);
			}
			trect.left += 26;
			if (data->text) {
				int color = OD_CONTROL_COLOR(Checkbox, OwnerDraw::PrimaryTextColor);
				if (style & WS_DISABLED) {
					color = OD_CONTROL_COLOR(CheckboxDisabled, OwnerDraw::DisabledTextColor);
				}
				OwnerDraw::DrawWideText(AlternateSurface, data->text, (LTRBStruct *)&trect, data->Font, color, 4, 0xc, 0, 0, 0);
			}
			ValidateRect(window, NULL);
			return 0;
		}
		break;

	case WM_LBUTTONDOWN:
	case WM_LBUTTONDBLCLK: {
		POINT pt;
		pt.x = lparam & 0xffff;
		pt.y = (unsigned int)lparam >> 16;
		if (pt.x < 18 && pt.y < 18) {
			int checked = data->CheckBox.checkState != 1;
			data->CheckBox.checkState = checked;
			InvalidateRect(window, NULL, FALSE);
			VocClass::PlayGlobal(Rule->GUICheckboxSound, 1.0f, 0x2000);
			HWND parent = GetParent(window);
			SendMessage(parent, WM_COMMAND, MAKEWPARAM(GetWindowLong(window, GWL_ID), checked), (LPARAM)window);
			return(0);
		} else {
			return(0);
		}
	}

	case OD_SUBCLASSED: {
		WNDPROC proc = NULL;
		WNDPROC *found = NULL;
		if (OwnerDraw::DialogProcs.getPointer(window, &found) && found) {
			proc = *found;
		}
		data->CheckBox.checkState = CallWindowProc(proc, window, BM_GETCHECK, 0, 0);
		break;
	}

	case WM_USER + 229: {
		unsigned char value = lparam != 0;
		unsigned char old = data->variant;
		data->skinned = value;
		if (old != value) {
			InvalidateRect(window, NULL, FALSE);
		}
		break;
	}

	case WM_SETFOCUS:
	case WM_KILLFOCUS:
		InvalidateRect(window, NULL, FALSE);
		break;

	case WM_USER + 230: {
		unsigned char value = lparam != 0;
		unsigned char old = data->variant;
		data->variant = value;
		if (old != value) {
			InvalidateRect(window, NULL, FALSE);
		}
		break;
	}

	case WM_USER + 231:
		return data->variant;
	}

	WNDPROC proc = NULL;
	WNDPROC *found = NULL;
	if (OwnerDraw::DialogProcs.getPointer(window, &found) && found) {
		proc = *found;
	}
	return CallWindowProc(proc, window, message, wparam, lparam);
	}
	return 0;
}

namespace OwnerDraw {
LRESULT CALLBACK AutoRadioButtonHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
}

// FUNCTION: GAMEMD 0x00616980
// OwnerDraw::AutoRadioButtonHandler
LRESULT CALLBACK OwnerDraw::AutoRadioButtonHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	OwnerDraw::WinData *data = Find_Data(window);

	RECT drect;
	memset(&drect, 0, sizeof(drect));
	Get_Display_Rect(window, &drect);

	Rect origin;
	origin.X = drect.left;
	origin.Y = drect.top;
	origin.Width = drect.right - drect.left;
	origin.Height = drect.bottom - drect.top;

	RECT crect;
	memset(&crect, 0, sizeof(crect));
	GetClientRect(window, &crect);

	int state = data->CheckBox.checkState;
	LONG style = GetWindowLong(window, GWL_STYLE);

	switch (message) {
	case WM_PAINT: {
		Rect rect = origin;
		unsigned color = OD_CONTROL_COLOR(Radio, OwnerDraw::PrimaryTextColor);
		Surface *image;

		if (data->cachedSurface == NULL) {
			Surface *surface = new BSurface(crect.right + 1, crect.bottom + 1, 2);
			data->cachedSurface = surface;
			OwnerDraw::CachedSurfaceCount++;

			Rect dest(0, 0, crect.right + 1, crect.bottom + 1);
			Rect src(drect.left, drect.top, crect.right + 1, crect.bottom + 1);

#if defined(YR_X64_DX11)
			Read_Menu_Transition(src);
#endif
			surface->Blit_From(dest, *AlternateSurface, src);
		}

#if defined(YR_X64_DX11)
		if (Try_Menu_Button(window, *data, drect, state, style, true)) {
			ValidateRect(window, NULL);
			return 0;
		}
#endif
		if (data->image != NULL) {
			image = data->image;
			if ((state & 1) && data->altImage != NULL) {
				image = data->altImage;
			}

			Rect src = rect;
			src.X = 0;
			src.Y = 0;
			AlternateSurface->Blit_From(rect, *image, src);

		} else {
			char updown = 'u';
			if (state & 1) {
				updown = 'd';
			}
			if (style & WS_DISABLED) {
				updown = 'u';
			}

			int widths[2] = {7, 7};
			int margins[2] = {10, 10};
			int heights[2] = {24, 30};

			int index = 0;
			for (unsigned int i = 0; i < 2; i++) {
				if (heights[i] > rect.Height && i != 0) {
					break;
				}
				index = i;
			}

			int height = heights[index];
			int w = widths[index];
			int margin = margins[index];

			if (data->cachedSurface != NULL) {
				Rect cachesrc(0, 0, crect.right + 1, crect.bottom + 1);
				Rect cachedest(drect.left, drect.top, crect.right + 1, crect.bottom + 1);
				AlternateSurface->Blit_From(cachedest, *data->cachedSurface, cachesrc);
				InvalidateRect(window, NULL, FALSE);
			}

			origin.Y += (rect.Height - height) / 2;
			if (state & 1) {
				origin.Y += 2;
			}

			Rect destrect;
			Rect sourcerect;
			char buffer[40];

			sprintf(buffer, "b%c%c_li%d.pcx", updown, 'e', height);
			image = SurfaceCache.GetSurface(buffer);
			origin.Height = image->Get_Height();
			destrect = origin;
			destrect.Width = w;
			sourcerect.Width = w;
			sourcerect.Y = 0;
			sourcerect.X = 0;
			destrect.Height = height;
			sourcerect.Height = height;
			AlternateSurface->Blit_From(destrect, *image, sourcerect);

			sprintf(buffer, "b%c%c_mi%d.pcx", updown, 'e', height);
			image = SurfaceCache.GetSurface(buffer);
			Rect midrect = origin;
			midrect.X += w;
			midrect.Width -= margin;
			midrect.Height = image->Get_Height();
			SurfaceCache.Draw(midrect, *AlternateSurface, *image, 0, 0);

			sprintf(buffer, "b%c%c_ri%d.pcx", updown, 'e', height);
			image = SurfaceCache.GetSurface(buffer);
			destrect = origin;
			destrect.X += origin.Width - margin;
			destrect.Width = margin;
			destrect.Height = image->Get_Height();
			sourcerect.Height = destrect.Height;
			sourcerect.Y = 0;
			sourcerect.X = 0;
			sourcerect.Width = destrect.Width;
			AlternateSurface->Blit_From(destrect, *image, sourcerect);
		}

		if (data->image == NULL && data->text) {
			RECT client;
			GetClientRect(window, &client);

			Rect text_rect(
				origin.X,
				origin.Y + 1,
				origin.Width + origin.X - 2,
				origin.Height + origin.Y - 2);
			if (state & 1) {
				text_rect.X += 2;
				text_rect.Y += 4;
			}
			OwnerDraw::DrawWideText(AlternateSurface, data->text, (LTRBStruct *)&text_rect, data->Font, color, 5, 0xc, 0, 0, 0);
		}

		if (style & WS_DISABLED) {
			ODFillRectTrans(&rect, AlternateSurface, 0, 128);
		}
		ValidateRect(window, NULL);
		return 0;
	}

	case BM_GETCHECK:
		return data->CheckBox.checkState;

	case BM_SETCHECK:
		data->CheckBox.checkState = wparam;
		InvalidateRect(window, NULL, TRUE);
		break;

	case WM_LBUTTONDOWN:
	case WM_LBUTTONDBLCLK:
		if (data->CheckBox.checkState == 0) {
			data->CheckBox.checkState = 1;
			InvalidateRect(window, NULL, TRUE);
			VocClass::PlayGlobal(Rule->GenericClick, 1.0f, 0x2000);
			break;
		}
		return 0;

	case WM_LBUTTONUP: {
		LockWindowUpdate(GetParent(window));
		WNDPROC proc = NULL;
		WNDPROC *found = NULL;
		if (OwnerDraw::DialogProcs.getPointer(window, &found) && found) {
			proc = *found;
		}
		LRESULT result = CallWindowProc(proc, window, WM_LBUTTONUP, wparam, lparam);
		LockWindowUpdate(NULL);
		return result;
	}

	case OD_SUBCLASSED: {
		WNDPROC proc = NULL;
		WNDPROC *found = NULL;
		if (OwnerDraw::DialogProcs.getPointer(window, &found) && found) {
			proc = *found;
		}
		data->CheckBox.checkState = CallWindowProc(proc, window, BM_GETCHECK, 0, 0);
		break;
	}
	}

	WNDPROC proc = NULL;
	WNDPROC *found = NULL;
	if (OwnerDraw::DialogProcs.getPointer(window, &found) && found) {
		proc = *found;
	}
	return CallWindowProc(proc, window, message, wparam, lparam);
}

namespace OwnerDraw {
LRESULT CALLBACK ScrollBarHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
}
void ODDrawEdgeGlows(Surface & surface, Rect const & rect, BOOL raised, int count, int left_alpha, int top_alpha, int right_alpha, int bottom_alpha);
void ODDrawArrowBitmap(Surface * surface, Rect const & rect, BOOL upward, BOOL pressed, bool dark);

void __fastcall FUN_0072A9E0(Rect * rect, int amount);
void __fastcall FUN_00735060(wchar_t * dest, char const * source, int limit);
char * __fastcall FUN_007350C0(wchar_t const * text);
extern char DAT_00889F64[];

static inline WNDPROC Find_Original_Proc(HWND &window)
{
	WNDPROC proc = NULL;
	OwnerDraw::DialogProcs.getValue(window, proc);
	return proc;
}

static inline int Line_Height(BitFont *font)
{
	return font->field_1C;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static void Set_List_Box_Font_Height(HWND window, BitFont *font)
{
	if (!font) font = BitFont::Instance;
	if (font) ListBox_SetItemHeight(window, -1, Line_Height(font) + 2);
}
#endif

// FUNCTION: GAMEMD 0x00617250
LRESULT CALLBACK OwnerDraw::ComboBoxHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	static wchar_t _buffer[256];
	LRESULT result = 0;
	int wide = 1;
	bool pass_on = true;
	WNDPROC proc = NULL;
	OwnerDraw::DialogProcs.getValue(window, proc);

	RECT display_rect;
	Get_Display_Rect(window, &display_rect);
	RECT client_rect;
	GetClientRect(window, &client_rect);
	RECT window_rect;
	GetWindowRect(window, &window_rect);

	OwnerDraw::WinData *data = Find_Data(window);
	if (data == NULL) {
		return CallWindowProc(proc, window, message, wparam, lparam);
	}

	wchar_t converted[0x1400];
	switch (message) {
	case WM_DESTROY:
		SendMessage(window, CB_SHOWDROPDOWN, FALSE, 0);
		break;

	case CB_GETITEMDATA:
	case CB_SETITEMDATA:
	case 0x199:
	case 0x19A: {
		result = CallWindowProc(proc, window, CB_GETITEMDATA, wparam, 0);
		pass_on = false;
		if (result != CB_ERR) {
			if (result == 0) {
				result = CB_ERR;
			} else {
				OwnerDraw::WinNode *item = (OwnerDraw::WinNode *)result;
				if (message == CB_GETITEMDATA || message == 0x199) {
					result = item->id;
				} else {
					item->id = lparam;
				}
			}
		}
		break;
	}

	case CB_GETCURSEL:
		result = data->ComboBox.reservedF8[0];
		pass_on = false;
		break;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	case CB_GETDROPPEDSTATE:
		// The native combo never opens its list. The custom window owns
		// both the visible rows and capture, so it is the authoritative state.
		result = data->ComboBox.dropdown != NULL;
		pass_on = false;
		break;
#endif

	case CB_SETCURSEL: {
		data->ComboBox.reservedF8[0] = wparam;
		if (wparam != CB_ERR) {
			OwnerDraw::WinNode *item = (OwnerDraw::WinNode *)CallWindowProc(proc, window, CB_GETITEMDATA, wparam, 0);
			if (item != (OwnerDraw::WinNode *)CB_ERR && item != NULL) {
				if (item->data) {
					SendMessage(window, 0x4B2, 0, (LPARAM)item->text);
				} else {
					char buffer[128];
					::WideToCharString(buffer, item->text, -1);
					SendMessage(window, 0x4B4, 0, (LPARAM)buffer);
				}
			}
		} else {
			SendMessage(window, 0x4B4, 0, (LPARAM)DAT_00889F64);
		}
		if ((GetWindowLong(window, GWL_STYLE) & 3) == CBS_DROPDOWN) {
			pass_on = false;
		}
		InvalidateRect(window, NULL, FALSE);
		break;
	}

	case CB_SHOWDROPDOWN: {
		result = 1;
		pass_on = false;
		if (wparam == 0) {
			if (data->ComboBox.dropdown != NULL) {
				HWND dropdown_window = data->ComboBox.dropdown;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// Capture may already belong to another control or application.
				// Detach first because ReleaseCapture reenters the popup handler.
				data->ComboBox.dropdown = NULL;
				const auto* drop = Find_Data(dropdown_window);
				const HWND capture = GetCapture();
				if (capture == dropdown_window || (drop && capture && capture == drop->attachedWindow)) ReleaseCapture();
#else
				ReleaseCapture();
				SendMessage(GetParent(window), OD_SETTOP, (WPARAM)dropdown_window, 0);
#endif

				DestroyWindow(dropdown_window);

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
				OwnerDraw::WinData *dropdown_data = Find_Data(dropdown_window);
				if (dropdown_data != NULL && dropdown_data->cachedSurface != NULL) {
					delete dropdown_data->cachedSurface;
					dropdown_data->cachedSurface = NULL;
					OwnerDraw::CachedSurfaceCount--;
				}

				OwnerDraw::Dialogs.remove(dropdown_window);
				data->ComboBox.dropdown = NULL;
#endif
			}
			break;
		}

		if (data->ComboBox.dropdown != NULL) {
			break;
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// CB_GETDROPPEDCONTROLRECT is in desktop coordinates. Only its
		// height is meaningful here. Position and clip the child popup
		// entirely in the parent client area, even on a second monitor.
		const HWND parent = GetParent(window);
		RECT area{}, native{};
		const int itemHeight = int(SendMessage(window, CB_GETITEMHEIGHT, 0, 0));
		const int count = int(SendMessage(window, CB_GETCOUNT, 0, 0));
		if (itemHeight <= 0 || count <= 0 || !GetClientRect(parent, &area) ||
			!SendMessage(window, CB_GETDROPPEDCONTROLRECT, 0, (LPARAM)&native)) {
			result = FALSE;
			break;
		}
		POINT anchor{};
		MapWindowPoints(window, parent, &anchor, 1);
		const int below = anchor.y + client_rect.bottom + 1;
		const int downRows = (area.bottom - below) / itemHeight;
		const int upRows = (anchor.y - 1) / itemHeight;
		const int limit = data->ComboBoxMaxVisibleDropItems > 0 ? data->ComboBoxMaxVisibleDropItems :
			(std::max)(1, int(native.bottom - native.top) / itemHeight);
		const int requested = (std::min)(count, limit);
		const bool above = downRows < requested && upRows > downRows;
		const int rows = (std::min)(requested, above ? upRows : downRows);
		if (rows <= 0) {
			result = FALSE;
			break;
		}
		const int height = rows * itemHeight;
		const int x = anchor.x;
		const int top = above ? anchor.y - 1 - height : below;
#else
		RECT parent_rect;
		Get_Display_Rect(GetParent(window), &parent_rect);

		RECT drop_rect;
		SendMessage(window, CB_GETDROPPEDCONTROLRECT, 0, (LPARAM)&drop_rect);
		if (drop_rect.bottom > parent_rect.bottom) {
			drop_rect.bottom = parent_rect.bottom;
		}

		int item_height = SendMessage(window, CB_GETITEMHEIGHT, 0, 0);
		int height = drop_rect.bottom - drop_rect.top;
		int visible = (height - 1) / item_height;
		int count = SendMessage(window, CB_GETCOUNT, 0, 0);
		if (count < 1) {
			count = 1;
		}
		if (data->ComboBoxMaxVisibleDropItems > 0) {
			if (count >= data->ComboBoxMaxVisibleDropItems) {
				count = data->ComboBoxMaxVisibleDropItems;
			}
			height = count * item_height + 1;
		} else if (visible > count) {
			height = count * item_height + 1;
		}

		if (display_rect.bottom + height > parent_rect.bottom) {
			height = parent_rect.bottom - display_rect.bottom;
			if (height < item_height) {
				height = parent_rect.bottom - display_rect.bottom;
			}
		}

		RECT parent_display;
		RECT combo_display;
		HWND parent = GetParent(window);
		Get_Display_Rect(parent, &parent_display);
		Get_Display_Rect(window, &combo_display);

		int x = combo_display.left - parent_display.left;
		int y = combo_display.top - parent_display.top;
		const int top = client_rect.bottom + y + 1;
		height -= height % item_height;
#endif
		HWND dropdown_window = CreateWindowEx(
			0,
			"ComboDropWin",
			NULL,
			WS_CHILD,
			x,
			top,
			client_rect.right,
			height,
			GetParent(window),
			NULL,
			ProgramInstance,
			window);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!dropdown_window) {
			result = FALSE;
			break;
		}
#endif

		OwnerDraw::WinData *dropdown_data = NULL;
		if (!OwnerDraw::Dialogs.getPointer(dropdown_window, &dropdown_data)) {
			OwnerDraw::WinData tmp;
			OwnerDraw::Dialogs.add(dropdown_window, tmp);
		}

		FUN_0053E3C0(dropdown_window);
		FUN_0053E3C0(dropdown_window);
		SendMessage(dropdown_window, 0x7E8, 0, 0);
		SendMessage(GetParent(window), OD_SETTOP, (WPARAM)dropdown_window, 1);
		SetCapture(dropdown_window);
		ShowWindow(dropdown_window, SW_SHOWNORMAL);

		data->ComboBox.dropdown = dropdown_window;
		break;
	}

	case WM_COMMAND:
		if (HIWORD(wparam) == EN_CHANGE) {
			if ((GetWindowLong(window, GWL_STYLE) & 3) != 3) {
				SendMessage(GetParent(window), message, MAKEWPARAM(GetDlgCtrlID(window), CBN_EDITCHANGE), (LPARAM)window);
				pass_on = false;
			}
		}
		break;

	case WM_DELETEITEM: {
		DELETEITEMSTRUCT *item = (DELETEITEMSTRUCT *)lparam;
		data->Remove_Node((OwnerDraw::WinNode *)item->itemData);
		if (data->ComboBox.reservedF8[0] == (int)item->itemID) {
			data->ComboBox.reservedF8[0] = -1;
		}
		break;
	}

	case WM_LBUTTONDOWN:
	case WM_LBUTTONDBLCLK:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	{
		const POINTS point = MAKEPOINTS(lparam);
		const POINT client_point{point.x, point.y};
		const LONG style = GetWindowLong(window, GWL_STYLE);
		// Dropdown-list fields have no editable part. Their text and arrow
		// are one hit target, including the narrow color/position/team fields.
		if (!(style & WS_DISABLED) && PtInRect(&client_rect, client_point)
			&& ((style & 3) == CBS_DROPDOWNLIST || point.x >= client_rect.right - 20)) {
			VocClass::PlayGlobal(Rule->GUIComboOpenSound, 1.0f, 0x2000);
			PostMessage(window, CB_SHOWDROPDOWN, !data->ComboBox.dropdown, 0);
		}
		result = 0;
		pass_on = false;
		break;
	}
#else
		VocClass::PlayGlobal(Rule->GUIComboOpenSound, 1.0f, 0x2000);
		if ((unsigned short)LOWORD(lparam) > client_rect.right - 20) {
			BOOL show = (SendMessage(window, CB_GETDROPPEDSTATE, 0, 0) != 1);
			PostMessage(window, CB_SHOWDROPDOWN, show, 0);
		}
		result = 0;
		pass_on = false;
		break;
#endif

	case 0x4DA:
	case 0x4DB: {
		HWND parent = GetParent(window);
		SendMessage(parent, message, wparam, lparam);
		break;
	}

	case 0x4B8:
	case 0x4B9:
	case 0x4BA:
		FUN_00735060(converted, (char const *)lparam, 0x1400);
		lparam = (LPARAM)converted;
		// Fall through to the wide-character search.

	case 0x4BE:
	case 0x4BF:
	case 0x4C0: {
		int count = CallWindowProc(proc, window, CB_GETCOUNT, 0, 0);
		int found_it = 0;
		pass_on = false;
		if (count == CB_ERR) {
			break;
		}
		for (int i = wparam; i < count && !found_it; i++) {
			result = CallWindowProc(proc, window, CB_GETITEMDATA, i, 0);
			if (result != CB_ERR) {
				OwnerDraw::WinNode *item = (OwnerDraw::WinNode *)result;
				if (message == 0x4B9 || message == 0x4BF) {
					found_it = (_wcsicmp((wchar_t const *)lparam, item->text) == 0);
				} else {
					found_it = (_wcsnicmp((wchar_t const *)lparam, item->text, wcslen((wchar_t const *)lparam)) == 0);
				}
				result = i;
			}
		}
		if (!found_it) {
			result = CB_ERR;
		} else if (message == 0x4BA || message == 0x4C0) {
			result = CallWindowProc((WNDPROC)OwnerDraw::ComboBoxHandler, window, CB_SETCURSEL, result, 0);
		}
		break;
	}

	case 0x4BB:
	case 0x4BC:
		wide = 0;

	case 0x4C1:
	case 0x4C2: {
		if (message == 0x4BC || message == 0x4C2) {
			if (!wide) {
				result = CallWindowProc(proc, window, CB_ADDSTRING, 0, lparam);
			} else {
				result = CallWindowProc(proc, window, CB_ADDSTRING, 0, (LPARAM)FUN_007350C0((wchar_t const *)lparam));
			}
		} else {
			if (!wide) {
				result = CallWindowProc(proc, window, CB_INSERTSTRING, wparam, lparam);
			} else {
				result = CallWindowProc(proc, window, CB_INSERTSTRING, wparam, (LPARAM)FUN_007350C0((wchar_t const *)lparam));
			}
		}
		pass_on = false;
		if (result == CB_ERR || result == CB_ERRSPACE) {
			break;
		}
		int index = result;
		int length;
		if (wide) {
			length = wcslen((wchar_t const *)lparam);
		} else {
			length = strlen((char const *)lparam);
		}
		OwnerDraw::WinNode *node = data->Add_Node(length);
		if (node != NULL) {
			node->data = wide;
			if (wide) {
				wcscpy(node->text, (wchar_t const *)lparam);
			} else {
				FUN_00735060(node->text, (char const *)lparam, -1);
			}
			result = CallWindowProc(proc, window, CB_SETITEMDATA, index, (LPARAM)node);
			if (result != CB_ERR && result != CB_ERRSPACE) {
				result = index;
				break;
			}
		} else {
			result = CB_ERRSPACE;
		}
		CallWindowProc(proc, window, CB_DELETESTRING, index, 0);
		if (node != NULL) {
			data->Remove_Node(node);
		}
		break;
	}

	case WM_SETFOCUS:
	case WM_SETTEXT:
	case WM_GETTEXT:
	case WM_GETTEXTLENGTH:
	case CB_LIMITTEXT:
	case 0x4B2:
	case 0x4B3:
	case 0x4B4:
	case 0x4B5: {
		if ((GetWindowLong(window, GWL_STYLE) & 3) == 3) {
			break;
		}
		HWND child = GetWindow(window, GW_CHILD);
		while (child) {
			char class_name[16];
			GetClassName(child, class_name, sizeof(class_name));
			if (stricmp(class_name, "listbox") == 0) {
				if (message == WM_SETFOCUS) {
					SetFocus(child);
					result = 0;
				} else if (message == CB_LIMITTEXT) {
					result = SendMessage(child, EM_LIMITTEXT, wparam, lparam);
				} else {
					result = SendMessage(child, message, wparam, lparam);
				}
			}
			child = GetWindow(child, GW_HWNDNEXT);
		}
		pass_on = false;
		break;
	}

	case 0x4BD:
		wide = 0;

	case CB_GETLBTEXTLEN:
	case 0x4C3:
	case 0x4D0: {
		if (lparam != 0 && message != CB_GETLBTEXTLEN && message != 0x4D0) {
			if (wide) {
				*(wchar_t *)lparam = 0;
			} else {
				*(char *)lparam = 0;
			}
		}
		pass_on = false;
		result = wparam;
		if (result != CB_ERR) {
			result = CallWindowProc(proc, window, CB_GETITEMDATA, wparam, 0);
			if (result != CB_ERR && result != 0) {
				OwnerDraw::WinNode *item = (OwnerDraw::WinNode *)result;
				if (message == 0x4D0) {
					result = item->data;
				} else {
					result = wcslen(item->text);
					if (message == 0x4C3 || message == 0x4BD) {
						if (wide) {
							wcscpy((wchar_t *)lparam, item->text);
						} else {
							::WideToCharString((char *)lparam, item->text, -1);
						}
					}
				}
			}
		}
		if (result < 0) {
			result = 0;
		}
		break;
	}

	case WM_ERASEBKGND:
		result = 0;
		pass_on = false;
		break;

	case OD_SETCOLOR:
		if (wparam < 50) {
			data->ComboBox.itemColors[wparam] = lparam;
		}
		break;

	case 0x4DD:
		data->ComboBox.playerSwatches = (lparam == 2);
		data->UseItemColorOverrides = (lparam == 1 || data->ComboBox.playerSwatches);
		break;

	case 0x4F1:
		data->disabled = (lparam == 1);
		break;

	case 0x4DE:
		data->ComboBoxMaxVisibleDropItems = lparam;
		break;

	case 0x4E8: {
		HWND dropdown_window = data->ComboBox.dropdown;
		LRESULT drop_result = CB_ERR;
		if (dropdown_window != NULL) {
			RECT combo_window;
			RECT drop_window;
			GetWindowRect(window, &combo_window);
			GetWindowRect(dropdown_window, &drop_window);
			lparam = MAKELPARAM(combo_window.left - drop_window.left + lparam, HIWORD(lparam) - drop_window.top + combo_window.top);
			drop_result = SendMessage(dropdown_window, 0x4E8, 0, lparam);
		}
		return(drop_result);
	}

	case OD_SUBCLASSED: {
		if (!data->itemHeightSet || SendMessage(window, CB_GETITEMHEIGHT, 0, 0) != Line_Height(data->Font) + 6) {
			SendMessage(window, CB_SETITEMHEIGHT, (WPARAM)-1, Line_Height(data->Font) + 2);
			SendMessage(window, CB_SETITEMHEIGHT, 0, Line_Height(data->Font) + 6);
			data->itemHeightSet = 1;
		}
		data->ComboBox.reservedF8[0] = -1;
		for (int i = 0; i < 50; i++) {
			data->ComboBox.itemColors[i] = -1;
		}
		pass_on = false;
		break;
	}

	case WM_PAINT: {
		BitFont *font = data->Font;
		LRESULT dropped = SendMessage(window, CB_GETDROPPEDSTATE, 0, 0);
		RECT wrect;
		GetWindowRect(window, &wrect);
		RECT dropped_rect;
		SendMessage(window, CB_GETDROPPEDCONTROLRECT, 0, (LPARAM)&dropped_rect);

		dropped_rect.top += (display_rect.bottom - display_rect.top + 1);
		dropped_rect.bottom = dropped_rect.bottom + display_rect.top - display_rect.bottom - 1;

		Rect rect(display_rect.left, display_rect.top, display_rect.right - display_rect.left, 24);

		int width = display_rect.right - display_rect.left;
		int height = display_rect.bottom - display_rect.top;
		Rect dst_rect(0, 0, width, height);

		HWND parent = GetParent(window);
		OwnerDraw::WinData *parent_data = NULL;
		if (parent) {
			OwnerDraw::Dialogs.getPointer(parent, &parent_data);
		}

		RECT parent_rect;
		Get_Display_Rect(parent, &parent_rect);

		Rect src_rect = dst_rect;
		if (parent_data != NULL && parent_data->cachedSurface != NULL) {
			src_rect.X += display_rect.left - parent_rect.left;
			src_rect.Y += display_rect.top - parent_rect.top;
		}

#if defined(YR_X64_DX11)
		auto drawCombo = [&](YR::Display::MenuPaint *paint) {
		const LONG style = GetWindowLong(window, GWL_STYLE);
		if (paint) {
			if (height < rect.Height || width < 20) { paint->failed = true; return; }
			RECT area = YR::Display::Menu_Rect(rect);
			YR::Display::Menu_Image(*paint, area,
				data->cachedSurface ? data->cachedSurface : parent_data ? parent_data->cachedSurface : nullptr,
				false, {rect.Width, rect.Height}, data->cachedSurface ? POINT{} : POINT{src_rect.X, src_rect.Y},
				data->alpha);
			if (paint->failed) return;
			// Cached backgrounds have already been dimmed once. The second
			// and disabled passes each round to RGB565 before the next one.
			auto &quad = paint->quads.back();
			quad.mode = 7;
			quad.key = (data->cachedSurface ? 1u : 2u) + ((style & WS_DISABLED) != 0);
			InflateRect(&area, 2, 2);
			YR::Display::Menu_Bevel(*paint, area);
			YR::Display::Menu_Arrow(*paint, {display_rect.right - 19, rect.Y + 1}, dropped, dropped,
				data->disabled == 1, (style & WS_DISABLED) ? data->alpha : -1);
		} else {
#endif
		if (data->cachedSurface == NULL) {
			Surface *surface = new BSurface(width, height, 2);
			data->cachedSurface = surface;
			OwnerDraw::CachedSurfaceCount++;

			if (parent_data != NULL && parent_data->cachedSurface != NULL) {
				surface->Blit_From(dst_rect, *parent_data->cachedSurface, src_rect, false, true);
			}

			int total = width * height;
			unsigned short *surfptr = (unsigned short *)surface->Lock();
			if (total > 0) {
				for (int i = 0; i < total; ++i) {
					surfptr[i] = OD_Blend_Color(surfptr[i], 0, data->alpha);
				}
			}
			if (surfptr != NULL) {
				surface->Unlock();
			}
		}

		OwnerDraw::CopyDimmedBackground(rect, window, data->alpha);
		ODFillRectTrans(&rect, AlternateSurface, 0, data->alpha);

		LONG style = GetWindowLong(window, GWL_STYLE);
		int color;
		if (data->disabled) {
			color = ODColorToHiColor(OwnerDraw::AltBorderColor);
			if (style & WS_DISABLED) {
				color = ODColorToHiColor(OwnerDraw::AltDisabledBorderColor);
			}
		} else {
			color = ODColorToHiColor(OwnerDraw::DefaultBorderColor);
			if (style & WS_DISABLED) {
				color = ODColorToHiColor(OwnerDraw::DisabledBorderColor);
			}
		}
		OwnerDraw::DrawBeveledBorder(*AlternateSurface, rect, 2, color);

#if !defined(YR_X64_DX11)
		Rect text_area = rect;
		text_area.Width = rect.Width - 20;
#endif

		Rect arrow_rect = rect;
		arrow_rect.X = display_rect.right - 19;
		arrow_rect.Y += 1;
		ODDrawArrowBitmap(AlternateSurface, arrow_rect, dropped, dropped, data->disabled == 1);

		if (style & WS_DISABLED) {
			ODFillRectTrans(&rect, AlternateSurface, 0, data->alpha);
		}

#if defined(YR_X64_DX11)
		}
		Rect text_area = rect;
		text_area.Width = rect.Width - 20;
#endif
		if ((style & 3) == 3) {
			int sel = CallWindowProc(proc, window, CB_GETCURSEL, 0, 0);
			HWND owner = window;
			WNDPROC item_proc = Find_Original_Proc(owner);
			_buffer[0] = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			LRESULT item = CallWindowProc(item_proc, owner, 0x199, sel, 0);
#else
			int item = CallWindowProc(item_proc, owner, 0x199, sel, 0);
#endif
			if (item == -1 || item == 0) {
				item = CallWindowProc(item_proc, owner, CB_GETITEMDATA, sel, 0);
			}
			if (item != -1 && item != 0) {
				Copy_Wide_Text(_buffer, ((OwnerDraw::WinNode *)item)->text, 256);
			}

			int text_color = OD_CONTROL_COLOR(Combobox, OwnerDraw::PrimaryTextColor);
			if (data->disabled) {
				if (style & WS_DISABLED) {
					text_color = OwnerDraw::AltDisabledTextColor;
				} else {
					text_color = OwnerDraw::AltComboTextColor;
				}
			} else if (style & WS_DISABLED) {
				text_color = OD_CONTROL_COLOR(ComboDisabled, OwnerDraw::DisabledTextColor);
			}

			const int swatch = data->ComboItemColor(window, sel);
			if (data->UseItemColorOverrides && swatch >= 0) {
				Rect fill = text_area;
				FUN_0072A9E0(&fill, 2);
				text_color = swatch;
#if defined(YR_X64_DX11)
				if (paint) paint->Fill(YR::Display::Menu_Rect(fill), ODColorToHiColor(text_color));
				else
#endif
				AlternateSurface->Fill_Rect(fill, ODColorToHiColor(text_color));
			}

			int max_width = client_rect.right - 20;
			int len = wcslen(_buffer);
			int text_width = font->String_Pixel_Width(_buffer, 0);
			while (len != 0 && text_width > max_width) {
				_buffer[--len] = 0;
				wcscat(_buffer, L"...");
				text_width = font->String_Pixel_Width(_buffer, 0);
			}

			RECT text_rect = display_rect;
			text_rect.left += 2;
			OwnerDraw::DrawWideText(AlternateSurface, _buffer, (LTRBStruct *)&text_rect, font, text_color, 4, 0xc, 0, 0, 0);
#if defined(YR_X64_DX11)
			result = 0;
		}
		};
		if (!Try_Menu_Paint(window, Menu_Paint_Dialog(window), AlternateSurface,
			[&](YR::Display::MenuPaint &paint) { drawCombo(&paint); })) drawCombo(nullptr);
#else
			ValidateRect(window, NULL);
			result = 0;
			pass_on = false;
			break;
		}
#endif

		ValidateRect(window, NULL);
		pass_on = false;
		break;
	}
	}

	if (pass_on) {
		WNDPROC original = Find_Original_Proc(window);
		result = CallWindowProc(original, window, message, wparam, lparam);
	}
	return(result);
}

// FUNCTION: GAMEMD 0x0061C690
// OwnerDraw::ScrollBarHandler
LRESULT CALLBACK OwnerDraw::ScrollBarHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	RECT client_rect;
	RECT display_rect;
	GetClientRect(window, &client_rect);
	Get_Display_Rect(window, &display_rect);

	client_rect.bottom -= 2 * OwnerDraw::ControlInsetPx;
	client_rect.right -= 2 * OwnerDraw::ControlInsetPx;

	display_rect.left += OwnerDraw::ControlInsetPx;
	display_rect.right -= OwnerDraw::ControlInsetPx;
	display_rect.top += OwnerDraw::ControlInsetPx;
	display_rect.bottom -= OwnerDraw::ControlInsetPx;

	OwnerDraw::WinData *data = Find_Data(window);
	if (data == NULL) {
		return 0;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (data->ownerWindow && data->ownerWindow == ComboDropActiveDropHwnd
		&& (message == WM_CANCELMODE || (message == WM_CAPTURECHANGED
			&& reinterpret_cast<HWND>(lparam) != data->ownerWindow
			&& reinterpret_cast<HWND>(lparam) != window))) {
		// A screen switch can take capture while the popup's scrollbar is
		// being dragged, so the list itself receives no capture-change event.
		SendMessage(data->ownerWindow, WM_CANCELMODE, 0, 0);
		return 0;
	}
#endif
	bool keep_parent_capture = false;
	if (data->ScrollBar.keepCapture) {
		keep_parent_capture = true;
	}
	int message_result = data->ScrollBar.result;
	int dragging = data->ScrollBar.dragging;
	int range = data->ScrollBar.range;
	int position = data->ScrollBar.position;
	int up_pressed = data->ScrollBar.upPressed;
	int down_pressed = data->ScrollBar.downPressed;

	if (!range) {
		range = 100;
	}

	int grip_top = 0;
	int grip_bottom = 0;
	int scroll_code = 0;

	int width = client_rect.right - client_rect.left;
	int travel = client_rect.bottom - client_rect.top - 44;
	int grip_height = (int)((double)travel - log((double)(range + 1)) * (double)travel * 0.2);
	if (grip_height <= 14) {
		grip_height = 14;
	}

	travel -= grip_height;
	if (travel <= 1) {
		travel = 1;
	}

	if (message < WM_USER || message == OD_REFRESHNOPAINT) {
#if defined(YR_X64_DX11)
		POINT cursor;
		if (!dragging || !YR::Display::Get_Dialog_Cursor(window, cursor)) {
#else
		if (!dragging) {
#endif
			grip_top = position * travel / range + client_rect.top + 22;
			grip_bottom = grip_top + grip_height;
		} else {
#if !defined(YR_X64_DX11)
			POINT cursor;
			GetCursorPos(&cursor);
			ScreenToClient(window, &cursor);
#endif

			grip_top = cursor.y - grip_height / 2;
			if (grip_top < 22) {
				grip_top = 22;
			}

			if (client_rect.bottom - grip_height - 22 < grip_top) {
				grip_top = client_rect.bottom - grip_height - 22;
			}

			grip_bottom = grip_top + grip_height;
			scroll_code = SB_THUMBTRACK;
			position = range * (grip_top - 22) / travel;
		}
	}

	switch (message) {
		case SBM_GETPOS:
			return position;

		case SBM_SETPOS:
			if ((int)wparam <= range && (int)wparam > 0) {
				position = (int)wparam;
			}
			break;

		case SBM_SETRANGE:
			range = (int)lparam;
			if (position > range) {
				position = range;
			}
			break;

		case SBM_SETSCROLLINFO: {
			SCROLLINFO * info = (SCROLLINFO *)lparam;
			range = info->nMax;
			position = info->nPos;
			break;
		}

		case WM_NCHITTEST:
		case WM_GETDLGCODE: {
			WNDPROC proc = NULL;
			WNDPROC *found = NULL;
			if (OwnerDraw::DialogProcs.getPointer(window, &found) && found) {
				proc = *found;
			}
			return CallWindowProc(proc, window, message, wparam, lparam);
		}

		case WM_ERASEBKGND:
			return 0;

		case WM_PAINT: {
			if (data->skipDraw) {
#if defined(YR_X64_DX11)
				YR::Display::Remove_Game_Menu_Item(window);
#endif
				ValidateRect(window, NULL);
				break;
			}
			if (data->paintDisabled) {
				return 0;
			}

			Rect src_rect(0, 0, client_rect.right, client_rect.bottom);
			Rect full_rect(display_rect.left, display_rect.top, client_rect.right, client_rect.bottom);

			HWND parent = GetParent(window);
			OwnerDraw::WinData * parent_data = NULL;
			if (parent != NULL) {
				OwnerDraw::Dialogs.getPointer(parent, &parent_data);
			}

			RECT parent_display;
			Get_Display_Rect(parent, &parent_display);

			Rect source_rect = src_rect;
			if (parent_data != NULL && parent_data->cachedSurface != NULL) {
				source_rect.X = display_rect.left + source_rect.X - parent_display.left;
				source_rect.Y += display_rect.top - parent_display.top;
			}

			if (data->cachedSurface != NULL) {
				if (data->cachedSurface->Get_Width() != client_rect.right || data->cachedSurface->Get_Height() != client_rect.bottom) {
					delete data->cachedSurface;
					data->cachedSurface = NULL;
				}
			}

#if defined(YR_X64_DX11)
			const bool popup = data->ownerWindow && data->ownerWindow == ComboDropActiveDropHwnd;
			if (Try_Menu_Paint(window, Menu_Paint_Dialog(window), AlternateSurface, [&](YR::Display::MenuPaint &paint) {
				YR::Display::Menu_Scroll(paint, YR::Display::Menu_Rect(full_rect),
					parent_data ? parent_data->cachedSurface : nullptr, {source_rect.X, source_rect.Y},
					data->cachedSurface, data->alpha, grip_top, grip_bottom, data->disabled, up_pressed, down_pressed);
			}, popup ? YR::Display::MenuPlane::Drop : YR::Display::MenuPlane::Control)) {
				ValidateRect(window, NULL);
				break;
			}
#endif
			if (data->cachedSurface == NULL) {
				Surface * background = new BSurface(client_rect.right, client_rect.bottom, 2);
				data->cachedSurface = background;
				OwnerDraw::CachedSurfaceCount++;

				if (parent_data != NULL && parent_data->cachedSurface != NULL) {
					background->Blit_From(src_rect, *parent_data->cachedSurface, source_rect);
				}

				int pixel_count = client_rect.right * client_rect.bottom;
				unsigned short * pixels = (unsigned short *)background->Lock();
				for (int i = 0; i < pixel_count; i++) {
					pixels[i] = OD_Blend_Color(pixels[i], 0xFFFF, data->alpha);
				}
				if (pixels != NULL) {
					background->Unlock();
				}
			}

			if (parent_data != NULL && parent_data->cachedSurface != NULL) {
				AlternateSurface->Blit_From(full_rect, *parent_data->cachedSurface, source_rect);
			}

			int color = ODColorToHiColor(OwnerDraw::DefaultBorderColor);
			if (data->disabled) {
				color = ODColorToHiColor(OwnerDraw::AltBorderColor);
			}
			OwnerDraw::DrawBeveledBorder(*AlternateSurface, full_rect, 2, color);

			Rect grip_rect(display_rect.left, grip_top + display_rect.top, client_rect.right, grip_bottom - grip_top);
			full_rect = grip_rect;
			src_rect = grip_rect;
			src_rect.X = 0;
			src_rect.Y = grip_top;

			Surface * grip_center;
			if (data->disabled) {
				grip_center = SurfaceCache.GetSurface("gsbgripm.pcx", NULL);
			} else {
				grip_center = SurfaceCache.GetSurface("sbgripm.pcx", NULL);
			}
			if (grip_center != NULL) {
				grip_rect.Width = grip_center->Get_Width();
			}
			SurfaceCache.Draw(grip_rect, *AlternateSurface, *grip_center, 0, 0);

			Rect grip_src(0, 0, grip_center->Get_Height(), grip_center->Get_Width());

			Surface * grip_top_surf;
			if (data->disabled) {
				grip_top_surf = SurfaceCache.GetSurface("gsbgript.pcx", NULL);
			} else {
				grip_top_surf = SurfaceCache.GetSurface("sbgript.pcx", NULL);
			}
			if (grip_top_surf != NULL) {
				full_rect.Height = grip_top_surf->Get_Height();
			}
			AlternateSurface->Blit_From(full_rect, *grip_top_surf, grip_src);

			Surface * grip_bottom_surf;
			if (data->disabled) {
				grip_bottom_surf = SurfaceCache.GetSurface("gsbgripb.pcx", NULL);
			} else {
				grip_bottom_surf = SurfaceCache.GetSurface("sbgripb.pcx", NULL);
			}
			if (grip_bottom_surf != NULL) {
				full_rect.Y = display_rect.top + grip_bottom - grip_bottom_surf->Get_Height();
			}
			AlternateSurface->Blit_From(full_rect, *grip_bottom_surf, grip_src);

			Rect up_rect(display_rect.left, display_rect.top, client_rect.right, 22);
			full_rect = up_rect;
			src_rect = up_rect;
			src_rect.X = 0;
			src_rect.Y = 0;
			AlternateSurface->Blit_From(full_rect, *data->cachedSurface, src_rect);
			ODDrawEdgeGlows(*AlternateSurface, up_rect, up_pressed == 0, 2, OwnerDraw::ScrollButtonBevelAlpha, OwnerDraw::ScrollButtonBevelAlpha, OwnerDraw::ScrollButtonBevelAlpha, OwnerDraw::ScrollButtonBevelAlpha);
			ODDrawArrowBitmap(AlternateSurface, up_rect, 1, up_pressed, data->disabled);

			Rect down_rect(display_rect.left, display_rect.bottom - 22, client_rect.right, 22);
			full_rect = down_rect;
			src_rect = down_rect;
			src_rect.X = 0;
			src_rect.Y = client_rect.bottom - 22;
			AlternateSurface->Blit_From(full_rect, *data->cachedSurface, src_rect);
			ODDrawEdgeGlows(*AlternateSurface, down_rect, down_pressed == 0, 2, OwnerDraw::ScrollButtonBevelAlpha, OwnerDraw::ScrollButtonBevelAlpha, OwnerDraw::ScrollButtonBevelAlpha, OwnerDraw::ScrollButtonBevelAlpha);
			ODDrawArrowBitmap(AlternateSurface, down_rect, 0, down_pressed, data->disabled);

			ValidateRect(window, NULL);
			break;
		}

		case WM_TIMER: {
			POINT cursor;
#if defined(YR_X64_DX11)
			if (!YR::Display::Get_Dialog_Cursor(window, cursor)) return 0;
#else
			GetCursorPos(&cursor);
			ScreenToClient(window, &cursor);
#endif

			up_pressed = 0;
			down_pressed = 0;

			if (message_result && cursor.x > client_rect.right - width) {
				if (cursor.y < 22) {
					if (!dragging) {
						up_pressed = 1;
					}
					if (position != 0) {
						scroll_code = SB_LINEUP;
						--position;
					}
				} else if (cursor.y > client_rect.bottom - 22) {
					if (!dragging) {
						down_pressed = 1;
					}
					if (position + 1 <= range) {
						scroll_code = SB_LINEDOWN;
						++position;
					}
				}
			}

			SetTimer(window, 0, 25, NULL);
			break;
		}

		case WM_MOUSEMOVE:
			if (dragging) {
				RECT rect = client_rect;
				rect.left = client_rect.right - width;
				InvalidateRect(window, &rect, FALSE);
			}

			if (wparam & MK_LBUTTON) {
				break;
			}

		case WM_LBUTTONUP:
			message_result = 0;
			dragging = 0;
			if (up_pressed || down_pressed) {
				InvalidateRect(window, NULL, FALSE);
			}
			up_pressed = 0;
			down_pressed = 0;
			KillTimer(window, 0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (keep_parent_capture) SetCapture(data->ownerWindow);
			else ReleaseCapture();
#else
			ReleaseCapture();
			if (keep_parent_capture) {
				SetCapture(data->ownerWindow);
			}
#endif
			scroll_code = SB_ENDSCROLL;
			break;

		case WM_LBUTTONDOWN:
		case WM_LBUTTONDBLCLK: {
			if (message == WM_LBUTTONDOWN) {
				message_result = 1;
				SetCapture(window);
				SetTimer(window, 0, 500, NULL);
			} else {
				message_result = 0;
				dragging = 0;
				KillTimer(window, 0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (keep_parent_capture) SetCapture(data->ownerWindow);
				else ReleaseCapture();
#else
				ReleaseCapture();
				if (keep_parent_capture) {
					SetCapture(data->ownerWindow);
				}
#endif
			}

			POINT click;
			click.x = LOWORD(lparam);
			click.y = HIWORD(lparam);
			int repeat = 1;
			if (message == WM_LBUTTONDBLCLK) {
				repeat = 2;
			}

			down_pressed = 0;
			up_pressed = 0;

			while (repeat > 0) {
				if (click.x > (client_rect.right - width)) {
					if (click.y < 22 && position) {
						up_pressed = 1;
						scroll_code = SB_LINEUP;
						--position;
					} else {
						bool skip_thumb_logic = false;
						if (click.y > client_rect.bottom - 22) {
							if (position + 1 <= range) {
								down_pressed = 1;
								scroll_code = SB_LINEDOWN;
								++position;
								skip_thumb_logic = true;
							}
						}

						if (!skip_thumb_logic) {
							if (click.y < grip_top || click.y >= grip_bottom) {
								grip_top = click.y - grip_height / 2;
								if (grip_top < 22) {
									grip_top = 22;
								}

								if (client_rect.bottom - grip_height - 22 < grip_top) {
									grip_top = client_rect.bottom - grip_height - 22;
								}

								grip_bottom = grip_top + grip_height;
								scroll_code = SB_THUMBTRACK;
								position = range * (grip_top - 22) / travel;
							} else if (message == WM_LBUTTONDOWN) {
								dragging = 1;
							}
						}
					}
				}
				--repeat;
			}
			break;
		}

		case WM_USER + 210:
			data->ScrollBar.keepCapture = (lparam != 0);
			break;

		case WM_USER + 241:
			data->disabled = (lparam == 1);
			break;
	}

	int send_notify = 0;
	if (position != data->ScrollBar.position || range != data->ScrollBar.range) {
		if (data->ownerWindow != NULL) {
			send_notify = 1;
		}
	}

	data->ScrollBar.result = message_result;
	data->ScrollBar.dragging = dragging;
	data->ScrollBar.range = range;
	data->ScrollBar.position = position;
	data->ScrollBar.upPressed = up_pressed;
	data->ScrollBar.downPressed = down_pressed;

	if (send_notify) {
		SendMessage(data->ownerWindow, WM_VSCROLL, MAKEWPARAM(scroll_code, (unsigned short)position), (LPARAM)window);
		InvalidateRect(window, NULL, FALSE);
	}

	return 0;
}

// FUNCTION: GAMEMD 0x0061D6D0
// OwnerDraw::ProgressHandler
LRESULT CALLBACK OwnerDraw::ProgressHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	RECT rect;
	Get_Display_Rect(window, &rect);

	OwnerDraw::WinData *data = Find_Data(window);
	if (data != NULL) {
		switch (message) {
		case OD_SUBCLASSED:
			data->ProgressBar.maximum = 100;
			break;

		case 0x401:
			data->ProgressBar.minimum = LOWORD(lparam);
			data->ProgressBar.maximum = HIWORD(lparam);
			break;

		case 0x402: {
			int pos = (int)wparam;
			if (pos < data->ProgressBar.minimum) {
				pos = data->ProgressBar.minimum;
			}
			if (pos > data->ProgressBar.maximum) {
				pos = data->ProgressBar.maximum;
			}
			data->ProgressBar.position = pos;
			InvalidateRect(window, NULL, FALSE);
			break;
		}

		case WM_PAINT: {
			Rect sourcerect(0, 0, rect.right - rect.left + 1, rect.bottom - rect.top + 1);
			Rect destrect(rect.left, rect.top, rect.right - rect.left + 1, rect.bottom - rect.top + 1);

			if (data->cachedSurface == NULL) {
				Surface *surf = new BSurface(rect.right - rect.left + 1, rect.bottom - rect.top + 1, 2);
				data->cachedSurface = surf;
				OwnerDraw::CachedSurfaceCount++;
#if defined(YR_X64_DX11)
				Read_Menu_Transition(destrect);
#endif
				surf->Blit_From(sourcerect, *AlternateSurface, destrect);
			}

			AlternateSurface->Blit_From(destrect, *data->cachedSurface, sourcerect);
			int pos = (data->ProgressBar.position << 16) / (data->ProgressBar.maximum - data->ProgressBar.minimum);
			int color = 0x000000FF;
			color = ODColorToHiColor(color);
			OwnerDraw::BlendGradientRect(destrect, *AlternateSurface, color, pos);
			ValidateRect(window, NULL);
			break;
		}
		}
	}
	return 0;
}

// FUNCTION: GAMEMD 0x0061D950
// OwnerDraw::TrackBarHandler
#if defined(YR_X64_DX11)
static YR::Display::MenuItem Menu_Slider_Item(HWND control)
{
	using YR::Display::MenuItem;
	switch (GetDlgCtrlID(control)) {
		case IDC_DETAIL_LEVEL_SLIDER: return MenuItem::Detail;
		case IDC_DIFFICULTY_SLIDER: return MenuItem::Difficulty;
		case IDC_SCROLL_SPEED_SLIDER: return MenuItem::Scroll;
		case IDC_MUSIC_VOLUME: return MenuItem::Music;
		case IDC_SOUND_VOLUME: return MenuItem::Sound;
		case IDC_VOICE_VOLUME: return MenuItem::Voice;
		case IDC_GAME_SPEED_SLIDER: return MenuItem::Speed;
		case 1007: return MenuItem::Connection; // Internet game controls (dialog 255)
		default: return MenuItem::Count;
	}
}

static bool Upload_Menu_Grip_Image(HWND dialog, Surface &image)
{
	const int pitch = image.Stride();
	if (pitch <= 0 || image.Bytes_Per_Pixel() != 2) return false;
	const void *pixels = image.Lock();
	if (!pixels) return false;
	const bool uploaded = YR::Display::Upload_Menu_Grip(dialog, {image.Get_Width(), image.Get_Height()}, pixels, pitch);
	image.Unlock();
	return uploaded;
}

static bool Prepare_Menu_Number_Art(HWND dialog, const BitFont &font)
{
	using namespace YR::Display;
	const auto *source = font.InternalPTR;
	if (!source || font.field_18 != source->Stride) return false;
	if (Menu_Number_Art_Ready(dialog, source->Bitmaps)) return true;

	// Borrow the three original PCXs for the synchronous resource upload.
	// Subsequent values need only a number and font metrics.
	struct LockedImage {
		Surface *surface;
		MenuTrackImage image{};

		explicit LockedImage(const char *name) : surface(SurfaceCache.GetSurface(name, NULL))
		{
			if (surface && surface->Bytes_Per_Pixel() == 2 && surface->Stride() > 0) {
				image = {{surface->Get_Width(), surface->Get_Height()}, surface->Lock(), unsigned(surface->Stride())};
			}
		}
		~LockedImage() { if (image.pixels) surface->Unlock(); }
	};
	const LockedImage left("trofl.pcx"), center("trofm.pcx"), right("trofr.pcx");
	return Upload_Menu_Number_Art(dialog, {left.image, center.image, right.image, source->SymbolTable,
		reinterpret_cast<const std::uint8_t *>(source->Bitmaps), source->Count, source->SymbolDataSize,
		source->Stride, source->FontHeight});
}

static bool Try_Draw_Menu_Track(HWND control, const OwnerDraw::WinData &data, const Rect &rect,
	int gripLeft, int disabledAlpha, bool showNumbers, int number)
{
	using namespace YR::Display;
	const int id = WS_Top_Window_ID();
	const bool pauseSlider = Is_Pause_Slider_Dialog(id);
	if (!pauseSlider && id != IDD_OPT_MAIN && id != IDD_SOUND_OPTIONS_DIALOG_LITE) return false;
	const HWND dialog = Menu_Paint_Dialog(control, pauseSlider);
	if (!dialog || ODRComponentMask != 0xf800
		|| ODGComponentMask != 0x07e0 || ODBComponentMask != 0x001f) return false;
	const MenuItem item = Menu_Slider_Item(control);
	if (item == MenuItem::Count) return false;
	if (!Menu_Grip_Ready(dialog)) {
		Surface *image = SurfaceCache.GetSurface("trakgrip.pcx", NULL);
		if (!image || !Upload_Menu_Grip_Image(dialog, *image)) return false;
	}

	// Match the two offset-2 borders in DrawBeveledBorder. The corner
	// average is taken per COLORREF channel before conversion to RGB565.
	const unsigned light = OwnerDraw::BevelLightColor;
	const unsigned shadow = OwnerDraw::BevelShadowColor;
	const unsigned middle = (light & shadow) + (((light ^ shadow) & 0xfefefe) >> 1);
	const POINT position{rect.X, rect.Y};
	MenuTrack track{{rect.Width, rect.Height}, gripLeft, data.cachedSurface ? -1 : data.alpha,
		unsigned(ODColorToHiColor(light)), unsigned(ODColorToHiColor(shadow)), unsigned(ODColorToHiColor(middle)),
		TrackBarLayout::GripWidth};
	if (showNumbers) {
		if (number < 0 || number > 10 || !data.Font || !Prepare_Menu_Number_Art(dialog, *data.Font)) return false;
		track.number = number;
		track.textColor = ODColorToHiColor(YR::Display::Menu_Slider_Color(disabledAlpha >= 0)) & 0xffff;
		track.lineHeight = data.Font->field_1C;
		track.spacing = data.Font->State_2C;
	}
	if (Set_Menu_Track(dialog, control, item, position, track, disabledAlpha)) return true;

	// Borrow only the untouched patch under this control on the first paint.
	// A previous software paint already tinted its own cached background.
	Surface *source = data.cachedSurface ? data.cachedSurface : AlternateSurface;
	const Point2D start = data.cachedSurface ? Point2D(0, 0) : Point2D(rect.X, rect.Y);
	if (!source || source->Bytes_Per_Pixel() != 2 || start.X < 0 || start.Y < 0
		|| rect.Width > source->Get_Width() - start.X || rect.Height > source->Get_Height() - start.Y) return false;
	if (source == AlternateSurface) Read_Menu_Transition(rect);
	const void *pixels = source->Lock(start);
	if (!pixels) return false;
	const int pitch = source->Stride();
	const bool drawn = pitch > 0 && Set_Menu_Track(dialog, control, item, position, track, disabledAlpha, pixels, pitch);
	source->Unlock();
	return drawn;
}

static bool Try_Draw_Menu_Grip(HWND control, const Rect &grip, Surface &image, int disabledAlpha,
	LONG trackRight, bool showNumbers)
{
	using YR::Display::MenuItem;
	const HWND dialog = Menu_Paint_Dialog(control);
	if (!dialog || image.Bytes_Per_Pixel() != 2) return false;
	switch (WS_Top_Window_ID()) {
		case IDD_OPT_MAIN:
		case IDD_SOUND_OPTIONS_DIALOG:
		case IDD_SOUND_OPTIONS_DIALOG_LITE:
			break;
		default:
			return false;
	}
	const MenuItem item = Menu_Slider_Item(control);
	if (item == MenuItem::Count) return false;

	const SIZE size{image.Get_Width(), image.Get_Height()};
	const LONG width = (std::min)(LONG(grip.Width), size.cx);
	const LONG height = (std::min)(LONG(grip.Height), size.cy);
	// The legacy disabled overlay darkens the entire grip rectangle.
	if (disabledAlpha >= 0 && (width != grip.Width || height != grip.Height
		|| ODRComponentMask != 0xf800 || ODGComponentMask != 0x07e0 || ODBComponentMask != 0x001f)) return false;
	const RECT area = YR::Display::Clip_Menu_Grip_To_Track(
		{grip.X, grip.Y, grip.X + width, grip.Y + height}, trackRight, showNumbers);
	if (IsRectEmpty(&area)) return false;
	if (!YR::Display::Menu_Grip_Ready(dialog) && !Upload_Menu_Grip_Image(dialog, image)) return false;
	return YR::Display::Set_Menu_Grip(dialog, control, item, area, disabledAlpha);
}
#endif

LRESULT CALLBACK OwnerDraw::TrackBarHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
#if defined(YR_X64_DX11)
	Remove_Menu_Item_On_Window_Change(window, message, wparam, lparam);
#endif
	bool play_click = true;

	RECT client_rect;
	RECT display_rect;
	GetClientRect(window, &client_rect);
	Get_Display_Rect(window, &display_rect);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	int number_width = 50;
#endif

	OwnerDraw::WinData *data = Find_Data(window);
	if (data == NULL) {
		return 0;
	}

	int message_result = data->TrackBar.result;
	int dragging = data->TrackBar.dragging;
	int range = data->TrackBar.range;
	int value = data->TrackBar.value;
	int minimum = data->TrackBar.minimum;
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	int thumb_pos = data->TrackBar.thumbPos;
#endif
	int step = data->TrackBar.step;
	int show_numbers = data->TrackBar.showNumbers;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A zero-length range is valid after the control has been initialized.
	if (!range && !step) {
#else
	if (!show_numbers) {
		number_width = 0;
	}

	int slider_width = client_rect.right - client_rect.left - number_width - 13;
	if (slider_width <= 1) {
		slider_width = 1;
	}

	if (!range) {
#endif
		WNDPROC proc = NULL;
		WNDPROC *found = NULL;
		if (OwnerDraw::DialogProcs.getPointer(window, &found) && found) {
			proc = *found;
		}

		range = CallWindowProc(proc, window, TBM_GETRANGEMAX, 0, 0);
		minimum = CallWindowProc(proc, window, TBM_GETRANGEMIN, 0, 0);
		range -= minimum;
		value = CallWindowProc(proc, window, TBM_GETPOS, 0, 0) - minimum;
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		thumb_pos = value * slider_width / range;
		if (!range) {
			range = 100;
		}

		data->TrackBar.thumbPos = thumb_pos;
#endif
		data->TrackBar.range = range;
		data->TrackBar.value = value;
		data->TrackBar.minimum = minimum;
		data->TrackBar.step = step;
		data->TrackBar.showNumbers = show_numbers;
	}

	if (!step) {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		number_width = 50;
#endif
		step = 1;
		show_numbers = 1;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// OD_SUBCLASSED can set the position before Resize_Dialogs changes the width.
	// Paint and button hit testing must both use the final client coordinates.
	const YR::Display::TrackBarLayout layout(client_rect.right - client_rect.left, show_numbers != 0);
	const int number_width = layout.numberWidth;
	if (dragging) {
		POINT point;
#if defined(YR_X64_DX11)
		if (YR::Display::Get_Dialog_Cursor(window, point)) {
#else
		if (GetCursorPos(&point) && ScreenToClient(window, &point)) {
#endif
			const int idx = layout.IndexAt(point.x, range);
			value = step * ((minimum + idx) / step) - minimum;
		}
	}
	const LONG grip_left = client_rect.left + layout.ThumbOffset(value, range) + 1;
	const LONG grip_right = grip_left + YR::Display::TrackBarLayout::GripWidth;
#else
	LONG grip_left;
	LONG grip_right;
	if (!dragging) {
		grip_left = client_rect.left + thumb_pos + 1;
		grip_right = grip_left + 12;
	} else {
		POINT point;
		GetCursorPos(&point);
		ScreenToClient(window, &point);

		int xpos = point.x - 6;
		if (xpos < 1) {
			xpos = 1;
		}
		if (client_rect.right - number_width - 12 < xpos) {
			xpos = client_rect.right - number_width - 12;
		}

		int idx = ((range + 1) * (xpos - 1)) / slider_width;
		if (idx >= range) {
			idx = range;
		}

		value = step * ((minimum + idx) / step) - minimum;
		thumb_pos = value * slider_width / range;
		grip_left = thumb_pos + 1;
		grip_right = grip_left + 12;
	}
#endif

	switch (message) {
		case WM_NCHITTEST:
		case WM_GETDLGCODE: {
			WNDPROC proc = NULL;
			WNDPROC *found = NULL;
			if (OwnerDraw::DialogProcs.getPointer(window, &found) && found) {
				proc = *found;
			}
			return CallWindowProc(proc, window, message, wparam, lparam);
		}

		case WM_ENABLE:
			InvalidateRect(window, NULL, FALSE);
			break;

		case WM_PAINT: {
			RECT paint_rect;
			Get_Display_Rect(window, &paint_rect);
			Rect disp_rect(paint_rect.left, paint_rect.top, paint_rect.right - paint_rect.left, paint_rect.bottom - paint_rect.top);
			LONG style = GetWindowLong(window, GWL_STYLE);

#if defined(YR_X64_DX11)
			if (disp_rect.Width == client_rect.right && disp_rect.Height == client_rect.bottom
				&& Try_Draw_Menu_Track(window, *data, disp_rect, grip_left,
					(style & WS_DISABLED) ? OwnerDraw::DisabledOverlayAlpha : -1,
					show_numbers != 0, show_numbers ? step * ((minimum + value) / step) : 0)) {
				ValidateRect(window, NULL);
				break;
			}
#endif
			if (data->cachedSurface == NULL) {
				RECT disp_copy;
				RECT client_copy;
				Get_Display_Rect(window, &disp_copy);
				GetClientRect(window, &client_copy);

				Surface *surf = new BSurface(client_copy.right + 1, client_copy.bottom + 1, 2);
				data->cachedSurface = surf;
				OwnerDraw::CachedSurfaceCount++;

				Rect src_rect(0, 0, client_copy.right + 1, client_copy.bottom + 1);
				Rect dst_rect(disp_copy.left, disp_copy.top, client_copy.right + 1, client_copy.bottom + 1);
#if defined(YR_X64_DX11)
				Read_Menu_Transition(dst_rect);
#endif
				surf->Blit_From(src_rect, *AlternateSurface, dst_rect);
				ODFillRectTrans(&src_rect, surf, 0, data->alpha);
			}

			if (data->cachedSurface != NULL) {
				RECT disp_copy;
				RECT client_copy;
				Get_Display_Rect(window, &disp_copy);
				GetClientRect(window, &client_copy);

				Rect src_rect(0, 0, client_copy.right + 1, client_copy.bottom + 1);
				Rect dst_rect(disp_copy.left, disp_copy.top, client_copy.right + 1, client_copy.bottom + 1);
				AlternateSurface->Blit_From(dst_rect, *data->cachedSurface, src_rect);
			}

			if (show_numbers) {
				{
					Surface *center = SurfaceCache.GetSurface("trofm.pcx", NULL);
					Rect center_rect(disp_rect.X + disp_rect.Width - number_width + 1, disp_rect.Y - 1, number_width, center->Get_Height());
					SurfaceCache.Draw(center_rect, *AlternateSurface, *center, 0, 0);
				}
				{
					Surface *left = SurfaceCache.GetSurface("trofl.pcx", NULL);
					Rect left_dst(disp_rect.X + disp_rect.Width - number_width + 1, disp_rect.Y - 1, left->Get_Width(), left->Get_Height());
					Rect left_src = left_dst;
					left_src.Y = 0;
					left_src.X = 0;
					AlternateSurface->Blit_From(left_dst, *left, left_src);
				}
				{
					Surface *right = SurfaceCache.GetSurface("trofr.pcx", NULL);
					Rect right_dst(disp_rect.X + disp_rect.Width - right->Get_Width() + 1, disp_rect.Y - 1, right->Get_Width(), right->Get_Height());
					Rect right_src = right_dst;
					right_src.Y = 0;
					right_src.X = 0;

					AlternateSurface->Blit_From(right_dst, *right, right_src);
				}
			}

			Rect grip_rect(paint_rect.left + grip_left, paint_rect.top, grip_right - grip_left, paint_rect.bottom - paint_rect.top);
			Surface *grip = SurfaceCache.GetSurface("trakgrip.pcx", NULL);
#if defined(YR_X64_DX11)
			int disabled = style & WS_DISABLED;
			if (grip_right > disp_rect.Width - number_width
				|| !Try_Draw_Menu_Grip(window, grip_rect, *grip, disabled ? OwnerDraw::DisabledOverlayAlpha : -1,
					paint_rect.right - number_width, show_numbers != 0)) {
				YR::Display::Remove_Game_Menu_Item(window);
				Rect grip_src(0, 0, grip->Get_Width(), grip->Get_Height());
				AlternateSurface->Blit_From(grip_rect, *grip, grip_src);
				if (disabled) {
					ODFillRectTrans(&grip_rect, AlternateSurface, 0, OwnerDraw::DisabledOverlayAlpha);
				}
			}
#else
			Rect grip_src;
			grip_src.X = 0;
			grip_src.Y = 0;
			grip_src.Width = grip->Get_Width();
			grip_src.Height = grip->Get_Height();
			AlternateSurface->Blit_From(grip_rect, *grip, grip_src);

			int disabled = style & WS_DISABLED;
			if (disabled) {
				ODFillRectTrans(&grip_rect, AlternateSurface, 0, OwnerDraw::DisabledOverlayAlpha);
			}
#endif

			int frame_color = ODColorToHiColor(OwnerDraw::DefaultBorderColor);
			if (disabled) {
				frame_color = ODColorToHiColor(OwnerDraw::DisabledBorderColor);
			}

			Rect frame_rect = disp_rect;
			frame_rect.Width = disp_rect.Width - number_width;
			OwnerDraw::DrawBeveledBorder(*AlternateSurface, frame_rect, 2, frame_color);

			Rect number_rect = disp_rect;
			int inset = (show_numbers != 0) + 1;
			number_rect.X = inset - number_width + disp_rect.Width + disp_rect.X;
			number_rect.Width = number_width - inset;
			OwnerDraw::DrawBeveledBorder(*AlternateSurface, number_rect, 2, frame_color);

			if (show_numbers) {
				wchar_t buffer[32];


				swprintf(buffer, L"%d", step * ((minimum + value) / step));

				int text_color = OD_CONTROL_COLOR(Slider, OwnerDraw::PrimaryTextColor);
				if (disabled) {
					text_color = OD_CONTROL_COLOR(SliderDisabled, OwnerDraw::DisabledTextColor);
				}

				RECT text_rect = paint_rect;
				text_rect.left = paint_rect.right - 49;
				OwnerDraw::DrawWideText(AlternateSurface, buffer, (LTRBStruct *)&text_rect, data->Font, text_color, 5, 0xc, 0, 0, 0);
			}

			ValidateRect(window, NULL);
			break;
		}

		case WM_ERASEBKGND:
			return 0;

		case WM_MOUSEMOVE:
			if (dragging) {
				RECT rect = client_rect;
				InvalidateRect(window, &rect, FALSE);
			}
			if (wparam & MK_LBUTTON) {
				break;
			}

		case WM_LBUTTONUP:
			message_result = 0;
			dragging = 0;
			ReleaseCapture();
			break;

		case WM_LBUTTONDOWN:
		case WM_LBUTTONDBLCLK: {
			if (message == WM_LBUTTONDOWN) {
				message_result = 1;
				SetCapture(window);
			} else {
				message_result = 0;
				ReleaseCapture();
			}

			int xpos = LOWORD(lparam);
			int ypos = HIWORD(lparam);
			if (ypos > client_rect.bottom - 18) {
				if (xpos >= grip_left && xpos < grip_right) {
					if (message == WM_LBUTTONDOWN) {
						dragging = 1;
					}
				} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					const int idx = layout.IndexAt(xpos, range);
					value = step * ((minimum + idx) / step) - minimum;
#else
					int x = xpos - 6;
					if (x < 1) {
						x = 1;
					}
					if (client_rect.right - number_width - 12 < x) {
						x = client_rect.right - number_width - 12;
					}


					int idx = ((range + 1) * (x - 1)) / slider_width;
					if (idx >= range) {
						idx = range;
					}

					value = step * ((minimum + idx) / step) - minimum;
					thumb_pos = value * slider_width / range;
#endif
				}
			}
			break;
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		case TBM_GETTHUMBRECT:
			// Report exactly the grip drawn above. Never treat a geometry
			// query during dragging as a position change or a sound event.
			if (lparam) *reinterpret_cast<RECT*>(lparam) = {grip_left,client_rect.top,grip_right,client_rect.bottom};
			return 0;
#endif
		case TBM_GETPOS:
			return step * ((minimum + value) / step);

		case TBM_SETPOS:
			if (lparam - minimum <= range && lparam - minimum >= 0) {
				value = lparam - minimum;
			}
			play_click = false;
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
			thumb_pos = value * slider_width / range;
#endif
			break;

		case TBM_SETRANGE: {
			minimum = LOWORD(lparam);
			int maximum = HIWORD(lparam);
			range = maximum - minimum;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (range <= 0) {
				range = 0;
				value = 0;
				play_click = false;
				break;
			}
#endif
			if (value > range) {
				value = range;
			}
			if (value < minimum) {
				value = minimum;
			}
			play_click = false;
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
			thumb_pos = value * slider_width / range;
#endif
			break;
		}

		case OD_SETTRACKSTEP:
			step = lparam;
			break;

		case OD_TRACKNUMBERS:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (show_numbers != lparam) InvalidateRect(window, NULL, FALSE);
#endif
			show_numbers = lparam;
			break;

		case OD_TRACKSILENT:
			data->TrackBar.clickSuppress = (wparam == 0);
			break;
	}

	int changed = 0;
	if (value != data->TrackBar.value || range != data->TrackBar.range || minimum != data->TrackBar.minimum) {
		changed = 1;
	}

	data->TrackBar.result = message_result;
	data->TrackBar.dragging = dragging;
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	data->TrackBar.thumbPos = thumb_pos;
#endif
	data->TrackBar.range = range;
	data->TrackBar.value = value;
	data->TrackBar.minimum = minimum;
	data->TrackBar.step = step;
	data->TrackBar.showNumbers = show_numbers;

	if (changed) {
		InvalidateRect(window, NULL, FALSE);

		HWND parent = GetParent(window);
		SendMessage(parent, WM_HSCROLL, MAKEWPARAM(TB_THUMBTRACK, value + minimum), (LPARAM)window);

		if (play_click == true && !data->TrackBar.clickSuppress) {
			VocClass::PlayGlobal(Rule->GenericClick, 1.0f, 0x2000);
		}
	}

	return 0;
}



// FUNCTION: GAMEMD 0x0061E700
LRESULT CALLBACK OwnerDraw::GroupBoxButtonHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	int i;

	switch (message) {
	case WM_PAINT: {
		int spacing = 0;
		WinData *data = Find_Data(window);

		if (data != NULL) {
			wchar_t const *text = data->text ? data->text : L"";

			RECT area;
			Get_Display_Rect(window, &area);

			int width = area.right - area.left;
			int middle_y = data->Font->field_1C / 2 + area.top;
			int text_width;
			int text_height;

			data->Font->GetTextDimension(text, &text_width, &text_height, width);

			Rect caption(area.left + 10, area.top, width, area.bottom - area.top);

#if defined(YR_X64_DX11)
			if (Try_Menu_Paint(window, Menu_Paint_Dialog(window), AlternateSurface, [&](YR::Display::MenuPaint &paint) {
				PrintTextFixedLength(OD_CONTROL_COLOR(Groupbox, PrimaryTextColor), NULL, caption, text, wcslen(text), 0, 0, AlternateSurface, 0);
				if (*text && (text_width <= 0 || text_width + 12 > width - 2)) paint.failed = true;
				YR::Display::Menu_Bevel(paint, {area.left, middle_y, area.right, area.bottom},
					*text ? 9 : 0, *text ? text_width + 12 : 0);
			})) {
				ValidateRect(window, NULL);
				return 0;
			}
#endif
			PrintTextFixedLength(OD_CONTROL_COLOR(Groupbox, PrimaryTextColor), NULL, caption, text, wcslen(text), 0, 0, AlternateSurface, 0);

			int shades[2] = {BevelLightColor, BevelShadowColor};
			int colors[2];
			colors[1] = ODColorToHiColor(shades[1]);
			colors[0] = ODColorToHiColor(shades[0]);
			i = 0;

			int middle_color = ((((shades[0] & 0xFF) + (shades[1] & 0xFF)) / 2) & 0xFF) +
			                   ((((shades[0] & 0xFF0000) + (shades[1] & 0xFF0000)) / 2) & 0xFF0000) +
			                   ((((shades[0] & 0xFF00) + (shades[1] & 0xFF00)) / 2) & 0xFF00);

			for (; i < 2; i++) {
				int color = colors[i];

				if (wcslen(text) == 0) {
					AlternateSurface->Draw_Line(Point2D(area.left + i, middle_y + i),
					                            Point2D(area.right - i - 1, middle_y + i), color);
				} else {
					AlternateSurface->Draw_Line(Point2D(area.left + i, middle_y + i),
					                            Point2D(area.left + 8, middle_y + i), color);

					if (text_width)
						spacing = 12;

					AlternateSurface->Draw_Line(Point2D(area.left + text_width + spacing, middle_y + i),
					                            Point2D(area.right - i - 1, middle_y + i), color);
				}

				AlternateSurface->Draw_Line(Point2D(area.left + i, middle_y + i + 1),
				                            Point2D(area.left + i, area.bottom - i - 1), color);

				color = colors[1 - i];

				AlternateSurface->Draw_Line(Point2D(area.left + i, area.bottom - i - 1),
				                            Point2D(area.right - i - 1, area.bottom - i - 1), color);

				AlternateSurface->Draw_Line(Point2D(area.right - i - 1, middle_y + i),
				                            Point2D(area.right - i - 1, area.bottom - i - 2), color);

				color = ODColorToHiColor(middle_color);

				AlternateSurface->Put_Pixel(Point2D(area.right - i - 1, middle_y + i), color);

				AlternateSurface->Put_Pixel(Point2D(area.left + i, area.bottom - i - 1), color);
			}

			ValidateRect(window, NULL);
		}
	}
	case WM_NCPAINT:
		return 0;

	case WM_ERASEBKGND:
		return 1;
	}

	WNDPROC proc = Find_Original_Proc(window);
	return CallWindowProc(proc, window, message, wparam, lparam);
}

// FUNCTION: GAMEMD 0x0061ECA0
// OwnerDraw::HotkeyHandler
LRESULT CALLBACK OwnerDraw::HotkeyHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	switch (message) {
	case WM_PAINT: {
		RECT rect;
		Get_Display_Rect(window, &rect);
		Rect alt_rect(rect.left, rect.top, rect.right - rect.left + 1, rect.bottom - rect.top + 1);
		Rect win_rect(0, 0, alt_rect.Width, alt_rect.Height);
		OwnerDraw::WinData *data = Find_Data(window);
		if (data != NULL) {
			if (data->cachedSurface == NULL) {
				Surface *surf = new BSurface(alt_rect.Width, alt_rect.Height, 2);
				data->cachedSurface = surf;
				OwnerDraw::CachedSurfaceCount++;
#if defined(YR_X64_DX11)
				Read_Menu_Transition(alt_rect);
#endif
				surf->Blit_From(win_rect, *AlternateSurface, alt_rect);
			}
			wchar_t text[64];
			int key = SendMessage(window, 0x402, 0, 0);
			UI::GetKeyboardKeyString(key, text);
			if (data->cachedSurface != NULL) {
				AlternateSurface->Blit_From(alt_rect, *data->cachedSurface, win_rect);
			}
			OwnerDraw::DrawBeveledBorder(*AlternateSurface, alt_rect, 2, -1);
			if (wcslen(text) > 0) {
				rect.left += 4;
				rect.top += 4;
				rect.right -= 4;
				rect.bottom -= 4;
				ODDrawTextBG(AlternateSurface, text, &rect, data->Font, OD_CONTROL_COLOR(Edit, OwnerDraw::PrimaryTextColor), DT_SINGLELINE | DT_VCENTER);
			}
			ValidateRect(window, NULL);
		}
		return 0;
	}

	case WM_ERASEBKGND:
		return 1;

	case WM_NCPAINT:
		return 0;
	}

	WNDPROC proc = NULL;
	WNDPROC *found = NULL;
	if (OwnerDraw::DialogProcs.getPointer(window, &found) && found) {
		proc = *found;
	}
	return CallWindowProc(proc, window, message, wparam, lparam);
}

// FUNCTION: GAMEMD 0x0061EF70
// UI::GetKeyboardKeyString
void __fastcall UI::GetKeyboardKeyString(unsigned short key, wchar_t *buffer)
{
	char key_name[32];
	char text[500];
	unsigned char modifier = key >> 8;

	text[0] = 0;
	buffer[0] = 0;
	if ((modifier & 8) == 0) {
		UINT lparam;

		if (modifier & 4) {
			lparam = (MapVirtualKey(VK_MENU, 0) << 16) | 0x2000001;
			GetKeyNameText(lparam, key_name, sizeof(key_name));
			strcat(text, key_name);
			strcat(text, "+");
		}
		if (modifier & 2) {
			lparam = (MapVirtualKey(VK_CONTROL, 0) << 16) | 0x2000001;
			GetKeyNameText(lparam, key_name, sizeof(key_name));
			strcat(text, key_name);
			strcat(text, "+");
		}
		if (modifier & 1) {
			lparam = (MapVirtualKey(VK_SHIFT, 0) << 16) | 0x2000001;
			GetKeyNameText(lparam, key_name, sizeof(key_name));
			strcat(text, key_name);
			strcat(text, "+");
		}
		lparam = (MapVirtualKey(key & 0xff, 0) << 16) | 0x2000001;
		GetKeyNameText(lparam, key_name, sizeof(key_name));
		strcat(text, key_name);
		swprintf(buffer, L"%hs", text);
	}
}

unsigned short ODRComponentMask = 0;
unsigned short ODGComponentMask = 0;
unsigned short ODBComponentMask = 0;

// FUNCTION: GAMEMD 0x0061F190
void ODInitMasks(void)
{
	ODRComponentMask = 255;
	ODRComponentMask = ODRComponentMask >> DSurface::Get_Red_Left();
	ODRComponentMask <<= DSurface::Get_Red_Right();

	ODGComponentMask = 255;
	ODGComponentMask = ODGComponentMask >> DSurface::Get_Green_Left();
	ODGComponentMask <<= DSurface::Get_Green_Right();

	ODBComponentMask = 255;
	ODBComponentMask = ODBComponentMask >> DSurface::Get_Blue_Left();
	ODBComponentMask <<= DSurface::Get_Blue_Right();
}

char const * DAT_00833654 = "dbak6440.pcx";

// FUNCTION: GAMEMD 0x0061F210
void ODCacheImages(void)
{
	SurfaceCache.CachePCX(DAT_00833654);
	SurfaceCache.CachePCX("gdii.pcx");
	SurfaceCache.CachePCX("nodi.pcx");
	SurfaceCache.CachePCX("rani.pcx");
	SurfaceCache.CachePCX("usai.pcx");
	SurfaceCache.CachePCX("japi.pcx");
	SurfaceCache.CachePCX("frai.pcx");
	SurfaceCache.CachePCX("geri.pcx");
	SurfaceCache.CachePCX("gbri.pcx");
	SurfaceCache.CachePCX("djbi.pcx");
	SurfaceCache.CachePCX("arbi.pcx");
	SurfaceCache.CachePCX("lati.pcx");
	SurfaceCache.CachePCX("rusi.pcx");
	SurfaceCache.CachePCX("obsi.pcx");
	SurfaceCache.CachePCX("yrii.pcx");
	SurfaceCache.CachePCX("arrow_uu.pcx");
	SurfaceCache.CachePCX("arrow_ud.pcx");
	SurfaceCache.CachePCX("arrow_du.pcx");
	SurfaceCache.CachePCX("arrow_dd.pcx");
	SurfaceCache.CachePCX("leftbar.pcx");
	SurfaceCache.CachePCX("rightbar.pcx");
	SurfaceCache.CachePCX("trakgrip.pcx");
	SurfaceCache.CachePCX("sbgript.pcx");
	SurfaceCache.CachePCX("sbgripm.pcx");
	SurfaceCache.CachePCX("sbgripb.pcx");
	SurfaceCache.CachePCX("gsbgript.pcx");
	SurfaceCache.CachePCX("gsbgripm.pcx");
	SurfaceCache.CachePCX("gsbgripb.pcx");
	SurfaceCache.CachePCX("bar_ll.pcx");
	SurfaceCache.CachePCX("bar_lr.pcx");
	SurfaceCache.CachePCX("bar_ul.pcx");
	SurfaceCache.CachePCX("bar_ur.pcx");
	SurfaceCache.CachePCX("dlgsysi.pcx", 1);
	SurfaceCache.CachePalettedPCX("dlgsysa.pcx");
	SurfaceCache.CachePCX("wouban.pcx");
	SurfaceCache.CachePCX("wodban.pcx");
	SurfaceCache.CachePCX("wouleave.pcx");
	SurfaceCache.CachePCX("wodleave.pcx");
	SurfaceCache.CachePCX("wousqlch.pcx");
	SurfaceCache.CachePCX("wodsqlch.pcx");
	SurfaceCache.CachePCX("woudcon.pcx");
	SurfaceCache.CachePCX("woddcon.pcx");
	SurfaceCache.CachePCX("woukick.pcx");
	SurfaceCache.CachePCX("wodkick.pcx");
	SurfaceCache.CachePCX("wouhelp.pcx");
	SurfaceCache.CachePCX("wodhelp.pcx");
	SurfaceCache.CachePCX("woufind.pcx");
	SurfaceCache.CachePCX("wodfind.pcx");
	SurfaceCache.CachePCX("wouopt.pcx");
	SurfaceCache.CachePCX("wodopt.pcx");
	SurfaceCache.CachePCX("woutrny.pcx");
	SurfaceCache.CachePCX("wodtrny.pcx");
	SurfaceCache.CachePCX("wouclan.pcx");
	SurfaceCache.CachePCX("wodclan.pcx");
	SurfaceCache.CachePCX("woufgame.pcx");
	SurfaceCache.CachePCX("wodfgame.pcx");
	SurfaceCache.CachePCX("wouact.pcx");
	SurfaceCache.CachePCX("wodact.pcx");
	SurfaceCache.CachePCX("wouref.pcx");
	SurfaceCache.CachePCX("wodref.pcx");
	SurfaceCache.CachePCX("tab_tlu.pcx");
	SurfaceCache.CachePCX("tab_tmu.pcx");
	SurfaceCache.CachePCX("tab_tru.pcx");
	SurfaceCache.CachePCX("tab_tld.pcx");
	SurfaceCache.CachePCX("tab_tmd.pcx");
	SurfaceCache.CachePCX("tab_trd.pcx");
	SurfaceCache.CachePCX("tab_ftl.pcx");
	SurfaceCache.CachePCX("tab_ftr.pcx");
	SurfaceCache.CachePCX("tab_ftm.pcx");
	SurfaceCache.CachePCX("tab_fbr.pcx");
	SurfaceCache.CachePCX("tab_fbl.pcx");
	SurfaceCache.CachePCX("tab_fbm.pcx");
	SurfaceCache.CachePCX("tab_fmr.pcx");
	SurfaceCache.CachePCX("tab_fml.pcx");
	SurfaceCache.CachePCX("woloper.pcx");
	SurfaceCache.CachePCX("wolsqlch.pcx");
	SurfaceCache.CachePCX("woltrny.pcx");
	SurfaceCache.CachePCX("woluser.pcx");
	SurfaceCache.CachePCX("wolvoice.pcx");
	SurfaceCache.CachePCX("wolpriv.pcx");
	SurfaceCache.CachePCX("wolacpt.pcx");
	SurfaceCache.CachePCX("wolhost.pcx");
	SurfaceCache.CachePCX("wolclan.pcx");
	SurfaceCache.CachePCX("wolob.pcx");
	SurfaceCache.CachePCX("wolnob.pcx");
	SurfaceCache.CachePCX("wolrslkob.pcx");
	SurfaceCache.CachePCX("wolrslknob.pcx");
	SurfaceCache.CachePCX("gt18.pcx");
	SurfaceCache.CachePCX("private.pcx");
	SurfaceCache.CachePCX("corporal.pcx");
	SurfaceCache.CachePCX("sergeant.pcx");
	SurfaceCache.CachePCX("lieutena.pcx");
	SurfaceCache.CachePCX("major.pcx");
	SurfaceCache.CachePCX("colonel.pcx");
	SurfaceCache.CachePCX("stargen.pcx");
	SurfaceCache.CachePCX("briggenr.pcx");
	SurfaceCache.CachePCX("general.pcx");
	SurfaceCache.CachePCX("comchief.pcx");
	SurfaceCache.CachePCX("cooperat.pcx");
	SurfaceCache.CachePCX("number0.pcx");
	SurfaceCache.CachePCX("number1.pcx");
	SurfaceCache.CachePCX("number2.pcx");
	SurfaceCache.CachePCX("number3.pcx");
	SurfaceCache.CachePCX("number4.pcx");
	SurfaceCache.CachePCX("number5.pcx");
	SurfaceCache.CachePCX("number6.pcx");
	SurfaceCache.CachePCX("number7.pcx");
	SurfaceCache.CachePCX("number8.pcx");
	SurfaceCache.CachePCX("number9.pcx");
	SurfaceCache.CachePCX("dnarrowp.pcx");
	SurfaceCache.CachePCX("uparrowp.pcx");
	SurfaceCache.CachePCX("dnarrowr.pcx");
	SurfaceCache.CachePCX("uparrowr.pcx");
	SurfaceCache.CachePCX("gdnarrowp.pcx");
	SurfaceCache.CachePCX("guparrowp.pcx");
	SurfaceCache.CachePCX("gdnarrowr.pcx");
	SurfaceCache.CachePCX("guparrowr.pcx");
	SurfaceCache.CachePCX("trofl.pcx");
	SurfaceCache.CachePCX("trofm.pcx");
	SurfaceCache.CachePCX("trofr.pcx");
	SurfaceCache.CachePCX("sb_psh_u.pcx");
	SurfaceCache.CachePCX("sb_psh_d.pcx");
	SurfaceCache.CachePCX("sb_rel_u.pcx");
	SurfaceCache.CachePCX("sb_rel_d.pcx");
	SurfaceCache.CachePCX("bst_chkd.pcx");
	SurfaceCache.CachePCX("bst_uchk.pcx");
	SurfaceCache.CachePCX("bst_chkg.pcx");
	SurfaceCache.CachePCX("bst_uckg.pcx");
	SurfaceCache.CachePCX("ccd_i.pcx");
	SurfaceCache.CachePCX("cce_i.pcx");
	SurfaceCache.CachePCX("cud_i.pcx");
	SurfaceCache.CachePCX("cue_i.pcx");
	SurfaceCache.CachePCX("cce_ir.pcx");
	SurfaceCache.CachePCX("cce_il.pcx");
	SurfaceCache.CachePCX("bue_li30.pcx");
	SurfaceCache.CachePCX("bue_mi30.pcx");
	SurfaceCache.CachePCX("bue_ri30.pcx");
	SurfaceCache.CachePCX("bde_li30.pcx");
	SurfaceCache.CachePCX("bde_mi30.pcx");
	SurfaceCache.CachePCX("bde_ri30.pcx");
	SurfaceCache.CachePCX("bud_li30.pcx");
	SurfaceCache.CachePCX("bud_mi30.pcx");
	SurfaceCache.CachePCX("bud_ri30.pcx");
	SurfaceCache.CachePCX("bue_li24.pcx");
	SurfaceCache.CachePCX("bue_mi24.pcx");
	SurfaceCache.CachePCX("bue_ri24.pcx");
	SurfaceCache.CachePCX("bde_li24.pcx");
	SurfaceCache.CachePCX("bde_mi24.pcx");
	SurfaceCache.CachePCX("bde_ri24.pcx");
	SurfaceCache.CachePCX("bud_li24.pcx");
	SurfaceCache.CachePCX("bud_mi24.pcx");
	SurfaceCache.CachePCX("bud_ri24.pcx");
	SurfaceCache.CachePCX("wolreslk.pcx");
	SurfaceCache.CachePCX("woluclan.pcx");
	SurfaceCache.CachePCX("woldclan.pcx");
	SurfaceCache.CachePCX("wolupriv.pcx");
	SurfaceCache.CachePCX("woldpriv.pcx");
	SurfaceCache.CachePCX("wolurslkob.pcx");
	SurfaceCache.CachePCX("woldrslkob.pcx");
	SurfaceCache.CachePCX("pingg.pcx");
	SurfaceCache.CachePCX("pingy.pcx");
	SurfaceCache.CachePCX("pingr.pcx");
	SurfaceCache.CachePCX("mpascrnlbar01.pcx");
	SurfaceCache.CachePCX("mpascrnlbar02.pcx");
	SurfaceCache.CachePCX("mpascrnlbar03.pcx");
	SurfaceCache.CachePCX("mpascrnlbar04.pcx");
	SurfaceCache.CachePCX("mpascrnlbar05.pcx");
	SurfaceCache.CachePCX("mpascrnlbar06.pcx");
	SurfaceCache.CachePCX("mpascrnlbar07.pcx");
	SurfaceCache.CachePCX("mpascrnlbar08.pcx");
	SurfaceCache.CachePCX("mpascrnlbar09.pcx");
	SurfaceCache.CachePCX("mpascrnlbar10.pcx");
	SurfaceCache.CachePCX("mpsscrnlbar01.pcx");
	SurfaceCache.CachePCX("mpsscrnlbar02.pcx");
	SurfaceCache.CachePCX("mpsscrnlbar03.pcx");
	SurfaceCache.CachePCX("mpsscrnlbar04.pcx");
	SurfaceCache.CachePCX("mpsscrnlbar05.pcx");
	SurfaceCache.CachePCX("mpsscrnlbar06.pcx");
	SurfaceCache.CachePCX("mpsscrnlbar07.pcx");
	SurfaceCache.CachePCX("mpsscrnlbar08.pcx");
	SurfaceCache.CachePCX("mpsscrnlbar09.pcx");
	SurfaceCache.CachePCX("mpsscrnlbar10.pcx");
	SurfaceCache.CachePCX("mpyscrnlbar01.pcx");
	SurfaceCache.CachePCX("mpyscrnlbar02.pcx");
	SurfaceCache.CachePCX("mpyscrnlbar03.pcx");
	SurfaceCache.CachePCX("mpyscrnlbar04.pcx");
	SurfaceCache.CachePCX("mpyscrnlbar05.pcx");
	SurfaceCache.CachePCX("mpyscrnlbar06.pcx");
	SurfaceCache.CachePCX("mpyscrnlbar07.pcx");
	SurfaceCache.CachePCX("mpyscrnlbar08.pcx");
	SurfaceCache.CachePCX("mpyscrnlbar09.pcx");
	SurfaceCache.CachePCX("mpyscrnlbar10.pcx");
}


// FUNCTION: GAMEMD 0x00620050
bool ODDrawEdgeGlow(Surface & surf, Point2D const & start, Point2D const & end, int color, int steps)
{
	Point2D startpoint = start;
	Point2D endpoint = end;

	if (startpoint.X > endpoint.X) {
		swap(startpoint, endpoint);
	}

	int bpp = surf.Bytes_Per_Pixel();
	void * buffer = surf.Lock(startpoint);
	if (buffer != NULL) {
		if (startpoint.Y == endpoint.Y) {
			if (bpp == 1) {
				memset(buffer, color, endpoint.X - startpoint.X + 1);
			} else {
				for (int i = 0; i <= endpoint.X - startpoint.X; i++) {
					*((unsigned short *)buffer + i) = OD_Blend_Color(*((unsigned short *)buffer + i), color, steps);
				}
			}
		} else if (startpoint.X == endpoint.X) {
			int pitch = startpoint.Y > endpoint.Y ? -surf.Stride() : surf.Stride();

			int dy = abs(endpoint.Y - startpoint.Y);
			for (int i = 0; i <= dy; i++) {
				if (bpp == 1) {
					*(unsigned char *)buffer = color;
				} else {
					*(unsigned short *)buffer = OD_Blend_Color(*(unsigned short *)buffer, color, steps);
				}
				buffer = (unsigned char *)buffer + pitch;
			}
		} else {
			int dx = endpoint.X - startpoint.X;
			int dy = endpoint.Y - startpoint.Y;
			int pitch = surf.Stride();
			if (dy < 0) {
				pitch = -pitch;
			}

			dy = abs(dy);
			int dx2 = 2 * dx;
			int dy2 = 2 * dy;

			if (dx > dy) {
				int delta = dy2 - dx;

				for (int i = 0; i < dx; i++) {
					if (bpp == 1) {
						*((unsigned char *)buffer + i) = color;
					} else {
						*((unsigned short *)buffer + i) = OD_Blend_Color(*((unsigned short *)buffer + i), color, steps);
					}

					if (delta > 0) {
						buffer = (unsigned char *)buffer + pitch;
						delta -= dx2;
					}

					delta += dy2;
				}
			} else {
				int delta = dx2 - dy;
				int k = 0;

				for (int i = 0; i < dy; i++) {
					if (bpp == 1) {
						*((unsigned char *)buffer + k) = color;
					} else {
						*((unsigned short *)buffer + k) = OD_Blend_Color(*((unsigned short *)buffer + k), color, steps);
					}

					if (delta > 0) {
						k++;
						delta -= dy2;
					}

					delta += dx2;
					buffer = (unsigned char *)buffer + pitch;
				}
			}
		}

		surf.Unlock();
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x006205D0
void ODDrawEdgeGlows(Surface & surface, Rect const & rect, BOOL raised, int count, int left_alpha, int top_alpha, int right_alpha, int bottom_alpha)
{
	int color2 = 0xFFFF;
	int color1 = 0;
	if (!raised) {
		color1 = 0xFFFF;
		color2 = 0;
	}
	for (int i = 0; i < count; i++) {
		Point2D end1;
		Point2D start1;
		Point2D end2;
		Point2D start2;
		Point2D end3;
		Point2D start3;
		Point2D end4;
		Point2D start4;
		end1.X = rect.Width - i + rect.X - 2;
		end1.Y = i + rect.Y;
		start1.Y = i + rect.Y;
		start1.X = i + rect.X;
		ODDrawEdgeGlow(surface, start1, end1, color2, top_alpha);
		end2.X = rect.Width - i + rect.X - 1;
		end2.Y = rect.Y - i + rect.Height - 1;
		start2.Y = end2.Y;
		start2.X = i + rect.X;
		ODDrawEdgeGlow(surface, start2, end2, color1, bottom_alpha);
		end3.X = rect.X + i;
		end3.Y = rect.Y - i + rect.Height - 1;
		start3.X = rect.X + i;
		start3.Y = rect.Y + i + 1;
		ODDrawEdgeGlow(surface, start3, end3, color2, left_alpha);
		end4.X = rect.X - i + rect.Width - 1;
		end4.Y = rect.Y - i + rect.Height - 2;
		start4.X = rect.X - i + rect.Width - 1;
		start4.Y = i + rect.Y;
		ODDrawEdgeGlow(surface, start4, end4, color1, right_alpha);
	}
}

// FUNCTION: GAMEMD 0x00620720
void ODDrawArrowBitmap(Surface * surface, Rect const & rect, BOOL upward, BOOL pressed, bool dark)
{
	if (surface != NULL) {
		char fname[32];
		Rect destrect;
		Rect srcrect;

		char state = 'r';
		if (pressed) {
			state = 'p';
		}

		if (upward) {
			sprintf(fname, "guparrow%c.pcx", state);
		} else {
			sprintf(fname, "gdnarrow%c.pcx", state);
		}

		Surface * arrow = SurfaceCache.GetSurface(&fname[dark == false], NULL);
		if (arrow != NULL) {
			destrect = rect;
			destrect.Width = arrow->Get_Width();
			destrect.Height = arrow->Get_Height();

			srcrect.Y = 0;
			srcrect.X = 0;
			srcrect.Width = arrow->Get_Width();
			srcrect.Height = arrow->Get_Height();

			surface->Blit_From(destrect, *arrow, srcrect);
		}
	}
}

// FUNCTION: GAMEMD 0x00620810
int ODColorToHiColor(COLORREF color)
{
	if (color == 0xFFFFFFFF) {
		return(0xFFFFFFFF);
	}
	union ColorChannels {
		struct { unsigned int red : 8; unsigned int green : 8; unsigned int blue : 8; unsigned int alpha : 8; } channels;
		int value;
	} packed;
	packed.value = color;
	return(DSurface::Build_Hicolor_Pixel(color & 0xff, packed.channels.green, (color >> 16) & 0xff));
}

// FUNCTION: GAMEMD 0x00620870
COLORREF ODPixelToPaletteColor(unsigned short pixel)
{
	RGBClass color = DSurface::Deconstruct_Hicolor_Pixel(pixel);
	return PALETTERGB(color.Get_Red(), color.Get_Green(), color.Get_Blue());
}

namespace OwnerDraw
{
// FUNCTION: GAMEMD 0x006208F0
// OwnerDraw::DrawBeveledBorder
void DrawBeveledBorder(Surface & surf, Rect const & rect, int offset, int color)
{
	if (color == -1) {
		color = ODColorToHiColor(DefaultBorderColor);
	}
	int shades[2] = { BevelLightColor, BevelShadowColor };
	int pixels[2] = { ODColorToHiColor(shades[0]), ODColorToHiColor(shades[1]) };
	Rect work = rect;
	work.X -= offset;
	work.Y -= offset;
	work.Width += 2 * offset;
	work.Height += 2 * offset;

	for (int i = 0; i < offset; i++) {
		Point2D end1;
		Point2D start1;
		Point2D end2;
		Point2D start2;
		Point2D end3;
		Point2D start3;
		Point2D end4;

		if (offset == 2) color = pixels[i];

		end1.X = work.Width - i + work.X - 2;
		end1.Y = i + work.Y;
		start1.X = i + work.X;
		start1.Y = i + work.Y;
		surf.Draw_Line(start1, end1, color);

		end3.X = work.X + i;
		end3.Y = work.Y - i + work.Height - 1;
		start3.X = end3.X;
		start3.Y = work.Y + i + 1;
		surf.Draw_Line(start3, end3, color);

		if (offset == 2) color = pixels[offset - 1 - i];

		end2.X = work.Width - i + work.X - 1;
		start2.X = i + work.X;
		end2.Y = work.Y - i + work.Height - 1;
		start2.Y = end2.Y;
		surf.Draw_Line(start2, end2, color);

		end4.X = work.X - i + work.Width - 1;
		end4.Y = work.Y - i + work.Height - 2;
		surf.Draw_Line(Point2D(end4.X, i + work.Y), end4, color);

		if (offset == 2) {
			int middle =
				((((shades[0] & 0xFF00) + (shades[1] & 0xFF00)) / 2) & 0xFF00)
				+ ((((shades[0] & 0xFF0000) + (shades[1] & 0xFF0000)) / 2) & 0xFF0000)
				+ ((((shades[0] & 0xFF) + (shades[1] & 0xFF)) / 2) & 0xFF);

			color = ODColorToHiColor(middle);
			surf.Put_Pixel(Point2D(work.Width - i + work.X - 1, work.Y + i), color);
			surf.Put_Pixel(Point2D(work.X + i, work.Y - i + work.Height - 1), color);
		}
	}
}
}


// FUNCTION: GAMEMD 0x00620CD0
void ODDrawButtonRect(Surface & surf, Rect const & rect, int offset)
{
	Rect work = rect;

	int color1 = DSurface::Build_Hicolor_Pixel(39, 248, 116);
	int color2 = DSurface::Build_Hicolor_Pixel(19, 123, 57);
	int color3 = DSurface::Build_Hicolor_Pixel(30, 186, 87);
	int color4 = DSurface::Build_Hicolor_Pixel(24, 153, 71);

	work.X += -1 - offset;
	work.Y += -1 - offset;
	work.Width += 2 * offset + 2;
	work.Height += 2 * offset + 2;

	for (int i = 0; i < offset; i++) {

		Point2D end1;
		Point2D start1;
		Point2D end4;
		Point2D start4;

		end1.X = work.Width - i + work.X - 2;
		start1.X = i + work.X;
		end1.Y = i + work.Y;
		start1.Y = i + work.Y;
		surf.Draw_Line(start1, end1, color1);

		surf.Draw_Line(Point2D(i + work.X, work.Y - i + work.Height - 1), Point2D(work.Width - i + work.X - 1, work.Y - i + work.Height - 1), color2);

		surf.Draw_Line(Point2D(work.X + i, work.Y + i + 1), Point2D(work.X + i, work.Y - i + work.Height - 1), color3);

		end4.Y = work.Y - i + work.Height - 2;
		end4.X = work.X - i + work.Width - 1;
		start4.X = end4.X;
		start4.Y = i + work.Y;
		surf.Draw_Line(start4, end4, color4);
	}
}

// FUNCTION: GAMEMD 0x00620F60
int __fastcall ODDrawTextBG(Surface *surface, wchar_t const *text, RECT *rect, BitFont *font, unsigned color, int flags)
{
	unsigned pixel = (GetRValue(color) >> DSurface::RedLeft << DSurface::RedRight)
		| (GetBValue(color) >> DSurface::BlueLeft << DSurface::BlueRight)
		| (GetGValue(color) >> DSurface::GreenLeft << DSurface::GreenRight);
	int x = rect->left;
	int y = rect->top;
	int width = rect->right - x;
	int height = rect->bottom - y;
	if (font == NULL) {
		font = BitFont::Instance;
	}
	font->SetClipMode(true);
	font->SetBounds((LTRBStruct *)rect);
	font->SetColor(pixel);
	BitText::Instance->DrawText(font, surface, text, x, y, width, height, false, 0, 0);
	return 0;
}


// FUNCTION: GAMEMD 0x00621040
// OwnerDraw::DrawWideText
int __fastcall OwnerDraw::DrawWideText(Surface * surface, wchar_t const * text, LTRBStruct * rect, BitFont * font, unsigned color, int style, int p5, int scrollPixels, int p7, int p8)
{
	unsigned pixel = (GetRValue(color) >> DSurface::RedLeft << DSurface::RedRight)
		| (GetBValue(color) >> DSurface::BlueLeft << DSurface::BlueRight)
		| (GetGValue(color) >> DSurface::GreenLeft << DSurface::GreenRight);
	int x = rect->Left;
	int y = rect->Top;
	int width = rect->Right - rect->Left;
	int height = rect->Bottom - rect->Top;
#if defined(YR_X64_DX11)
	// These are the two owner-drawn button templates and the large body
	// rectangle selected by VecText. Keep ordinary controls on their old path.
	const auto* options = YR::Text::Legacy();
	const bool menu = options && options->menu && style==5 &&
		((width==123 && height==24) || (width==121 && height==20));
	const bool brief = options && options->brief && width>=400 && height>=100;
	const YR::Text::LayoutScope role(brief ? YR::Text::LayoutRole::Brief :
		menu ? YR::Text::LayoutRole::Menu : YR::Text::LayoutRole::Normal);
	LTRBStruct customBounds{};
	if (brief && surface && x>=0 && x<surface->Get_Width()) {
		customBounds = *rect;
		if (options->briefWidth) width = (std::min)(options->briefWidth,surface->Get_Width()-x);
		customBounds.Right = x+width;
		rect = &customBounds;
		if (options->mark) {
			const Rect border(x-3,y-3,width+6,height+6);
			const auto ink = DSurface::Build_Hicolor_Pixel(64,64,64);
			if (auto* page = YR::Display::PageCapture::For(surface))
				YR::Display::Page_Box(*page,border,ink,YR::Display::PageCommands::Outline);
			else surface->Draw_Rect(surface->Get_Rect(),border,ink);
		}
	}
	if (menu && text && font) {
		int tw{}, th{};
		if (font->GetTextDimension(text,&tw,&th,0x7fff) && tw>0 && tw<=width) {
			x += (width-tw)/2;
			width = tw;
			style &= ~1;
		}
	}
#endif
	if (style & 4) {
		int tw;
		int th;
		font->GetTextDimension(text, &tw, &th, width);
		y += (height - th) / 2;
	}
	font->SetClipMode(true);
	font->SetBounds(rect);
	font->SetColor(pixel);
#if defined(YR_X64_DX11)
	// Keep the clip fixed. Retain style changes and wrapping before the viewport.
	y -= scrollPixels;
	height += scrollPixels;
#endif
	BitText::Instance->DrawText(font, surface, text, x, y, width, height, style, p7, p8);
	return 0;
}

// FUNCTION: GAMEMD 0x00621150
float ODCalcTextRemapFactor(int hue)
{
	float val = 1.0f;

	int arr[3];
	arr[0] = 43;
	arr[1] = 128;
	arr[2] = 213;

	for (int i = 0; i < 3; i++) {
		int value = arr[i];

		if (hue > value - 16 && hue <= value) {
			val = float(value - hue);
			val *= (1.0f / 16);
			val *= (60.0f / 100);
			val += (40.0f / 100);
		} else if (hue > value && hue <= value + 16) {
			val = float(hue - value);
			val *= (1.0f / 16);
			val *= (60.0f / 100);
			val += (40.0f / 100);
		}
	}
	return(val);
}

extern bool GameInFocus;

// FUNCTION: GAMEMD 0x006211D0
// OwnerDraw::PrintTextFixedLength
int __fastcall OwnerDraw::PrintTextFixedLength(unsigned color, BitFont * font, Rect const & rect, wchar_t const * text, int length, int x_alignment, int y_alignment, Surface * surface, int unknown)
{
	if (!GameInFocus) {
		return 0;
	}
	if (surface == NULL) {
		surface = AlternateSurface;
	}
	int pixel = DSurface::Build_Hicolor_Pixel(GetRValue(color), GetGValue(color), GetBValue(color));
	int x = rect.X;
	int y = rect.Y;
	int width = rect.Width;
	int height = rect.Height;
	if (font == NULL) {
		font = BitFont::Instance;
	}
	int tw;
	int th;
	font->GetTextDimension(text, &tw, &th, width);
	if (x_alignment == 1) {
		x += (width - tw + 1) / 2;
	} else if (x_alignment == 2) {
		x += -((tw + 1) / 2);
	} else if (x_alignment == 3) {
		x += -1 - tw;
	} else if (x_alignment == 4) {
		x += width - tw - 1;
	}
	if (y_alignment == 1) {
		y += (height - th + 1) / 2;
	} else if (y_alignment == 2) {
		y += -((th + 1) / 2);
	} else if (y_alignment == 3) {
		y += -1 - th;
	}
	LTRBStruct bounds;
	bounds.Left = rect.X;
	bounds.Top = rect.Y;
	bounds.Right = rect.X + width;
	bounds.Bottom = rect.Y + height;
	font->SetClipMode(true);
	font->SetBounds(&bounds);
	font->SetColor(pixel);
	return BitText::Instance->Print(font, surface, text, x, y, length, unknown) - x;
}

// FUNCTION: GAMEMD 0x006213A0
void OwnerDraw::Draw_Item(LPDRAWITEMSTRUCT drawit)
{
	if (VisibleSurface != NULL && AlternateSurface != NULL) {
		RECT rect1;
		Get_Display_Rect(drawit->hwndItem, &rect1);
		RECT rect2;
		GetClientRect(drawit->hwndItem, &rect2);

		if (GetWindowLong(drawit->hwndItem, GWL_STYLE) & WS_BORDER) {
			int x = GetSystemMetrics(SM_CXBORDER);
			int y = GetSystemMetrics(SM_CYBORDER);
			rect1.left += x;
			rect1.right -= x;
			rect1.top += y;
			rect1.bottom -= y;
		}

		if (drawit->CtlType == ODT_BUTTON) {
			WinData * data = NULL;
			HWND window = drawit->hwndItem;
			HWND key = window;
			if (Dialogs.getPointer(key, &data) && data != NULL) {
				data->DrawItem.itemState = drawit->itemState;
				InvalidateRect(window, &drawit->rcItem, FALSE);
				UpdateWindow(window);
			}
		}
	}
}

// FUNCTION: GAMEMD 0x006214B0
void __fastcall OwnerDraw::CopyDimmedBackground(Rect const & rect, HWND hWnd, int alpha)
{
	OwnerDraw::WinData * winData = NULL;
	OwnerDraw::WinData * parentWinData = NULL;

	OwnerDraw::Dialogs.getPointer(hWnd, &winData);

	RECT rcClient;
	GetClientRect(hWnd, &rcClient);

	RECT dispChild;
	Get_Display_Rect(hWnd, &dispChild);

	Surface * surface = winData->cachedSurface;
	if (!surface) {
		surface = new BSurface(rcClient.right + 1, rcClient.bottom + 1, 2);
		winData->cachedSurface = surface;
		OwnerDraw::CachedSurfaceCount++;

		Rect dstFull(0, 0, rcClient.right + 1, rcClient.bottom + 1);

		HWND parent = GetParent(hWnd);
		OwnerDraw::Dialogs.getPointer(parent, &parentWinData);

		Surface * parentSurf = parentWinData->cachedSurface;
		if (parentSurf) {
			RECT dispParent;
			Get_Display_Rect(parent, &dispParent);

			Rect srcRel;
			srcRel.X = dispChild.left - dispParent.left;
			srcRel.Y = dispChild.top - dispParent.top;
			srcRel.Width = dispChild.right - dispChild.left + 1;
			srcRel.Height = dispChild.bottom - dispChild.top + 1;

			surface->Blit_From(dstFull, *parentSurf, srcRel, false, true);
		} else {
			Surface * srcSurf = VisibleSurface;

			Rect srcAbs;
			srcAbs.X = dispChild.left;
			srcAbs.Y = dispChild.top;
			srcAbs.Width = dispChild.right - dispChild.left + 1;
			srcAbs.Height = dispChild.bottom - dispChild.top + 1;
			if (srcSurf) {
				surface->Blit_From(dstFull, *srcSurf, srcAbs, false, true);
#if defined(YR_X64_DX11)
				Read_Menu_Transition(srcAbs, surface);
#endif
			}
		}

		unsigned short * surfptr = (unsigned short *)surface->Lock();
		if (surfptr) {
			for (int i = 0; i < surface->Get_Width() * surface->Get_Height(); ++i) {
				surfptr[i] = OD_Blend_Color(surfptr[i], 0, alpha);
			}
			surface->Unlock();
		}
	}

	Rect src;
	src.X = rect.X;
	src.Y = rect.Y;
	src.Width = rect.Width;
	src.Height = rect.Height;
	src.X -= dispChild.left;
	src.Y -= dispChild.top;

	AlternateSurface->Blit_From(rect, *surface, src, false, true);
}

// FUNCTION: GAMEMD 0x006217E0
void __fastcall OwnerDraw::BlendGradientRect(Rect const & rect, Surface & surface, int color, int amount)
{
	int fade = 1;
	int run = (rect.Width * amount) >> 16;

	if (run < 0) return;
	if (run == 0) run = 1;

	unsigned short * surfptr = (unsigned short *)surface.Lock();
	if (!surfptr) return;

	for (int row = 0; row < rect.Height; row++) {
		int idx = rect.X + (rect.Y + row) * (surface.Stride() / 2);

		int q_div4 = rect.Height / 4;
		if (row == (q_div4 * 3)) {
			fade = 1;
		}
		if (row == q_div4) {
			fade = 0;
		}

		if (run > 0) {
			unsigned short * pixptr = &surfptr[idx];
			for (int i = 0; i < run; i++) {
				if (fade) {
					int alpha = (255 * (i + 1)) / rect.Width;
					*pixptr = OD_Blend_Color(*pixptr, color, alpha);
				} else {
					*pixptr = color;
				}
				pixptr++;
			}
		}
	}

	surface.Unlock();
}

// FUNCTION: GAMEMD 0x006219D0
void __fastcall ODDrawBevelDarken(Rect const &rect, Surface &surface, int xpos, int ypos)
{
	unsigned short *surfptr = (unsigned short *)surface.Lock();

	if (surfptr != NULL) {
		int stride = surface.Stride() / 2;
		int y;

		for (y = rect.Y; y < rect.Y + rect.Height; ++y) {
			int index = y * stride + rect.X;

			for (int x = rect.X; x < rect.X + xpos; ++x) {
				unsigned short px = surfptr[index];

				surfptr[index] = ((px >> 1) & ((ODRComponentMask >> 1) & (unsigned int)ODRComponentMask)) |
				                 ((px >> 1) & ((ODGComponentMask >> 1) & ODGComponentMask)) |
				                 ((px >> 1) & (ODBComponentMask >> 1));

				index++;
			}
		}

		for (y = rect.Y; y < rect.Y + ypos; ++y) {
			int index = y * stride + rect.X + xpos;

			for (int x = rect.X + xpos; x < rect.Width + rect.X; ++x) {
				unsigned short px = surfptr[index];

				surfptr[index] = ((px >> 1) & ((ODRComponentMask >> 1) & (unsigned int)ODRComponentMask)) |
				                 ((px >> 1) & ((ODGComponentMask >> 1) & ODGComponentMask)) |
				                 ((px >> 1) & (ODBComponentMask >> 1));

				index++;
			}
		}

		surface.Unlock();
	}
}

// FUNCTION: GAMEMD 0x00621B80
void __fastcall ODFillRectTrans(Rect * rect, Surface * surface, unsigned short color, int alpha)
{
	unsigned short * pixels = (unsigned short *)surface->Lock();
	if (pixels) {
		int stride = surface->Stride() / 2;
		for (int y = rect->Y; y < rect->Y + rect->Height; ++y) {
			int index = y * stride + rect->X;
			for (int x = rect->X; x < rect->X + rect->Width; ++x) {
				pixels[index] = OD_Blend_Color(pixels[index], color, alpha);
				++index;
			}
		}
		surface->Unlock();
	}
}

// FUNCTION: GAMEMD 0x00621D30
void ODDrawBitsStrand(Rect const & rect, Surface & surface)
{
	unsigned char paldata[768];
	Surface *img = SurfaceCache.GetSurface("bits_i.pcx", paldata);
	Surface *mask = SurfaceCache.GetSurface("bits_a.pcx", NULL);
	int index = 0;
	SurfaceCacheConvertPalette(paldata);
	Rect work = rect;
	int rnd;

	for (int x = 0; x < rect.Width; x += 10) {
		rnd = rand() % 8;
		work.Set(rect.X+x, rect.Y+1, 10, 12);
		SurfaceCache.DrawMasked(work, surface, *img, *mask, paldata, 0, 10 * rnd, 0);

		rnd = rand() % 8;
		work.Set(rect.X+x, rect.Y+rect.Height-16, 10, 12);
		SurfaceCache.DrawMasked(work, surface, *img, *mask, paldata, 0, 10 * rnd, 0);

		index++;

		if ((index % 6) == 0) {
			x += 10;
		}
	}
}

class ConvertClass;
namespace OwnerDraw { void Paint(HWND window); }
extern SHPStruct * DAT_00B0FC80;
extern SHPStruct * DAT_00B0FC84;
extern SHPStruct * DAT_00B0FC88;
extern SHPStruct * DAT_00B0FC8C;
#if defined(YR_X64_DX11)
void __fastcall FUN_0072F540(Surface * surface, Rect const * rect, bool flag, HWND dialog, int type);

// Only registered for the known pause children below. Keep DefaultHandler's
// focus, tooltip and input processing, including text changes on mouse move.
static LRESULT CALLBACK Pause_Label_Handler(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	using namespace YR::Display;
	if (message == WM_USER + 178 || message == WM_USER + 180) {
		// StaticHandler normally restores its private bitmap and invalidates.
		// A retained label has no bitmap and simply replaces its old glyphs.
		InvalidateRect(window, nullptr, FALSE);
	}
	if (message == WM_PAINT) {
		auto* data = Find_Data(window);
		const HWND dialog = GetParent(window);
		auto* parent = Find_Data(dialog);
		RECT rect{};
		if (data && parent && !data->skipDraw && !data->cachedSurface && !data->StaticMovieHandle
			&& !data->StaticFillBackground && (data->StaticDrawMode == 0 || data->StaticDrawMode == 1)
			&& AlternateSurface && data->Font && Get_Display_Rect(window, &rect)) {
			const auto slot = Pause_Label_Slot(parent->DialogID, GetDlgCtrlID(window));
			const bool popup = Confirmation_Dialog(parent->DialogID);
			const bool reveal = data->StaticDrawMode == 1;
			if (!data->text || (reveal && !data->StaticAnimationRunning)) {
				Remove_Game_Menu_Item(window);
				ValidateRect(window, nullptr);
				return 0;
			}
			RECT area = rect;
			++area.right;
			++area.bottom; // BitFont bounds are inclusive.
			if (auto* list = Begin_Pause_Control(dialog, window, slot, area, popup)) {
				const LONG style = GetWindowLong(window, GWL_STYLE);
				const int flags = (style & SS_CENTER) ? 17 : (style & SS_RIGHT) ? 18 : 16;
				const auto color = style & WS_DISABLED ? OD_CONTROL_COLOR(LabelDisabled, OwnerDraw::DisabledTextColor)
					: data->Static.textColor;
				{
					PageCapture capture(AlternateSurface, list);
					OwnerDraw::DrawWideText(AlternateSurface, data->text, reinterpret_cast<LTRBStruct*>(&rect),
						data->Font, color, flags, data->StaticTextFlags, 0, data->StaticTextRevealCount, data->StaticColorAdjust);
				}
				// A failed upload has not touched the backing surface. Let
				// StaticHandler paint and advance the reveal exactly once.
				if (Show_Pause_Art(popup)) {
					if (data->StaticSoundIndex != -1) VocClass::PlayGlobal(data->StaticSoundIndex, 1.0f, 0x2000, nullptr);
					if (reveal) {
						const int end = int(wcslen(data->text)) + data->StaticColorAdjust + 1;
						if (data->StaticTextRevealCount < end
							&& (data->StaticTextRevealCount += data->StaticTextRevealStep) >= end) KillTimer(window, 0);
					}
					ValidateRect(window, nullptr);
					return 0;
				}
			}
		}
		Remove_Game_Menu_Item(window);
	}
	return OwnerDraw::StaticHandler(window, message, wparam, lparam);
}

static YR::Display::MenuComposition Read_Menu_Composition(bool focused);

static void Recover_Pause_Field(HWND window, YR::Display::PanelSlot slot)
{
	using namespace YR::Display;
	const HWND dialog = GetParent(window);
	if (!Missing_Pause_Field(dialog, slot)) return;
	auto* owner = Find_Data(dialog);
	auto* cache = owner ? owner->cachedSurface : nullptr;
	if (cache && cache->Bytes_Per_Pixel() == 2) {
		if (auto* pixels = cache->Lock()) {
			Restore_Pause_Field(dialog, slot, pixels, cache->Stride(), {cache->Get_Width(), cache->Get_Height()});
			cache->Unlock();
		}
	}
}

static void Invalidate_Pause_Field(HWND window, UINT message, WPARAM wparam, YR::Display::PanelSlot slot)
{
	// Native geometry changes drop the panel before the next WM_PAINT.
	// Ask the parent to rebuild both the old footprint and the new mask.
	if (message == WM_MOVE || message == WM_SIZE || (message == WM_SHOWWINDOW && !wparam)
		|| message == WM_DESTROY) {
		const HWND dialog = GetParent(window);
		if (YR::Display::Missing_Pause_Field(dialog, slot)) InvalidateRect(dialog, nullptr, FALSE);
	}
}

static LRESULT CALLBACK Pause_Edit_Handler(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	using namespace YR::Display;
	if (message == WM_PAINT) {
		const HWND dialog = GetParent(window);
		auto* data = Find_Data(window);
		RECT field{};
		if (data && data->editText && data->Font && AlternateSurface && !MenuCapture::current
			&& Get_Display_Rect(window, &field)) {
			++field.right;
			++field.bottom;
			const RECT outer = Pause_Field_Frame(field);
			if (Pause_Field_Ready(dialog, window, PanelSlot::PauseEditFrame, outer)) {
				const auto ime = Read_Menu_Composition(data->hasFocus != 0);
				int scroll = data->scrollStart;
				auto text = Pause_Rect(field);
				text.X += 2;
				text.Width -= 2;
				MenuCommands.Reset();
				DAT_00AC48C8 = data->caretBlink;
				{
					MenuCapture capture(MenuCommands, AlternateSurface);
					Draw_Menu_Edit_Run(AlternateSurface, &text, data->editText->get(), data->caretIndex, data->Font,
						OD_CONTROL_COLOR(Edit, OwnerDraw::PrimaryTextColor), &scroll, data->hasFocus,
						(data->styleFlags & ES_PASSWORD) != 0, 0, 0, ime);
				}
				auto* list = Begin_Pause_Control(dialog, window, PanelSlot::PauseEdit, outer, false);
				if (list && Record_Pause_Input(*list, MenuCommands, outer) && Show_Pause_Art(false)) {
					data->scrollStart = scroll;
					ValidateRect(window, nullptr);
					return 0;
				}
			}
		}
		Recover_Pause_Field(window, PanelSlot::PauseEditFrame);
		Remove_Game_Menu_Item(window);
	} else Invalidate_Pause_Field(window, message, wparam, PanelSlot::PauseEditFrame);
	// Preserve native focus handoff, selection, IME, input limits and timers.
	return OwnerDraw::NewEditHandler(window, message, wparam, lparam);
}

static bool Prepare_Pause_Field(HWND dialog, HWND window, OwnerDraw::WinData& data,
	YR::Display::PanelSlot slot, RECT field, RECT outer)
{
	using namespace YR::Display;
	auto* list = Begin_Pause_Field(dialog, window, slot, outer, field);
	if (!list) return false;
	const unsigned light = OwnerDraw::BevelLightColor, shadow = OwnerDraw::BevelShadowColor;
	const unsigned middle = (light & shadow) + (((light ^ shadow) & 0xfefefe) >> 1);
	Record_Pause_Frame(*list, field, static_cast<unsigned char>(data.alpha),
		ODColorToHiColor(light), ODColorToHiColor(shadow), ODColorToHiColor(middle));
	if (!Show_Pause_Art(false)) return false;
	if (data.cachedSurface) On_WM_NCDESTROY(window);
	return true;
}

static void Bind_Pause_Edit(HWND dialog)
{
	using namespace YR::Display;
	HWND edit = GetDlgItem(dialog, IDC_MISSION_SAVE_DESC);
	WNDPROC* handler = nullptr;
	if (!edit || !OwnerDraw::SubclassProcs.getPointer(edit, &handler)
		|| (*handler != OwnerDraw::NewEditHandler && *handler != Pause_Edit_Handler)) return;
	auto* data = Find_Data(edit);
	RECT field{};
	PauseRegion region{};
	if (data && Get_Display_Rect(edit, &field) && !IsRectEmpty(&field)
		&& (GetWindowLong(edit, GWL_STYLE) & WS_VISIBLE) && Pause_Underlay(region)) {
		++field.right;
		++field.bottom;
		const RECT outer = Pause_Field_Frame(field);
		const auto lower = Pause_Bands(region.controls).lower;
		RECT clipped{};
		// Only the stock separate description band can own this backing.
		if (IntersectRect(&clipped, &lower, &outer) && EqualRect(&clipped, &outer)
			&& Prepare_Pause_Field(dialog, edit, *data, PanelSlot::PauseEditFrame, field, outer)) {
			*handler = Pause_Edit_Handler;
			return;
		}
	}
	Remove_Game_Menu_Item(edit);
}

void YR::Display::Include_Pause_Scrollbar(HWND window, int id, PauseControls& controls)
{
	// ListBoxHandler shrinks the list and creates its scrollbar as a sibling.
	// Keep that sibling visible when the Load/Delete list forms its own band.
	auto* data = Find_Data(window);
	RECT scroll{};
	if (data && reinterpret_cast<UINT_PTR>(data->attachedWindow) > 1
		&& Get_Display_Rect(data->attachedWindow, &scroll) && !IsRectEmpty(&scroll))
		Add_Pause_Control(controls, id, scroll);
}

bool YR::Display::PauseRows::Print(Surface& surface, BitFont& font, PauseCell cell, const Rect& area, int limit)
{
	if (!cell.text || !*cell.text) return true;
	int width, height;
	if (!font.GetTextDimension(cell.text, &width, &height, 0) || height != font.field_1C) return false;
	wchar_t clipped[515];
	if (width > limit) {
		// File descriptions are single-line. Fit the prefix once instead
		// of measuring every successively shorter string with three dots.
		const int room = limit - font.String_Pixel_Width(L"...", 0);
		if (room < 0) return false;
		const auto keep = font.Chars_In_Width(cell.text, room, 511, 0);
		std::memcpy(clipped, cell.text, keep * sizeof(wchar_t));
		std::memcpy(clipped + keep, L"...", sizeof(L"..."));
		cell.text = clipped;
	}
	OwnerDraw::PrintTextFixedLength(cell.color, &font, area, cell.text, int(wcslen(cell.text)), 0, 0, &surface, 0);
	return true;
}

inline int Get_Item_Text(HWND window, int index, wchar_t* buffer, int size);

static bool Pause_List_Field(HWND window, HWND scrollbar, RECT& field, RECT& outer)
{
	RECT client{};
	if (!Get_Display_Rect(window, &field) || !GetClientRect(window, &client)
		|| field.right - field.left != client.right || field.bottom - field.top != client.bottom) return false;
	InflateRect(&field, -OwnerDraw::ControlInsetPx, -OwnerDraw::ControlInsetPx);
	if (IsRectEmpty(&field) || field.right - field.left <= YR::Display::PauseRows::X[2]) return false;
	outer = YR::Display::Pause_Field_Frame(field);
	if (!scrollbar) return true;
	RECT scroll{};
	if (reinterpret_cast<UINT_PTR>(scrollbar) <= 1 || !Get_Display_Rect(scrollbar, &scroll)) return false;
	InflateRect(&scroll, -OwnerDraw::ControlInsetPx, -OwnerDraw::ControlInsetPx);
	return YR::Display::Clip_Pause_List(outer, YR::Display::Pause_Field_Frame(scroll));
}

static bool Paint_Pause_List(HWND window, OwnerDraw::WinData& data)
{
	using namespace YR::Display;
	const HWND dialog = GetParent(window);
	auto* columns = data.ListBox.columns;
	if (!columns || columns->length() != 3 || !AlternateSurface || !data.Font || MenuCapture::current
		|| PageCapture::current) return false;
	const int count = int(SendMessage(window, LB_GETCOUNT, 0, 0));
	const int height = int(SendMessage(window, LB_GETITEMHEIGHT, 0, 0));
	// This query also runs the original scrollbar synchronization before
	// we check the final field width. A resize retires both GPU layers.
	const int first = int(SendMessage(window, LB_GETTOPINDEX, 0, 0));
	RECT field{}, outer{};
	if (!Pause_List_Field(window, data.attachedWindow, field, outer)
		|| height <= 1 || count < 0 || (count > (field.bottom - field.top) / height) != bool(data.attachedWindow))
		return false;
	if (!Pause_Field_Ready(dialog, window, PanelSlot::PauseListFrame, outer)) return false;
	OwnerDraw::ColumnData* cols[3]{};
	// Resolve the three known columns once per list invalidation. Custom
	// columns, pictures and ping bars keep their original owner draw.
	for (int i = 0; i < 3; ++i) {
		if (!columns->getPointer(&cols[i], i) || cols[i]->xPos != PauseRows::X[i]
			|| cols[i]->width != PauseRows::Width[i]) return false;
	}
	const bool disabled = (GetWindowLong(window, GWL_STYLE) & WS_DISABLED) != 0;
	const unsigned ink = OD_CONTROL_COLOR(List, OwnerDraw::PrimaryTextColor);
	const unsigned dim = OD_CONTROL_COLOR(ListDisabled, OwnerDraw::DisabledTextColor);
	const auto fill = ODColorToHiColor(OD_CONTROL_COLOR(ListSelection, OwnerDraw::ListSelectionFillColor));
	wchar_t primary[512];
	auto* output = Begin_Pause_Control(dialog, window, PanelSlot::PauseRows, outer, false);
	return output && PauseRows::Record(*output, *AlternateSurface, *data.Font, field, height, first, count, fill,
		[&](int index, PauseCell (&row)[3], bool& selected) {
			int state = 0;
			selected = data.ListBox.selStates && data.ListBox.selStates->get(state, index) && state > 0;
			// Read only the name, date and time at this visible index.
			for (int i = 0; i < 3; ++i) {
				OwnerDraw::CellData* cell = nullptr;
				if (!cols[i]->cells.getPointer(&cell, index) || cell->type == OwnerDraw::CellData::INVALID) continue;
				if (cell->type == OwnerDraw::CellData::PRIMARY) {
					if (i) return false;
					Get_Item_Text(window, index, primary, 512);
					row[i].text = primary;
				} else if (cell->type == OwnerDraw::CellData::TEXT) row[i].text = cell->string.get();
				else return false;
				row[i].color = disabled ? dim : cell->color == -1 ? ink : unsigned(cell->color);
			}
			return true;
		}) && Show_Pause_Art(false);
}

// DefaultHandler identifies ListBoxHandler by address when transferring
// focus. Leave that mapping intact and intercept only a pending list paint.
static LRESULT CALLBACK Pause_List_Handler(HWND window, UINT message, WPARAM wparam, LPARAM lparam,
	UINT_PTR id, DWORD_PTR)
{
	if (message == WM_NCDESTROY) RemoveWindowSubclass(window, Pause_List_Handler, id);
	if (message == WM_PAINT && GameInFocus) {
		auto* data = Find_Data(window);
		if (data && !data->paintDisabled) {
			if (GetUpdateRect(window, nullptr, FALSE) && Paint_Pause_List(window, *data)) {
				ValidateRect(window, nullptr);
				if (reinterpret_cast<UINT_PTR>(data->attachedWindow) > 1)
					InvalidateRect(data->attachedWindow, nullptr, FALSE);
				return 0;
			}
			Recover_Pause_Field(window, YR::Display::PanelSlot::PauseListFrame);
			YR::Display::Remove_Game_Menu_Item(window);
		}
	} else Invalidate_Pause_Field(window, message, wparam, YR::Display::PanelSlot::PauseListFrame);
	return DefSubclassProc(window, message, wparam, lparam);
}

static void Bind_Pause_List(HWND dialog, int id)
{
	using namespace YR::Display;
	HWND window = GetDlgItem(dialog, id);
	WNDPROC handler = nullptr;
	if (!window || !OwnerDraw::SubclassProcs.getValue(window, handler) || handler != OwnerDraw::ListBoxHandler) return;
	auto* data = Find_Data(window);
	RECT field{}, outer{};
	if (data && (GetWindowLong(window, GWL_STYLE) & WS_VISIBLE)
		&& Pause_List_Field(window, data->attachedWindow, field, outer)
		&& SetWindowSubclass(window, Pause_List_Handler, id, 0)
		&& Prepare_Pause_Field(dialog, window, *data, PanelSlot::PauseListFrame, field, outer)) return;
	RemoveWindowSubclass(window, Pause_List_Handler, id);
	Remove_Game_Menu_Item(window);
}

void YR::Display::Bind_Pause_Labels(HWND dialog, int type)
{
	// Use the existing control table, which is retired by ODRemoveFromDict.
	// Do not subclass unrelated controls or enumerate the dialog's children.
	auto bind = [&](int id) {
		HWND child = GetDlgItem(dialog, id);
		WNDPROC* handler = nullptr;
		if (child && OwnerDraw::SubclassProcs.getPointer(child, &handler)
			&& (*handler == OwnerDraw::StaticHandler || *handler == Pause_Label_Handler)) {
			// Parent paint replaces every old pixel before the children repaint.
			// Drop a pre-activation or fallback bitmap only at this safe point.
			auto* data = Find_Data(child);
			if (data && !data->StaticMovieHandle && data->StaticDrawMode <= 1 && !data->StaticFillBackground) {
				if (data->cachedSurface) On_WM_NCDESTROY(child);
				*handler = Pause_Label_Handler;
			}
		}
	};
	if (Confirmation_Dialog(type)) {
		bind(IDC_MSGBOX_TEXT);
	} else if (Pause_Dialog(type)) {
		if (const auto list = Pause_List_ID(type)) Bind_Pause_List(dialog, list);
		if (type == IDD_MISSION_SAVE) Bind_Pause_Edit(dialog);
		bind(1685);
		if (type == IDD_MISSION_ABORT) bind(-1);
		else {
			bind(1684);
			if (Pause_Label_Slot(type, 1036) == PanelSlot::PauseCaption) bind(1036);
		}
	}
}

static bool Paint_Pause_Confirmation(HWND dialog, int type, Surface& surface, const Rect& area,
	ConvertClass* palette, const void* image)
{
	using namespace YR::Display;
	PauseRegion region{{area.X, area.Y, area.X + area.Width, area.Y + area.Height}};
	// The original panel is transparent. Retain the actual list selection
	// underneath it even when the dialog art is missing or has a custom palette.
	Restore_Pause_Modal_Base(surface, region.bounds);
	auto* list = Begin_Pause_Art(dialog, region, true);
	if (!list || !palette || !image || !Confirmation_Dialog(type)
		|| !Include_Pause_Control(dialog, IDC_MSGBOX_TEXT, region.controls)) return false;
	int primary = IDC_MSGBOX_OK;
	int secondary = 0;
	switch (type) {
	case IDD_MSGBOX_1: primary = 1472; break;
	case IDD_MSGBOX_3_SMALL: primary = IDOK; break;
	case 252: primary = IDOK; secondary = IDCANCEL; break;
	case 269: primary = 1473; secondary = 1472; break;
	case 288:
	case 289: secondary = IDCANCEL; break;
	case 294: primary = IDYES; secondary = IDNO; break;
	}
	if (!Include_Pause_Control(dialog, primary, region.controls)
		|| (secondary && !Include_Pause_Control(dialog, secondary, region.controls))
		|| (type == 289 && !Include_Pause_Control(dialog, 1455, region.controls))) return false;
	IntersectRect(&region.controls, &region.controls, &region.bounds);
	auto* shape = static_cast<SHPStruct*>(const_cast<void*>(image));
	if (!Record_Pause_Art(*list, region, *palette, shape, true) || !Show_Pause_Art(true)) return false;
	Bind_Pause_Labels(dialog, type);
	const POINT origin{area.X, area.Y};
	Pause_Patch(surface, *palette, shape, origin, origin, region.controls);
	return true;
}
#else
void __fastcall FUN_0072F540(Surface * surface, Rect const * rect, bool flag);
#endif
bool FUN_0072E260(void);
void __fastcall FUN_0072E450(Surface * surface, Rect const * rect, bool flag);
void __fastcall FUN_0072E730(Surface * surface, Rect const * area, ConvertClass * convert, SHPStruct * shape800, SHPStruct * shape);
void __fastcall FUN_0072E8C0(Surface * surface, Rect const * rect);
void __fastcall FUN_0072E860(Surface * surface, Rect const * rect);
void __fastcall FUN_0072E920(Surface * surface, Rect const * rect);
ConvertClass * FUN_0072AFF0(void);
ConvertClass * FUN_0072B010(void);
ConvertClass * FUN_0072B030(void);

#if defined(YR_X64_DX11)
extern SHPStruct *DAT_00B0FA74, *DAT_00B0FA38, *DAT_00B0FAE8, *DAT_00B0FA54;
extern Rect *DAT_00B0FC24, *DAT_00B0FC2C;
ConvertClass *FUN_0072E2A0(void);

bool Get_MP_Score_Shade(HWND window, Rect& area);

static bool Try_Menu_Backdrop(HWND window, const OwnerDraw::WinData &data, const Rect &area)
{
	using namespace YR::Display;
	const bool score = data.DialogID == 0x108;
	const bool coop = data.DialogID == 0xbc6;
	const bool campaign = data.DialogID == 0x103;
	const bool result = score || coop || campaign;
	if ((!result && data.DialogID != IDD_MAIN_MENU) || data.LayoutBand != 1
		|| data.HasTopPanelAnimation != coop || data.HasButtonAnimation != coop
		|| data.HasMainScreenAnimation != campaign || !Menu_Backdrop_Available(window)
		|| !GameInFocus || ScenarioActive || !VisibleSurface || !AlternateSurface || Session.FUN_0069BBE0()
		|| !static_cast<DSurface *>(VisibleSurface)->Uses_Window_Presentation()
		|| !FUN_0072E260() || window != WS_Top_Window() || !IsWindowVisible(window) || Is_Web_Browser_Visible()
		|| area.X || area.Y || area.Width != VideoModeWidth || area.Height != VideoModeHeight) return false;
	// The first paint supplies the base for the opening slide.
	// Wait for its final invalidation and relinquish the layer before closing.
	if (result && ((data.HasOpenAnimation && data.animState < 2)
		|| data.HasFadeAnimation || !IsWindowEnabled(window))) return false;
	if (coop && !DAT_00B0FC14) return false;
	RECT shade{};
	if (score) {
		Rect box;
		if (!Get_MP_Score_Shade(window, box)) return false;
		shade = Menu_Rect(box);
	} else if (!result) {
		// Never cover a software movie with an opaque retained menu. Its first
		// successful YUV upload invalidates the parent to enable this path.
		const auto *movie = Find_Data(GetDlgItem(window, 0x71a));
		if (movie && movie->StaticMovieHandle && !Menu_Movie_Ready(window)) return false;
	}
	// Draw mode changes toggle the empty slot artwork independently of
	// WM_WINDOWPOSCHANGED. Retain the bit only while this layer exists.
	static bool emptyRows;
	static RECT previousShade{};
	if (Menu_Backdrop_Ready(window) && emptyRows == (data.Unknown_0D4 != 0)
		&& (!score || EqualRect(&shade, &previousShade))) {
		Request_Cursor_Present();
		return true;
	}
	emptyRows = data.Unknown_0D4 != 0;
	previousShade = shade;
	const bool compact = VideoModeWidth == 640;
	const MenuBackdrop art{FUN_0072E280(), FUN_0072E2A0(), OwnerDraw::GetSmallButtonAnimConvert(),
		data.StaticShapeDrawer, DAT_00B0FAF8, DAT_00B0FA74, OwnerDraw::SmallButtonAnimShape,
		DAT_00B0FA38, compact ? DAT_00B0FAE8 : DAT_00B0FA54,
		compact ? data.DialogBackground : data.DialogBackgroundEx, *DAT_00B0FC20, *DAT_00B0FC24,
		*DAT_00B0FC10, *DAT_00B0FC28, *DAT_00B0FC2C, *DAT_00B0FC1C, DAT_00B0FA20, data.Unknown_0D4 != 0};
	return Try_Menu_Paint(window, window, AlternateSurface, [&](MenuPaint &paint) {
		if (coop) art.Build_Coop(paint, {area.Width, area.Height}, DAT_00B0F9DC, DAT_00B0FC14->Top_Left());
		else if (campaign) art.Build_Campaign(paint, {area.Width, area.Height}, DAT_00B0FB00);
		else art.Build(paint, {area.Width, area.Height}, shade);
	}, MenuPlane::Backdrop);
}
#endif

// FUNCTION: GAMEMD 0x00621E90
void __fastcall OwnerDraw::Paint(HWND window)
{
	WinData * entry = Find_Data(window);
	if (entry == NULL) {
		return;
	}
	RECT rcClient;
	GetClientRect(window, &rcClient);

	RECT rcDisp;
	Get_Display_Rect(window, &rcDisp);

	Rect rFull;
	rFull.Set(rcDisp.left, rcDisp.top, rcDisp.right - rcDisp.left, rcDisp.bottom - rcDisp.top);
	if (rFull.Width <= rcClient.right) {
		rFull.Width = rcClient.right;
	}
	if (rFull.Height <= rcClient.bottom) {
		rFull.Height = rcClient.bottom;
	}

	if (entry->paintDisabled == 0) {
#if defined(YR_X64_DX11)
		if (Try_Menu_Backdrop(window, *entry, rFull)) return;
		if (auto* end = YR::Display::MenuHandoff::current; end && end->dialog == window) {
			// The parent is about to overwrite this page with fresh artwork.
			YR::Display::Remove_Game_Menu_Item(end->item);
		}
		if (YR::Display::Menu_Backdrop_Ready(window)) YR::Display::Remove_Game_Menu_Item(window);
#endif
		Surface * surf = entry->cachedSurface;
		if (!surf) {
			surf = new BSurface(rcClient.right, rcClient.bottom, 2);
			entry->cachedSurface = surf;
			OwnerDraw::CachedSurfaceCount++;
		}

		int mode = entry->LayoutBand;
		if (mode == 1) {
			if (Session.FUN_0069BBE0()) {
#if defined(YR_X64_DX11)
				FUN_0072F540(surf, &rFull, false, window, entry->DialogID);
#else
				FUN_0072F540(surf, &rFull, false);
#endif
			} else if (FUN_0072E260()) {
				FUN_0072E450(surf, &rFull, !entry->Unknown_0D4);

				ConvertClass *a = FUN_0060C4E0(window);
				SHPStruct *b = FUN_0060CE40(window);
				FUN_0072E730(surf, &rFull, a, b, FUN_0060CEA0(window));

				if (entry->HasTopPanelAnimation) {
					FUN_0072E8C0(surf, &rFull);
				}
				if (entry->HasButtonAnimation) {
					FUN_0072E860(surf, &rFull);
				}
				if (FUN_0060CC60(window)) {
					FUN_0072E920(surf, &rFull);
				}
			}
		} else if (mode == 2) {
			Rect dst = rFull;
			dst.X = 0;
			dst.Y = 0;
#if defined(YR_X64_DX11)
			Read_Menu_Transition(rFull);
#endif
			surf->Blit_From(dst, *AlternateSurface, rFull, false, true);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const void* shape;
#else
			SHPStruct * shape;
#endif
			ConvertClass * palette;
			if (Session.FUN_0069BBE0()) {
				int theme = Scen->PlayerSideIndex;
				if (theme == 0) {
					shape = DAT_00B0FC84;
					palette = FUN_0072AFF0();
				} else if (theme == 1) {
					shape = DAT_00B0FC88;
					palette = FUN_0072AFF0();
				} else {
					shape = DAT_00B0FC8C;
					palette = FUN_0072B010();
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// A custom background and palette must be available as a pair.
				const auto& ui = AresUI::ForSide(theme);
				if (ui.dialog[0] && ui.dialogPal[0]) {
					if (auto* image = AresUI::Shape(ui.dialog)) {
						if (auto* colors = AresUI::Palette(ui.dialogPal, nullptr)) {
							shape = image;
							palette = colors;
						}
					}
				}
#endif
			} else {
				shape = DAT_00B0FC80;
				palette = FUN_0072B030();
			}
#if defined(YR_X64_DX11)
			if (!Session.FUN_0069BBE0() || !Paint_Pause_Confirmation(window, entry->DialogID, *surf, rFull, palette, shape)) {
				YR::Display::Clear_Pause_Art(window, true);
#endif
			Point2D position(0, 0);
			if (palette && shape) {
				Draw_Shape(*surf, *palette, (ShapeSet const *)shape, 0, position, dst, SHAPE_WIN_REL);
			}
#if defined(YR_X64_DX11)
			}
#endif
		} else {
			Surface * back = SurfaceCache.GetSurface(DAT_00833654, NULL);

			Rect dst = rFull;
			Rect src = rFull;
			dst.X -= rcDisp.left;
			dst.Y -= rcDisp.top;

			int width = back->Get_Width();
			int height = back->Get_Height();
			if (VideoModeWidth > width) {
				src.X += (VideoModeWidth - width) / -2;
			}
			if (VideoModeHeight > height) {
				src.Y += (VideoModeHeight - height) / -2;
			}
			surf->Blit_From(dst, *back, src, false, true);
		}

		if (surf) {
			Rect srcOnXs = rFull;
			srcOnXs.X -= rcDisp.left;
			srcOnXs.Y -= rcDisp.top;
			AlternateSurface->Blit_From(rFull, *surf, srcOnXs, false, true);
		}
	}
}

// FUNCTION: GAMEMD 0x006223C0
void On_WM_NCDESTROY(HWND window)
{
	OwnerDraw::WinData * data;
	if (OwnerDraw::Dialogs.getPointer(window, &data)) {
		if (data != NULL && data->cachedSurface != NULL) {
			delete data->cachedSurface;
			data->cachedSurface = NULL;
			OwnerDraw::CachedSurfaceCount--;
		}
	}
}

// FUNCTION: GAMEMD 0x00622440
int WINAPI ODUpdateWindowRect(HWND window, RECT *rect)
{
	InvalidateRect(window, rect, FALSE);
	UpdateWindow(window);
	return(1);
}

// FUNCTION: GAMEMD 0x00622470
BOOL CALLBACK ODAddWindowToList(HWND window, ArrayList<HWND> * list)
{
	if (list != NULL) {
		list->add(window, list->length());
	}
	return(TRUE);
}

// FUNCTION: GAMEMD 0x006225E0
int OwnerDraw::Capture_Mouse(void)
{
	if (MouseCursor != NULL) {
		if (MouseCursor->Is_Captured() == true) {
			MouseCursor->Release_Mouse();
		}
	}
	_mouse_counter++;
	return(_mouse_counter);
}

// FUNCTION: GAMEMD 0x00622610
int OwnerDraw::Release_Mouse(void)
{
	if (_mouse_counter > 0) {
		_mouse_counter--;
	}
	if (_mouse_counter == 0) {
		if (MouseCursor != NULL) {
			if (!MouseCursor->Is_Captured()) {
				MouseCursor->Capture_Mouse();
			}
		}
	}
	return(_mouse_counter);
}

void __fastcall Add_Modeless_Dialog(HWND dialog);

// FUNCTION: GAMEMD 0x00622650
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
HWND __fastcall UI::BeginDialog(int resource, DLGPROC proc, int param)
{
	return BeginDialogWithContext(resource, proc, param, nullptr);
}

HWND __fastcall UI::BeginDialogWithContext(int resource, DLGPROC proc, int param, void* context)
{
#if defined(YR_X64_DX11)
	YR::Display::Prepare_Game_Dialog_Window();
#endif
	auto templ = static_cast<LPCDLGTEMPLATE>(Fetch_Resource(MAKEINTRESOURCE(resource), RT_DIALOG));
#else
HWND __fastcall UI::BeginDialog(int resource, DLGPROC proc, int param)
{
	LPCDLGTEMPLATE templ = (LPCDLGTEMPLATE)Fetch_Resource((LPCSTR)(int)MAKEINTRESOURCE(resource), RT_DIALOG);
#endif
	if (templ == NULL) {
		return NULL;
	}

	int index = g_DialogCount;
	g_Dialogs[index].handle = NULL;
	g_Dialogs[index].id = 0;
	g_DialogCount++;

	struct {
		unsigned short id;
		int param;
	} init;
	init.id = (unsigned short)resource;
	init.param = param;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	HWND dialog = context
		? DialogData::Create_With_Context(ProgramInstance, templ, MainWindow, proc, reinterpret_cast<LPARAM>(&init), context)
		: CreateDialogIndirectParam(ProgramInstance, templ, MainWindow, proc, reinterpret_cast<LPARAM>(&init));
#else
	HWND dialog = CreateDialogIndirectParam(ProgramInstance, templ, MainWindow, proc, (LPARAM)&init);
#endif
	if (dialog == NULL) {
		g_DialogCount--;
		return NULL;
	}

	g_Dialogs[index].handle = dialog;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	g_Dialogs[index].id = init.id;
#else
	g_Dialogs[index].id = (int)MAKEINTRESOURCE(resource);
#endif

	Add_Modeless_Dialog(dialog);

	g_TopWindow = dialog;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	g_TopWindowID = init.id;
#else
	g_TopWindowID = (int)MAKEINTRESOURCE(resource);
#endif
	return dialog;
}

// FUNCTION: GAMEMD 0x00622720
void __fastcall UI::EndDialog(HWND window)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Loading a game can activate the scenario before its dialog is torn down.
	const DialogPaintBudget::Scope paintBudget(ScenarioActive &&
		(Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH));
#endif
	Keyboard->Clear();
	FUN_00608070(window);
	DestroyWindow(window);

	for (int index = 0; index < g_DialogCount; index++) {
		if (g_Dialogs[index].handle == window) {
			memmove(&g_Dialogs[index], &g_Dialogs[index + 1], sizeof(WSDialogStruct) * (g_DialogCount - (index + 1)));

			g_Dialogs[g_DialogCount - 1].handle = NULL;
			g_Dialogs[g_DialogCount - 1].id = 0;

			--g_DialogCount;

			if (g_DialogCount > 0) {
				g_TopWindow = g_Dialogs[g_DialogCount - 1].handle;
				g_TopWindowID = g_Dialogs[g_DialogCount - 1].id;

				SetForegroundWindow(g_TopWindow);
				SetFocus(g_TopWindow);
			} else {
				g_TopWindow = NULL;
				g_TopWindowID = 0;

				SetForegroundWindow(MainWindow);
				SetFocus(MainWindow);
			}
			break;
		}
	}
}

// FUNCTION: GAMEMD 0x00622800
void OwnerDraw::Display_Dialog(HWND window)
{
	ShowWindow(window, SW_SHOWNORMAL);
	SetForegroundWindow(window);
#if defined(YR_X64_DX11)
	RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
#endif
	Keyboard->Clear();
}

namespace OwnerDraw {
BOOL CALLBACK SetUserData2(HWND window, LPARAM lparam);
BOOL CALLBACK InitializeCtrl(HWND window, LPARAM lparam);
}
BOOL CALLBACK FUN_0060F320(HWND edit, LPARAM lparam);
void __fastcall FUN_0060CF00(HWND dialog);
void __fastcall Resize_Dialogs(HWND window);
void __fastcall Center_Window_Within_Window(HWND window);
extern int DAT_007F5BE0;

extern int DAT_007F5BEC;
namespace UI { void __fastcall RegisterWindow(HWND window, int type); }

// FUNCTION: GAMEMD 0x00622820
// UI::RegisterWindow
void __fastcall UI::RegisterWindow(HWND window, int type)
{
	OwnerDraw::PrepareDialogChildControls(window, 0);
	Resize_Dialogs(window);
	FUN_0060D2C0(window, type);
	if (!Session.FUN_0069BBE0()) {
		FUN_0060CF00(window);
	}
	FUN_0060CAF0(window);
	FUN_0060C930(window);
	FUN_0060CCC0(window);
	FUN_0060CDB0(window);
	FUN_0060AF40(window);
	if (OwnerDraw::TrySetDialogLayoutBand1(window)) {
		int layout[2] = { DAT_007F5BE0, DAT_007F5BEC };
		OwnerDraw::UpdateControlPosition(window, (LPARAM)layout);
	} else {
		OwnerDraw::TrySetDialogLayoutBand2(window);
	}
	FUN_0060A5A0(window);
	FUN_0060AA50(window);
	Center_Window_Within_Window(window);
}


namespace UI { int __fastcall StandardWndProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam); }

// FUNCTION: GAMEMD 0x00622B50
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
int __fastcall UI::StandardWndProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	return static_cast<int>(StandardDialogProc(window, message, wparam, lparam));
}

INT_PTR __fastcall UI::StandardDialogProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#else
int __fastcall UI::StandardWndProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#endif
{
	switch (message) {
		case WM_DESTROY:
			Remove_Modeless_Dialog(window);
			--_dialog_count;
			SetFocus(MainWindow);
			return 0;

		case WM_DRAWITEM:
			OwnerDraw::Draw_Item((LPDRAWITEMSTRUCT)lparam);
			return 1;

		case WM_PAINT: {
			OwnerDraw::WinData *data = Get_Data(window);
			if (data != NULL) {
				if (data->skipDraw) {
					ValidateRect(window, NULL);
					return 1;
				}
				OwnerDraw::Paint(window);
				FUN_00607FD0(window);
				ValidateRect(window, NULL);
			}
			return 0;
		}

		case WM_ERASEBKGND:
			return 1;

		case WM_INITDIALOG:
			++_dialog_count;
			if (lparam != 0) {
				UI::RegisterWindow(window, *(unsigned short *)lparam);
			} else {
				UI::RegisterWindow(window, 0);
			}
			SetFocus(window);
			return 0;

		case WM_CTLCOLORMSGBOX:
		case WM_CTLCOLOREDIT:
		case WM_CTLCOLORLISTBOX:
		case WM_CTLCOLORBTN:
		case WM_CTLCOLORDLG:
		case WM_CTLCOLORSCROLLBAR:
		case WM_CTLCOLORSTATIC:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			return reinterpret_cast<INT_PTR>(GetStockObject(BLACK_BRUSH));
#else
			return (int)GetStockObject(BLACK_BRUSH);
#endif

		case WM_NCHITTEST: {
			HWND tip = GetDlgItem(window, 0x695);
			if (tip != NULL) {
				int x = LOWORD(lparam);
				int y = HIWORD(lparam);
				RECT rect;
				GetWindowRect(window, &rect);
				POINT pt;
				pt.x = x - rect.left;
				pt.y = y - rect.top;
				WideWstring text;
				HWND child = ChildWindowFromPointEx(window, pt, CWP_SKIPINVISIBLE);
				if (child != NULL) {
					text = FUN_00603FC0(window, child, x, y);
					if (!wcscmp(text.get(), DAT_00887734)) {
						text = FUN_00603F60(window, child);
						if (!wcscmp(text.get(), DAT_00887734)) {
							text = FUN_00604060(window, child);
						}
					}
				}
				SendMessage(tip, 0x4b2, 0, (LPARAM)text.text());
			}
			return 0;
		}

		case 0x497:
			SendMessage(window, 0x4a9, (WPARAM)window, 1);
			return 0;

		case 0x4ec:
			FUN_0060AAA0(window);
			return 0;
	}
	return 0;
}

namespace UI { bool Updated(void); }

// FUNCTION: GAMEMD 0x00623120
// UI::Updated
bool UI::Updated(void)
{
	Windows_Message_Handler();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExit::Quick_Exit_Requested()) return true;
#endif
	if (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH || Session.NetOpen || Session.Suspended) {
		Call_Back();
		return false;
	}
	if (!Main_Loop_Flag() && Main_Loop()) {
		return true;
	}
	return false;
}

// FUNCTION: GAMEMD 0x00623170
int OwnerDraw::Move_Dialog(HWND window, int x, int y)
{
	int xpos;
	int ypos;

	RECT rect1;
	rect1.left = 0;
	rect1.top = 0;
	rect1.right = VideoModeWidth;
	rect1.bottom = VideoModeHeight;

	ClientToScreen(MainWindow, (LPPOINT)&rect1);
	ClientToScreen(MainWindow, (LPPOINT)&rect1.right);

	RECT rect2;
	GetWindowRect(window, &rect2);

	rect2.right -= rect2.left;
	rect2.bottom -= rect2.top;

	if (x == -1) {
		xpos = rect2.left - rect1.left;
	} else {
		xpos = x;
	}
	rect2.left = xpos;

	if (y == -1) {
		ypos = rect2.top - rect1.top;
	} else {
		ypos = y;
	}
	rect2.top = ypos;

	return(MoveWindow(window, rect2.left, rect2.top, rect2.right, rect2.bottom, FALSE));
}

namespace UI { int __fastcall StandardWndProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam); }

// FUNCTION: GAMEMD 0x00623230
HWND OwnerDraw::Custom_Message_Box(wchar_t const * btn1txt, wchar_t const * btn2txt, bool * cancelled)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	HWND dlg = UI::BeginDialogWithContext(0xF0, Custom_Message_Box_Proc, 0, cancelled);
	if (dlg != nullptr) {
#else
	HWND dlg = UI::BeginDialog(0xF0, (DLGPROC)Custom_Message_Box_Proc, 0);
	if (dlg != NULL) {
		SetWindowLong(dlg, 8, (LONG)cancelled);
#endif
		HWND label = GetDlgItem(dlg, 0x5B0);
		SendMessage(label, WM_USER + 178, 0, (LPARAM)btn1txt);
		if (btn2txt) {
			HWND handle = GetDlgItem(dlg, 0x5C0);
			SendMessage(handle, WM_USER + 178, 0, (LPARAM)btn2txt);
			EnableWindow(handle, TRUE);
			ShowWindow(handle, SW_SHOW);
		}
	}
	return dlg;
}

// FUNCTION: GAMEMD 0x006232B0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK Custom_Message_Box_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#else
LRESULT CALLBACK Custom_Message_Box_Proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	bool * cancelled = DialogData::Context<bool>(window);
	if (cancelled && DialogData::Handle_Close_Command(window, message, wparam, 0x5C0)) return TRUE;
	LRESULT res = UI::StandardDialogProc(window, message, wparam, lparam);
#else
	LRESULT res = UI::StandardWndProc(window, message, wparam, lparam);
#endif
	if (res == 0) {
		if (message == WM_COMMAND && wparam == 0x5C0) {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
			bool * cancelled = (bool *)GetWindowLong(window, 8);
#endif
			if (cancelled) {
				Keyboard->Put(KN_ESC);
				*cancelled = true;
			}
		}
		return 0;
	}
	return res;
}

// FUNCTION: GAMEMD 0x00623310
void OwnerDraw::Set_Custom_Message_Box_Text(HWND window, wchar_t const * text)
{
	HWND label = GetDlgItem(window, 0x5B0);
	SendMessage(label, WM_USER + 178, 0, (LPARAM)text);
	UpdateWindow(window);
}

// FUNCTION: GAMEMD 0x00623340
OwnerDraw::WinData::WinData(void)
{
	memset(this, 0, sizeof(*this));
	ControlType = 0xb;
	Font = BitFont::Instance;
	editText = new WideWstring();
	caretIndex = 0;
	StaticLoopMovie = 0;
	StaticSoundIndex = -1;
}

// FUNCTION: GAMEMD 0x006233A0
// OwnerDraw::WinData::~WinData

// FUNCTION: GAMEMD 0x00623420
OwnerDraw::WinNode * OwnerDraw::WinData::Add_Node(int length)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const size_t text_bytes = (static_cast<size_t>(length) + 1) * sizeof(wchar_t);
	WinNode * node = static_cast<WinNode *>(operator new(sizeof(WinNode) + text_bytes));
#else
	WinNode * node = (WinNode *)operator new(length * 2 + 0x12);
#endif
	if (node != NULL) {
		node->text = (wchar_t *)(node + 1);
		node->next = nodes;
		node->id = 0;
		nodes = node;
	}
	return node;
}

// FUNCTION: GAMEMD 0x00623460
void OwnerDraw::WinData::Remove_Node(WinNode * node)
{
	WinNode * prev = NULL;
	WinNode * cur = nodes;
	while (cur != NULL) {
		if (node == cur) {
			break;
		}
		prev = cur;
		cur = cur->next;
	}
	if (cur != NULL) {
		if (prev != NULL) {
			WinNode * next = cur->next;
			prev->next = next;
		} else {
			WinNode * next = cur->next;
			nodes = next;
		}
		delete cur;
	}
}

// FUNCTION: GAMEMD 0x006234B0
void OwnerDraw::WinData::Copy_Nodes(WinNode const * source)
{
	while (nodes != NULL) {
		Remove_Node(nodes);
	}
	while (source != NULL) {
		WinNode * node = Add_Node(wcslen(source->text));
		node->data = source->data;
		node->id = source->id;
		wcscpy(node->text, source->text);
		source = source->next;
	}
}

// FUNCTION: GAMEMD 0x00623560
void OwnerDraw::WinData::Set_Text(wchar_t const * str)
{
	if (text != NULL) {
		operator delete(text);
		text = NULL;
	}
	if (str != NULL && *str != 0) {
		text = (wchar_t *)operator new(wcslen(str) * 2 + 2);
		wcscpy(text, str);
	}
}

// FUNCTION: GAMEMD 0x006235B0
void OwnerDraw::WinData::Set_Text(char const * str)
{
	if (text != NULL) {
		operator delete(text);
		text = NULL;
	}
	if (str != NULL && *str != 0) {
		text = new wchar_t[strlen(str) + 1];
		swprintf(text, L"%hs", str);
	}
}

// FUNCTION: GAMEMD 0x00623610
OwnerDraw::WinData & OwnerDraw::WinData::operator=(WinData const & that)
{
	WinNode * old_nodes = nodes;
	wchar_t * old_text = text;
	WideWstring * old_edit = editText;
	if (this == &that) {
		return *this;
	}
	memcpy(this, &that, sizeof(*this));
	text = old_text;
	editText = old_edit;
	nodes = old_nodes;
	Set_Text(that.text);
	Copy_Nodes(that.nodes);
	return *this;
}

// FUNCTION: GAMEMD 0x00623730
OwnerDraw::WinData::WinData(WinData const & that)
{
	WinNode * old_nodes = nodes;
	wchar_t * old_text = text;
	WideWstring * old_edit = editText;
	memcpy(this, &that, sizeof(*this));
	editText = old_edit;
	text = old_text;
	nodes = old_nodes;
	Set_Text(that.text);
	Copy_Nodes(that.nodes);
}

// FUNCTION: GAMEMD 0x00623840
int __fastcall FUN_00623840(HWND list)
{
	int count = SendMessage(list, 0x146, 0, 0);
	while (count--) {
		SendMessage(list, 0x144, count, 0);
	}
	return 0;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK FUN_00623DA0(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
#else
int CALLBACK FUN_00623DA0(HWND window, UINT message, WPARAM wparam, LPARAM lparam);
#endif
namespace UI { int __fastcall StandardWndProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam); }

namespace OwnerDraw {
extern wchar_t IMECompositionString[];
extern int IMECompositionStringLength;
extern int IMECompositionCursorPos;
extern int IMEComposing;
}
extern int DAT_00AC48C8;

template<class T>
inline T Edit_Text_Maximum(T a, T b)
{
	return a < b ? b : a;
}

#if defined(YR_X64_DX11)
static YR::Display::MenuComposition Read_Menu_Composition(bool focused)
{
	if (!focused) return {};
	OwnerDraw::UpdateIMECompositionString();
	return {OwnerDraw::IMECompositionString, OwnerDraw::IMECompositionStringLength,
		OwnerDraw::IMECompositionCursorPos, OwnerDraw::IMEComposing};
}

static void Paint_Menu_Edit(HWND window, OwnerDraw::WinData &data, bool combo, Rect area,
	wchar_t *text, int cursor, bool password)
{
	const auto composition = Read_Menu_Composition(data.hasFocus != 0);
	const int blink = DAT_00AC48C8;
	const int scroll = data.scrollStart;
	auto draw = [&]() {
		Rect copy = area;
		DAT_00AC48C8 = blink;
		data.scrollStart = scroll;
		YR::Display::Draw_Menu_Edit_Run(AlternateSurface, &copy, text, cursor, data.Font,
			OD_CONTROL_COLOR(Edit, OwnerDraw::PrimaryTextColor), &data.scrollStart, data.hasFocus, password, 0, 0, composition);
	};
	if (!Try_Menu_Paint(window, Menu_Paint_Dialog(combo ? GetParent(window) : window), AlternateSurface,
		[&](YR::Display::MenuPaint &) { draw(); })) draw();
}

void __fastcall FUN_00623880(Surface *surface, Rect *rect, wchar_t *text, int caret, BitFont *font,
	unsigned color, int *scroll, int ime, int password, int frame, int unknown9)
{
	YR::Display::Draw_Menu_Edit_Run(surface, rect, text, caret, font, color, scroll, ime, password,
		frame, unknown9, Read_Menu_Composition(ime != 0));
}

void YR::Display::Draw_Menu_Edit_Run(Surface *surface, Rect *rect, wchar_t *text, int caret,
	BitFont *font, unsigned color, int *scroll, int ime, int password, int frame, int unknown9,
	MenuComposition composition)
#else
// FUNCTION: GAMEMD 0x00623880
void __fastcall FUN_00623880(
	Surface *surface, Rect *rect, wchar_t *text, int caret,
	BitFont *font, unsigned int color, int *scroll, int ime,
	int password, int frame, int unknown9)
#endif
{
	wchar_t buffer[0x800];
	int caret_x = -1;
	int composition_length = 0;
	int composing = 0;
	if (text == 0) {
		text = L"";
	}
	int text_length = wcslen(text);
	if (caret < 0 || caret > text_length) {
		caret = 0;
	}
#if defined(YR_X64_DX11)
	caret = (std::min)(caret, 0x7ff);
	composition_length = (std::min)(composition.length, 0x7ff - caret);
	composing = composition.composing;
#else
	if (ime) {
		OwnerDraw::UpdateIMECompositionString();
		composition_length = OwnerDraw::IMECompositionStringLength;
		composing = OwnerDraw::IMEComposing;
	}
#endif
	buffer[0] = 0;
	wcsncpy(buffer, text, 0x800);
	if (composition_length) {
#if defined(YR_X64_DX11)
		wcsncpy(&buffer[caret], composition.text,
#else
		wcsncpy(&buffer[caret], OwnerDraw::IMECompositionString,
#endif
				0x800 - caret);
		wcsncpy(&buffer[composition_length + caret], &text[caret],
				0x800 - composition_length - caret);
	}
	buffer[0x7FF] = 0;
	int length = wcslen(buffer);
	if (password && length > 0) {
		wchar_t *p = buffer;
		for (int i = length; i != 0; i--) {
			*p++ = '*';
		}
	}
	int cursor;
	if (composing || composition_length) {
#if defined(YR_X64_DX11)
		cursor = (std::min)(composition.cursor, composition_length) + caret;
#else
		cursor = OwnerDraw::IMECompositionCursorPos + caret;
#endif
	} else {
		cursor = caret;
	}
	if (cursor < *scroll + 5) {
		if (cursor >= 5) {
			*scroll = cursor - 5;
		} else {
			*scroll = 0;
		}
	}
	while (*scroll < length) {
		if (font->Chars_In_Width(&buffer[*scroll],
							  rect->Width - 5, 0, 0) >= cursor - *scroll) {
			break;
		}
		(*scroll)++;
	}
	int before = caret - *scroll;
	int lead = Edit_Text_Maximum(before, 0);
	int composed = composition_length;
	if (before < 0) {
		before += composition_length;
		composed = Edit_Text_Maximum(before, 0);
	}
	int after = length - composition_length - caret;
	if (before < 0) {
		after += before;
	}
	if (after < 0) {
		after = 0;
	}
	text = &buffer[*scroll];
	if (frame) {
		Rect area(rect->X - 1, rect->Y - 1,
				  font->String_Pixel_Width(text, 0) + 5, rect->Height + 2);
		surface->Fill_Rect(area, 0);
	}
	if (lead) {
		int width = OwnerDraw::PrintTextFixedLength(
			color, font, *rect, text, lead, 0, 0, surface, unknown9);
		rect->X += width;
		rect->Width -= width;
		if (rect->Width < 0) {
			rect->Width = 0;
		}
		text += lead;
	}
	if (composed) {
		cursor -= *scroll + lead;
		int rest;
		if (cursor < 0 || cursor > composed) {
			rest = -1;
		} else {
			rest = composed - cursor;
			composed -= rest;
		}
		if (composed > 0) {
			int width = OwnerDraw::PrintTextFixedLength(
				OwnerDraw::ImeCompositionTextColor, font, *rect,
				text, composed, 0, 0, surface, unknown9);
			rect->X += width;
			rect->Width -= width;
			if (rect->Width < 0) {
				rect->Width = 0;
			}
			text += composed;
		}
		if (rest >= 0) {
			caret_x = rect->X;
			if (rest) {
				int width = OwnerDraw::PrintTextFixedLength(
					OwnerDraw::ImeCompositionTextColor, font, *rect,
					text, rest, 0, 0, surface, unknown9);
				rect->X += width;
				rect->Width -= width;
				if (rect->Width < 0) {
					rect->Width = 0;
				}
				text += rest;
			}
		}
	} else {
		caret_x = rect->X;
	}
	if (after) {
		int width = OwnerDraw::PrintTextFixedLength(
			color, font, *rect, text, after, 0, 0, surface, unknown9);
		rect->X += width;
		rect->Width -= width;
		if (rect->Width < 0) {
			rect->Width = 0;
		}
	}
	if (ime && caret_x > 0 && !DAT_00AC48C8) {
#if defined(YR_X64_DX11)
		if (auto* capture = YR::Display::MenuCapture::current; capture && capture->surface == surface) {
			capture->paint.Fill({caret_x, rect->Y, caret_x + 2, rect->Y + rect->Height - 1},
				OD_Blend_Color(0, OwnerDraw::CaretColor, 0xff));
			DAT_00AC48C8 = 0;
			return;
		}
#endif
		ODDrawEdgeGlow(
			*surface, Point2D(caret_x, rect->Y),
			Point2D(caret_x, rect->Y + rect->Height - 2),
			OwnerDraw::CaretColor, 0xFF);
		ODDrawEdgeGlow(
			*surface, Point2D(caret_x + 1, rect->Y),
			Point2D(caret_x + 1, rect->Y + rect->Height - 2),
			OwnerDraw::CaretColor, 0xFF);
	}
	DAT_00AC48C8 = 0;
}

// FUNCTION: GAMEMD 0x00623CD0
bool __fastcall FUN_00623CD0(wchar_t const * text)
{
	int result = -1;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	HWND dialog = UI::BeginDialogWithContext(0x10d, FUN_00623DA0, 0, &result);
#else
	HWND dialog = UI::BeginDialog(0x10d, (DLGPROC)FUN_00623DA0, 0);
#endif
	if (dialog != NULL) {
		HWND item = GetDlgItem(dialog, 0x5b0);
		SendMessage(item, 0x4b2, 0, (LPARAM)text);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		SetWindowLong(dialog, 8, (LONG)&result);
#endif
		ShowWindow(dialog, 1);
		SetForegroundWindow(dialog);
		Keyboard->Clear();
		while (result < 0) {
			Windows_Message_Handler();
			if (Session.Type != GAME_NORMAL && Session.Type != GAME_SKIRMISH && !Session.NetOpen && !Session.Suspended) {
				if (!Main_Loop_Flag() && Main_Loop()) {
					break;
				}
			}
		}
		UI::EndDialog(dialog);
	}
	return result == 0x5c1;
}

// FUNCTION: GAMEMD 0x00623DA0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
INT_PTR CALLBACK FUN_00623DA0(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	if (DialogData::Handle_Close_Command(window, message, wparam, 0x5c0)) return TRUE;
	INT_PTR handled = UI::StandardDialogProc(window, message, wparam, lparam);
#else
int CALLBACK FUN_00623DA0(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	int handled = UI::StandardWndProc(window, message, wparam, lparam);
#endif
	if (handled) {
		return handled;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int *result = DialogData::Context<int>(window);
	if (message == WM_COMMAND && result) {
#else
	int *result = (int *)GetWindowLong(window, 8);
	if (message == WM_COMMAND) {
#endif
		int id = wparam & 0xffff;
		if (id >= 0x5c0 && id <= 0x5c1) {
			*result = id;
		}
	}
	return 0;
}

// FUNCTION: GAMEMD 0x00623E00
int __fastcall FUN_00623E00(HWND list)
{
	int count = SendMessage(list, 0x18b, 0, 0);
	while (count--) {
		SendMessage(list, 0x182, count, 0);
	}
	return 0;
}

// FUNCTION: GAMEMD 0x00623E40
int __fastcall FUN_00623E40(HWND edit, Wstring * out)
{
	int length = SendMessage(edit, 0xe, 0, 0);
	if (length <= 0) {
		out->clear();
		return 0;
	}
	char * buffer = new char[length + 2];
	int result = SendMessage(edit, 0x4b5, length + 1, (LPARAM)buffer);
	*out = buffer;
	delete[] buffer;
	return result;
}

// FUNCTION: GAMEMD 0x00623EA0
int __fastcall FUN_00623EA0(HWND edit, WideWstring * out)
{
	int length = SendMessage(edit, 0xe, 0, 0);
	if (length <= 0) {
		out->clear();
		return 0;
	}
	wchar_t * buffer = new wchar_t[length + 2];
	int result = SendMessage(edit, 0x4b3, length + 1, (LPARAM)buffer);
	*out = buffer;
	delete[] buffer;
	return result;
}

// FUNCTION: GAMEMD 0x00623F00
int __fastcall FUN_00623F00(HWND list, int index, Wstring * out)
{
	int length = SendMessage(list, 0x18a, index, 0);
	if (length <= 0) {
		out->clear();
	}
	char * buffer = new char[length + 2];
	int result = SendMessage(list, 0x4b7, index, (LPARAM)buffer);
	*out = buffer;
	delete[] buffer;
	return result;
}

// FUNCTION: GAMEMD 0x00623F60
int __fastcall FUN_00623F60(HWND list, int index, WideWstring * out)
{
	int length = SendMessage(list, 0x18a, index, 0);
	if (length <= 0) {
		out->clear();
	}
	wchar_t * buffer = new wchar_t[length + 2];
	int result = SendMessage(list, 0x4b6, index, (LPARAM)buffer);
	*out = buffer;
	delete[] buffer;
	return result;
}

// FUNCTION: GAMEMD 0x00623FC0
int __fastcall FUN_00623FC0(HWND combo, int index, Wstring * out)
{
	int length = SendMessage(combo, 0x149, index, 0);
	if (length <= 0) {
		out->clear();
	}
	char * buffer = new char[length + 2];
	int result = SendMessage(combo, 0x4bd, index, (LPARAM)buffer);
	*out = buffer;
	delete[] buffer;
	return result;
}

// FUNCTION: GAMEMD 0x00624020
int __fastcall FUN_00624020(HWND combo, int index, WideWstring * out)
{
	int length = SendMessage(combo, 0x149, index, 0);
	if (length <= 0) {
		out->clear();
	}
	wchar_t * buffer = new wchar_t[length + 2];
	int result = SendMessage(combo, 0x4c3, index, (LPARAM)buffer);
	*out = buffer;
	delete[] buffer;
	return result;
}

// FUNCTION: GAMEMD 0x00624080
OwnerDraw::DialogControl::DialogControl(void)
{
}

// FUNCTION: GAMEMD 0x00624090
OwnerDraw::DialogControl::~DialogControl(void)
{
}

// FUNCTION: GAMEMD 0x006240A0
void CALLBACK FUN_006240A0(HWND dialog, int unused)
{
	OwnerDraw::WinData *data = Get_Data(dialog);
	if (data != NULL) {
		data->Unknown_0D4 = 1;
	}
}

// FUNCTION: GAMEMD 0x00624110
OwnerDraw::SimpleDialogControl::SimpleDialogControl(void)
	: Field4(0), Field8(false)
{
}

// FUNCTION: GAMEMD 0x00624130
OwnerDraw::SimpleDialogControl::~SimpleDialogControl(void)
{
}

// FUNCTION: GAMEMD 0x00624140
void OwnerDraw::SimpleDialogControl::F1(HWND window, int value)
{
	Field4 = value;
	OwnerDraw::WinData *data = Get_Data(window);
	if (data != NULL) {
		data->Unknown_0D4 = 1;
	}
	Field8 = true;
}

// FUNCTION: GAMEMD 0x006241C0
bool OwnerDraw::SimpleDialogControl::F2(void)
{
	return Field8;
}

// FUNCTION: GAMEMD 0x006241D0
int OwnerDraw::SimpleDialogControl::F3(void)
{
	return Field4;
}

// FUNCTION: GAMEMD 0x006241E0
bool OwnerDraw::SimpleDialogControl::F4(void)
{
	return false;
}

void __fastcall Title_Screen_Restore(bool force);

// FUNCTION: GAMEMD 0x006241F0
int __fastcall Run_Dialog_Control(int resource, DLGPROC proc, OwnerDraw::DialogControl *control)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	HWND dialog = UI::BeginDialogWithContext(resource, proc, 0, control);
#else
	HWND dialog = UI::BeginDialog(resource, proc, (int)control);
#endif
	if (dialog == NULL) {
		control->F1(NULL, 0);
		return 0;
	}
#if defined(YR_X64_DX11)
	OwnerDraw::Display_Dialog(dialog);
#else
	ShowWindow(dialog, SW_SHOWNORMAL);
	SetForegroundWindow(dialog);
	Keyboard->Clear();
#endif
	while (!control->F2() && !control->F4()) {
		Windows_Message_Handler();
		if (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH || Session.NetOpen || Session.Suspended) {
			Call_Back();
		} else if (!Main_Loop_Flag() && Main_Loop()) {
			break;
		}
		Title_Screen_Restore(false);
	}
	UI::EndDialog(dialog);
	return control->F3();
}

// FUNCTION: GAMEMD 0x006242B0
bool __fastcall FUN_006242B0(HWND control)
{
	HWND key = control;
	char name[128];
	GetClassName(control, name, 128);
	if (strcmp(name, "Edit") == 0) {
		return true;
	}
	if (strcmp(name, "NewEdit") == 0) {
		return true;
	}
	if (strcmp(name, "ListBox") == 0) {
		OwnerDraw::WinData *data = NULL;
		if (OwnerDraw::Dialogs.getPointer(key, &data)) {
			return data->ControlType == 1;
		}
	}
	if (strcmp(name, "ComboBox") == 0) {
		return (GetWindowLong(key, GWL_STYLE) & 3) != 3;
	}
	return false;
}

// SYNTHETIC: GAMEMD 0x00624480
// ??_GWideWstring@@QAEPAXI@Z

// SYNTHETIC: GAMEMD 0x006244A0
// ??_GDialogControl@OwnerDraw@@UAEPAXI@Z

// SYNTHETIC: GAMEMD 0x006244C0
// ??_GSimpleDialogControl@OwnerDraw@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x00624530
// ?add@?$Dictionary@PAUHWND__@@UWinData@OwnerDraw@@@@QAEDAAPAUHWND__@@AAUWinData@OwnerDraw@@@Z

// TEMPLATE: GAMEMD 0x00624760
// ?getPointer@?$Dictionary@PAUHWND__@@UWinData@OwnerDraw@@@@QAEDAAPAUHWND__@@PAPAUWinData@OwnerDraw@@@Z

// FUNCTION: GAMEMD 0x006247D0
// ??0CellData@OwnerDraw@@QAE@ABU01@@Z

// TEMPLATE: GAMEMD 0x00624810
// ?growVector@?$ArrayList@UCellData@OwnerDraw@@@@AAEDXZ

// TEMPLATE: GAMEMD 0x00624930
// ?getPointer@?$Dictionary@PAUHWND__@@P6GJPAU1@IIJ@Z@@QAEDAAPAUHWND__@@PAPAP6GJPAU2@IIJ@Z@Z

// TEMPLATE: GAMEMD 0x006249A0
// ?remove@?$Dictionary@PAUHWND__@@P6GJPAU1@IIJ@Z@@QAEDAAPAUHWND__@@AAP6GJPAU2@IIJ@Z@Z

// TEMPLATE: GAMEMD 0x00624BE0
// ?expand@?$Dictionary@PAUHWND__@@P6GJPAU1@IIJ@Z@@AAEXXZ

// TEMPLATE: GAMEMD 0x00624C80
// ?keyHash@?$Dictionary@PAUHWND__@@P6GJPAU1@IIJ@Z@@AAEIAAPAUHWND__@@@Z

// TEMPLATE: GAMEMD 0x00624CA0
// ?remove@?$Dictionary@PAUHWND__@@UWinData@OwnerDraw@@@@QAEDAAPAUHWND__@@AAUWinData@OwnerDraw@@@Z

// TEMPLATE: GAMEMD 0x00624FC0
// ?expand@?$Dictionary@PAUHWND__@@UWinData@OwnerDraw@@@@AAEXXZ

// TEMPLATE: GAMEMD 0x00625070
// ?keyHash@?$Dictionary@PAUHWND__@@UWinData@OwnerDraw@@@@AAEIAAPAUHWND__@@@Z

// TEMPLATE: GAMEMD 0x00625090
// ?remove@?$Dictionary@UCtrlMsgData@OwnerDraw@@_N@@QAEDAAUCtrlMsgData@OwnerDraw@@AA_N@Z

// TEMPLATE: GAMEMD 0x006252F0
// ?expand@?$Dictionary@UCtrlMsgData@OwnerDraw@@_N@@AAEXXZ

// TEMPLATE: GAMEMD 0x00625390
// ?keyHash@?$Dictionary@UCtrlMsgData@OwnerDraw@@_N@@AAEIAAUCtrlMsgData@OwnerDraw@@@Z

// TEMPLATE: GAMEMD 0x006253B0
// ?growVector@?$ArrayList@H@@AAEDXZ

// TEMPLATE: GAMEMD 0x00625440
// ?shrinkVector@?$ArrayList@H@@AAEDXZ

// FUNCTION: GAMEMD 0x006255F0
OwnerDraw::ColumnData::ColumnData(ColumnData & that)
	: xPos(that.xPos), width(that.width), cells(that.cells)
{
}

// TEMPLATE: GAMEMD 0x00625780
// ?shrink@?$Dictionary@PAUHWND__@@P6GJPAU1@IIJ@Z@@AAEXXZ

// TEMPLATE: GAMEMD 0x00625830
// ?shrink@?$Dictionary@PAUHWND__@@UWinData@OwnerDraw@@@@AAEXXZ

// TEMPLATE: GAMEMD 0x006258E0
// ?shrink@?$Dictionary@UCtrlMsgData@OwnerDraw@@_N@@AAEXXZ

// TEMPLATE: GAMEMD 0x00625990
// ?growVector@?$ArrayList@PAUHWND__@@@@AAEDXZ

// SYNTHETIC: GAMEMD 0x00625560
// ??_G?$DNode@PAUHWND__@@UWinData@OwnerDraw@@@@QAEPAXI@Z
template class DNode<HWND, OwnerDraw::WinData>;

HWND DAT_00AC48D0;
namespace OwnerDraw {
	extern HWND ComboDropActiveParentHwnd;
	extern HWND ComboDropActiveDropHwnd;
#if defined(YR_X64_DX11)
	// The in-game popup is a sibling of the combo, not the hidden Win32
	// list. Expose it only to the corresponding control during its lifetime.
	HWND Active_Combo_Popup(HWND combo) noexcept
	{
		return combo && combo == DAT_00AC48D0 ? ComboDropActiveDropHwnd : nullptr;
	}
#endif
}
void __fastcall FUN_0072A9E0(Rect *rect, int amount);

inline int Get_Item_Text(HWND window, int index, wchar_t * buffer, int size)
{
	WNDPROC proc = NULL;
	OwnerDraw::DialogProcs.getValue(window, proc);
	buffer[0] = 0;
	OwnerDraw::WinNode * item = (OwnerDraw::WinNode *)CallWindowProc(proc, window, LB_GETITEMDATA, index, 0);
	if (item == (OwnerDraw::WinNode *)LB_ERR || item == NULL) {
		item = (OwnerDraw::WinNode *)CallWindowProc(proc, window, CB_GETITEMDATA, index, 0);
	}
	if (item != (OwnerDraw::WinNode *)LB_ERR && item != NULL) {
		wcsncpy(buffer, item->text, size);
		buffer[size - 1] = 0;
		return(wcslen(buffer));
	}
	return(0);
}

static inline void Stop_Static_Movie(OwnerDraw::WinData *data, HWND window)
{
	if (data->StaticMovieHandle != NULL) {
		delete data->StaticMovieHandle;
		data->StaticMovieHandle = NULL;
	}
	KillTimer(window, 101);
	if (data->StaticMovieAuxHandle != NULL) {
		delete data->StaticMovieAuxHandle;
		data->StaticMovieAuxHandle = NULL;
	}
}

static inline void Play_Static_Movie(OwnerDraw::WinData *data, HWND window, char const *movieName)
{
	Stop_Static_Movie(data, window);
	RECT drect;
	Get_Display_Rect(window, &drect);
	data->StaticMovieHandle = OwnerDraw_InitMovieHandle(movieName, AlternateSurface, NULL);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	char trace[224];
	snprintf(trace, sizeof(trace), "Menu movie %.180s", movieName);
	Trace_Startup(trace, data->StaticMovieHandle ? S_OK : E_FAIL);
#endif
	if (data->StaticMovieHandle != NULL) {
		data->StaticMovieHandle->SetPosition(drect.left, drect.top);
		MovieHandle *movie = data->StaticMovieHandle;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		SetWindowPos(window, nullptr, 0, 0, movie->Width, movie->Height,
			SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
		if (dynamic_cast<BinkMovieHandle *>(movie) && movie->AdvanceFrame()) {
			InvalidateRect(window, nullptr, FALSE);
		}
#else
		MoveWindow(window, drect.left, drect.top, movie->Width, movie->Height, FALSE);
#endif
		SetTimer(window, 101, 34, NULL);
	} else {
		KillTimer(window, 101);
		if (data->StaticMovieAuxHandle != NULL) {
			delete data->StaticMovieAuxHandle;
			data->StaticMovieAuxHandle = NULL;
		}
	}
}

// FUNCTION: GAMEMD 0x0060D540
LRESULT CALLBACK OwnerDraw::ComboDropWindowHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (message == WM_CANCELMODE || message == WM_CAPTURECHANGED) {
		const auto* drop = Find_Data(window);
		const auto* owner = Find_Data(DAT_00AC48D0);
		const HWND capture = reinterpret_cast<HWND>(lparam);
		if (owner && owner->ComboBox.dropdown == window && (message == WM_CANCELMODE
			|| (capture != window && (!drop || !capture || capture != drop->attachedWindow)))) {
			SendMessage(DAT_00AC48D0, CB_SHOWDROPDOWN, FALSE, 0);
		}
		return 0;
	}
	if (message == WM_CREATE) {
		const auto* create = reinterpret_cast<const CREATESTRUCTA*>(lparam);
		DAT_00AC48D0 = static_cast<HWND>(create->lpCreateParams);
	}
#endif
#if defined(YR_X64_DX11)
	Remove_Menu_Item_On_Window_Change(window, message, wparam, lparam);
	if (message == WM_NCDESTROY) YR::Display::Remove_Game_Menu_Item(window);
#endif
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	static HBRUSH solid_brush = CreateSolidBrush(0x306030);
#endif
	RECT rect;
	Get_Display_Rect(window, &rect);
	RECT client;
	GetClientRect(window, &client);
	Rect fill;
	RECT parent_rect;
	memset(&parent_rect, 0, sizeof(parent_rect));
	int scrollbar_width = 2 * OwnerDraw::ControlInsetPx + 18;
	int need_scrollbar = -1;
	int max_top = 0;
	HWND parent = 0;
	if (DAT_00AC48D0) {
		parent = GetParent(DAT_00AC48D0);
	}
	OwnerDraw::WinData *parent_data = 0;
	if (parent) {
		OwnerDraw::Dialogs.getPointer(parent, &parent_data);
		Get_Display_Rect(parent, &parent_rect);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// ReleaseCapture and DestroyWindow reenter this procedure. Publish the
	// active popup once, instead of restoring it during teardown callbacks.
	if (message == WM_CREATE) {
		OwnerDraw::ComboDropActiveParentHwnd = parent;
		OwnerDraw::ComboDropActiveDropHwnd = window;
	}
#else
	OwnerDraw::ComboDropActiveParentHwnd = parent;
	OwnerDraw::ComboDropActiveDropHwnd = window;
#endif
	OwnerDraw::WinData *data = 0;
	OwnerDraw::Dialogs.getPointer(window, &data);
	if (data == 0) {
		DebugString("ComboBox dropdown windata = NULL\n");
	}
	OwnerDraw::WinData *master = 0;
	if (DAT_00AC48D0) {
		OwnerDraw::Dialogs.getPointer(DAT_00AC48D0, &master);
	}
	if (message != 0x146 && message != 0x154 && message != 0x115) {
		int item_count = SendMessageA(DAT_00AC48D0, 0x146, 0, 0);
		int item_height = SendMessageA(DAT_00AC48D0, 0x154, 0, 0);
		if (item_height <= 1) {
			item_height = 1;
		}
		need_scrollbar = item_count * item_height > client.bottom - client.top;
		max_top = item_count - (client.bottom - client.top) / item_height;
		if (data) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (reinterpret_cast<UINT_PTR>(data->attachedWindow) > 1) {
#else
			if ((unsigned int)data->attachedWindow > 1) {
#endif
				SCROLLINFO info;
				info.fMask = 5;
				info.nMin = 0;
				info.nMax = max_top;
				info.nPos = data->ComboDrop.scrollTop;
				info.cbSize = 0x1c;
				SendMessageA(data->attachedWindow, 0xe9, 0, (LPARAM)&info);
			}
			if (data->attachedWindow) {
				BringWindowToTop(data->attachedWindow);
			}
		}
	}
	switch (message) {
	case 0x14:
		return 0;
	case 1: {
		SetCapture(window);
		DAT_00AC48D0 = *(HWND *)lparam;
		char buffer[100];
		sprintf(buffer, "Dropd=%p  Master=%p  Dlg=%p", window, DAT_00AC48D0, GetParent(DAT_00AC48D0));
		DebugString(buffer);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		SetTimer(window, 0, 20, 0);
#endif
		return 0;
	}
	case 0x82:
		OwnerDraw::ComboDropActiveDropHwnd = 0;
		OwnerDraw::ComboDropActiveParentHwnd = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (master && master->ComboBox.dropdown == window) master->ComboBox.dropdown = NULL;
		{
			const HWND capture = GetCapture();
			if (capture == window || (data && capture && capture == data->attachedWindow)) ReleaseCapture();
		}
		// A popup destroyed by cancellation or its parent must also leave
		// DefaultHandler's modal input stack, even without a combo message.
		SendMessage(GetParent(window), OD_SETTOP, (WPARAM)window, 0);
#else
		ReleaseCapture();
#endif
		KillTimer(window, 0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// The parent can destroy the popup without CB_SHOWDROPDOWN(FALSE).
		// Retire its sibling scrollbar, backing image and owning combo here.
		if (data) {
			HWND scrollbar = data->attachedWindow;
			data->attachedWindow = NULL;
			if (reinterpret_cast<UINT_PTR>(scrollbar) > 1 && IsWindow(scrollbar)) DestroyWindow(scrollbar);
			if (data->cachedSurface) {
				delete data->cachedSurface;
				data->cachedSurface = NULL;
				--OwnerDraw::CachedSurfaceCount;
			}
		}
		DAT_00AC48D0 = NULL;
		OwnerDraw::Dialogs.remove(window);
		return DefWindowProcA(window, message, wparam, lparam);
#else
		break;
#endif
	case 0x115: {
		int top = SendMessageA(data->attachedWindow, 0xe1, 0, 0);
		if (top != SendMessageA(window, 0x15b, 0, 0)) {
			SendMessageA(window, 0x15c, top, 0);
		}
		break;
	}
	case 0x113: {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		HWND capture = GetCapture();
		if (capture == window) {
			ReleaseCapture();
			Sleep(0);
			SetCapture(capture);
		}
#endif
		break;
	}
	case 0x15b:
		if (data) {
			return data->ComboDrop.scrollTop;
		}
		break;
	case 0x200: {
		int x = lparam & 0xffff;
		int y = (unsigned int)lparam >> 16;
		int index = SendMessageA(window, 0x4e8, 0, (y << 16) | x);
		if (index != -1) {
			if (data->ComboDrop.selection != index) {
				InvalidateRect(window, 0, 0);
			}
			data->ComboDrop.selection = index;
			HWND tip = GetDlgItem(parent, 0x695);
			if (tip) {
				WideWstring text;
				text = FUN_00603F00(parent, DAT_00AC48D0, index);
				if (wcscmp((wchar_t const *)text.get(), DAT_00887734)) {
					SendMessageA(tip, 0x4b2, 0, (LPARAM)text.text());
				} else {
					text = FUN_00603F60(parent, DAT_00AC48D0);
					if (wcscmp((wchar_t const *)text.get(), DAT_00887734)) {
						SendMessageA(tip, 0x4b2, 0, (LPARAM)text.text());
					}
				}
			}
		}
		return 0;
	}
	case 0x15c: {
		int top = wparam;
		int item_count = SendMessageA(DAT_00AC48D0, 0x146, 0, 0);
		int item_height = SendMessageA(DAT_00AC48D0, 0x154, 0, 0);
		if (!item_count || !item_height) {
			break;
		}
		int visible = (client.bottom - client.top) / item_height;
		if (top < 0) {
			top = 0;
		}
		int limit = item_count - visible;
		if (limit > 0) {
			if (top > limit) {
				top = limit;
			}
		} else {
			top = 0;
		}
		if (top != data->ComboDrop.scrollTop) {
			data->ComboDrop.scrollTop = top;
			InvalidateRect(window, 0, 0);
		}
		return 0;
	}
	case 0x201:
	case 0x203: {
		int x = lparam & 0xffff;
		int y = (unsigned int)lparam >> 16;
		if (x > client.right && x < client.right + data->scrollBarWidth && y > 0 && y < client.bottom) {
			SendMessageA(data->attachedWindow, message, wparam, lparam);
			break;
		}
		VocClass::PlayGlobal(Rule->GUIComboCloseSound, 1.0f, 0x2000, 0);
		if (x >= 0 && y >= 0 && x <= client.right && y <= client.bottom) {
			int item_height = SendMessageA(DAT_00AC48D0, 0x154, 0, 0);
			int item_count = SendMessageA(DAT_00AC48D0, 0x146, 0, 0);
			int index = y / item_height;
			if (data) {
				index += data->ComboDrop.scrollTop;
			}
			int clamped = index < 0 ? 0 : index;
			int max_index = item_count - 1;
			if (max_index < clamped) {
				clamped = max_index;
			}
			SendMessageA(DAT_00AC48D0, 0x14e, clamped, 0);
			int id = GetWindowLongA(DAT_00AC48D0, -12);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Closing the custom list retires its master reference. Keep the
			// source HWND for the queued CBN_SELCHANGE delivered afterwards.
			HWND selected_combo = DAT_00AC48D0;
			SendMessageA(selected_combo, CB_SHOWDROPDOWN, FALSE, 0);
			PostMessageA(parent, WM_COMMAND, MAKEWPARAM(id, CBN_SELCHANGE), (LPARAM)selected_combo);
#else
			if (need_scrollbar) {
				DestroyWindow(data->attachedWindow);
			}
			ReleaseCapture();
			SendMessageA(DAT_00AC48D0, 0x14f, 0, 0);
			PostMessageA(parent, 0x111, (id & 0xffff) | 0x10000, (LPARAM)DAT_00AC48D0);
#endif
			return 0;
		}
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		if (need_scrollbar) {
			DestroyWindow(data->attachedWindow);
		}
		ReleaseCapture();
#endif
		SendMessageA(DAT_00AC48D0, 0x14f, 0, 0);
		return 0;
	}
	case 0x4e8: {
		int x = lparam & 0xffff;
		int y = (unsigned int)lparam >> 16;
		int result = -1;
		if (x >= 0 && y >= 0 && x < client.right && y < client.bottom) {
			int item_height = SendMessageA(DAT_00AC48D0, 0x154, 0, 0);
			int item_count = SendMessageA(DAT_00AC48D0, 0x146, 0, 0);
			int index = y / item_height + data->ComboDrop.scrollTop;
			int clamped = index < 0 ? 0 : index;
			int max_index = item_count - 1;
			if (max_index < clamped) {
				clamped = max_index;
			}
			result = clamped;
		}
		return result;
	}
	case 0x4ea:
		return (LRESULT)DAT_00AC48D0;
	case 0x7e8:
		data->ComboDrop.selection = SendMessageA(DAT_00AC48D0, 0x147, 0, 0);
		return 0;
	case 0xf: {
		BitFont *font = parent_data->Font;
		int item_count = SendMessageA(DAT_00AC48D0, 0x146, 0, 0);
		int item_height = SendMessageA(DAT_00AC48D0, 0x154, 0, 0);
		int client_height = client.bottom - client.top;
		Rect dest_rect(rect.left, rect.top, rect.right - rect.left, client_height);
		int selected = data->ComboDrop.selection;
		Rect src;
		src.X = rect.left - parent_rect.left;
		src.Y = rect.top - parent_rect.top;
		src.Width = client.right;
		src.Height = client.bottom;
#if defined(YR_X64_DX11)
		auto drawDrop = [&](YR::Display::MenuPaint *paint) {
		if (paint) {
			// This window copies only dest_rect to VisibleSurface. Its
			// outside bevel is never part of the copied rectangle.
			YR::Display::Menu_Image(*paint, YR::Display::Menu_Rect(dest_rect),
				data->cachedSurface ? data->cachedSurface : parent_data->cachedSurface, false,
				{dest_rect.Width, dest_rect.Height}, data->cachedSurface ? POINT{} : POINT{src.X, src.Y},
				data->cachedSurface ? -1 : data->alpha);
		} else {
#endif
		if (data->cachedSurface == 0) {
			Rect dst(0, 0, client.right, client.bottom);
			BSurface *surface = new BSurface(client.right, client.bottom, 2);
			data->cachedSurface = surface;
			OwnerDraw::CachedSurfaceCount++;
			if (parent_data && parent_data->cachedSurface) {
				surface->Blit_From(dst, *parent_data->cachedSurface, src, false, true);
			}
			int total = client.right * client.bottom;
			unsigned short *pixels = (unsigned short *)surface->Lock();
			for (int i = 0; i < total; i++) {
				unsigned short pixel = pixels[i];
				pixels[i] = OD_Blend_Color(pixel, 0, data->alpha);
			}
			surface->Unlock();
		}
		{
			Rect from;
			from.X = 0;
			from.Y = 0;
			from.Width = dest_rect.Width;
			from.Height = dest_rect.Height;
			AlternateSurface->Blit_From(dest_rect, *data->cachedSurface, from, false, true);
		}
		Rect frame(dest_rect);
		int color = ODColorToHiColor(OwnerDraw::DefaultBorderColor);
		if (master && master->disabled) {
			color = ODColorToHiColor(OwnerDraw::AltBorderColor);
		}
		OwnerDraw::DrawBeveledBorder(*AlternateSurface, frame, 2, color);
		if (need_scrollbar && data && data->attachedWindow) {
			Rect outer(dest_rect);
			outer.Width += scrollbar_width;
			OwnerDraw::DrawBeveledBorder(*AlternateSurface, outer, 2, color);
		}
#if defined(YR_X64_DX11)
		}
#endif
		int first = data->ComboDrop.scrollTop;
		Rect row;
		for (int index = first; index < item_count; index++) {
			row.X = rect.left;
			int width = rect.right - rect.left;
			row.Y = (index - first) * item_height + rect.top;
			if ((index - first) * item_height + item_height > client_height) {
				break;
			}
			wchar_t text[128];
			Get_Item_Text(DAT_00AC48D0, index, text, 0x80);
			if (index == selected) {
				fill.X = row.X;
				fill.Y = row.Y;
				fill.Width = width;
				fill.Height = item_height;
				int fill_color;
				if (master ? master->disabled : false) {
					fill_color = ODColorToHiColor(OwnerDraw::AltSelectionFillColor);
				} else {
					fill_color = ODColorToHiColor(OD_CONTROL_COLOR(ComboSelection, OwnerDraw::ListSelectionFillColor));
				}
#if defined(YR_X64_DX11)
				if (paint) paint->Fill(YR::Display::Menu_Rect(fill), fill_color);
				else
#endif
				AlternateSurface->Fill_Rect(fill, fill_color);
			}
			RECT text_rect;
			text_rect.top = row.Y;
			text_rect.left = row.X + 3;
			text_rect.right = row.X + width;
			text_rect.bottom = row.Y + item_height;
			unsigned long text_color = OD_CONTROL_COLOR(Combobox, OwnerDraw::PrimaryTextColor);
			if (master && master->disabled) {
				text_color = OwnerDraw::AltComboTextColor;
			}
			const int swatch = master ? master->ComboItemColor(DAT_00AC48D0, index) : -1;
			if (swatch >= 0) {
				text_color = swatch;
				if (master->UseItemColorOverrides) {
					Rect fill2;
					fill2.X = row.X;
					fill2.Y = row.Y;
					fill2.Width = width;
					fill2.Height = item_height;
					FUN_0072A9E0(&fill2, 2);
#if defined(YR_X64_DX11)
					if (paint) paint->Fill(YR::Display::Menu_Rect(fill2), ODColorToHiColor(text_color));
					else
#endif
					AlternateSurface->Fill_Rect(fill2, ODColorToHiColor(text_color));
				}
			}
			int max_width = client.right - 20;
			int length = wcslen(text);
			int text_width = font->String_Pixel_Width(text, 0);
			while (length && text_width > max_width) {
				length--;
				text[length] = 0;
				wcscat(text, L"...");
				text_width = font->String_Pixel_Width(text, 0);
			}
			OwnerDraw::DrawWideText(AlternateSurface, text, (LTRBStruct *)&text_rect, font, text_color, 4, 12, 0, 0, 0);
		}
#if defined(YR_X64_DX11)
		};
		if (Try_Menu_Paint(window, Menu_Paint_Dialog(window), AlternateSurface,
			[&](YR::Display::MenuPaint &paint) { drawDrop(&paint); }, YR::Display::MenuPlane::Drop)) {
			ValidateRect(window, nullptr);
			return 0;
		}
		drawDrop(nullptr);
#endif
		AlternateSurface->Lock();
		VisibleSurface->Lock();
		Rect screen(dest_rect);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		POINT origin{};
		DSurface::Client_To_Surface(MainWindow, &origin);
		screen.X += origin.x;
		screen.Y += origin.y;
#else
		RECT window_rect;
		GetWindowRect(window, &window_rect);
		screen.X += window_rect.left - rect.left;
		screen.Y += window_rect.top - rect.top;
#endif
		VisibleSurface->Blit_From(screen, *AlternateSurface, dest_rect, false, true);
		VisibleSurface->Unlock();
		AlternateSurface->Unlock();
		ValidateRect(window, 0);
		return 0;
	}
	case 2:
		FUN_0053E420(window);
		break;
	}
	if (need_scrollbar == 1) {
		if (data && !data->attachedWindow) {
			data->attachedWindow = (HWND)1;
			GetWindowLongA(window, -12);
			parent = GetParent(window);
			RECT parent_display;
			Get_Display_Rect(parent, &parent_display);
			RECT drop_display;
			Get_Display_Rect(window, &drop_display);
			int left = drop_display.left - parent_display.left;
			int top = drop_display.top - parent_display.top;
			bool alternate = false;
			int x = left - scrollbar_width + client.right;
			int y = top + client.top;
			int height = drop_display.bottom - drop_display.top;
			if (master) {
				alternate = master->disabled;
			}
			HWND scroll = CreateWindowExA(0, "Scrollbar", 0, 0x50010001, x, y, scrollbar_width, height, parent, 0,
				ProgramInstance, 0);
			data->attachedWindow = scroll;
			data->scrollBarWidth = scrollbar_width;
			OwnerDraw::InitializeCtrl(scroll, 0);
			OwnerDraw::WinData *scroll_data = 0;
			OwnerDraw::Dialogs.getPointer(data->attachedWindow, &scroll_data);
			scroll_data->ownerWindow = window;
			scroll_data->disabled = data->disabled;
			SCROLLINFO info;
			info.nMax = max_top;
			info.fMask = 5;
			info.nMin = 0;
			info.nPos = data->ComboDrop.scrollTop;
			info.cbSize = 0x1c;
			SendMessageA(data->attachedWindow, 0xe9, 0, (LPARAM)&info);
			SendMessageA(data->attachedWindow, 0x4f1, 0, alternate);
			SetWindowPos(window, 0, 0, 0, drop_display.right - drop_display.left - scrollbar_width, drop_display.bottom - drop_display.top, 2);
			ShowWindow(data->attachedWindow, 5);
			BringWindowToTop(data->attachedWindow);
			InvalidateRect(data->attachedWindow, 0, 0);
			UpdateWindow(data->attachedWindow);
			SendMessageA(data->attachedWindow, 0x4a9, (WPARAM)data->attachedWindow, 1);
			SendMessageA(data->attachedWindow, 0x4d2, 0, 1);
			RECT validate;
			validate.left = left;
			validate.top = top;
			validate.right = left + client.right + 1;
			validate.bottom = top + client.bottom + 1;
			ValidateRect(parent, &validate);
		}
	} else if (need_scrollbar == 0 && data && data->attachedWindow && !data->paintDisabled) {
		DestroyWindow(data->attachedWindow);
		ODRemoveFromDict(data->attachedWindow, 0);
		data->attachedWindow = 0;
		data->scrollBarWidth = 0;
		SetWindowPos(window, 0, 0, 0, client.right - client.left + scrollbar_width, client.bottom - client.top, 2);
		parent = GetParent(window);
		RECT validate_parent;
		Get_Display_Rect(parent, &validate_parent);
		RECT validate;
		validate.left = rect.left - validate_parent.left;
		validate.top = rect.top - validate_parent.top;
		validate.right = validate.left + client.right + scrollbar_width;
		validate.bottom = validate.top + client.bottom + 1;
		ValidateRect(parent, &validate);
	}
	return DefWindowProcA(window, message, wparam, lparam);
}

namespace OwnerDraw {
// FUNCTION: GAMEMD 0x0060A5B0
// OwnerDraw::ResetControlDrawModeAndTimerProc
BOOL CALLBACK ResetControlDrawModeAndTimerProc(HWND window, LPARAM lparam)
{
	HWND parent = GetParent(window);
	WinData *data = Find_Data(window);
	if (data != NULL) {
		if (FUN_00602490(parent, window)) {
			data->StaticDrawMode = 1;
			data->StaticAnimationRunning = false;
			data->StaticTextRevealCount = 1;
			data->StaticTextRevealDelay = FUN_00600CA0(parent, window);
			data->StaticTextRevealStep = FUN_006015E0(parent, window);
			data->StaticColorAdjust = FUN_00601D20(parent, window);
			data->StaticSoundIndex = Typed_Char_Sound(parent, window);
			return TRUE;
		}
		bool animated = false;
		if (Is_Special_Control(parent, window)) {
			data->StaticDrawMode = 2;
		} else if (Is_Unused_Control(parent, window)) {
			data->StaticDrawMode = 3;
		} else if (Is_Typed_Control(parent, window)) {
			animated = true;
			data->StaticDrawMode = 4;
		} else {
			goto done;
		}

		if (!animated) {
			if (data->image == NULL) {
				data->image = (Surface *)FUN_00603810(parent, window);
			}
		} else {
			if (data->StaticShape == NULL) {
				bool allocated = false;
				ConvertClass *drawer = Get_Static_Drawer(parent, window);
				SHPStruct *shape = FUN_00603870(parent, window, allocated);
				data->StaticShapeDrawer = drawer;
				data->StaticShape = shape;
				data->StaticOwnsShape = allocated;
			}
		}

		data->StaticCurrentFrame = 0;
		data->StaticLastFrameTick = GetTickCount();
		data->StaticFrameDelayMs = Is_Typed_Control_Int(parent, window);

done:
		if (data->StaticFrameDelayMs > 0) {
			SetTimer(window, 0, data->StaticFrameDelayMs, NULL);
			if (animated) {
				data->StaticAnimationRunning = true;
			}
		} else if (animated && data->StaticShape != NULL) {
			data->StaticFrameCount = data->StaticShape->Get_Count();
			data->StaticAnimationRunning = false;
			return TRUE;
		}
	}
	return TRUE;
}
}


// FUNCTION: GAMEMD 0x006153E0
// OwnerDraw::StaticHandler
#if defined(YR_X64_DX11)
static bool Try_Draw_Menu_Decoration(HWND control, const SHPStruct &shape, ConvertClass &drawer,
	int frame, Point2D origin, const Rect &controlBounds)
{
	const int type = WS_Top_Window_ID();
	if (YR::Display::Game_Menu_Enabled() && (type == 0x94 || Has_Main_Screen_Animation(type) || Has_Flag_D8(type))) {
		using namespace YR::Display;
		const int id = GetDlgCtrlID(control);
		const HWND owner = Menu_Paint_Dialog(control);
		if (!owner) return false;
		PanelSlot slot;
		if (type == 0x94) {
			const int index = AresUI::CampaignIcon::Slot(id);
			if (index < 0) return false;
			slot = PanelSlot(unsigned(PanelSlot::Campaign0) + index);
		} else if (id == 0x72b && Has_Main_Screen_Animation(type)) {
			slot = PanelSlot::ScoreAnimation;
		} else if (id == 0x71c) {
			slot = PanelSlot::ScoreDecoration;
		} else return false;
		const RECT bounds{controlBounds.X, controlBounds.Y, controlBounds.X + controlBounds.Width,
			controlBounds.Y + controlBounds.Height};
		// Custom art can extend outside its control. Leave that case
		// to the original renderer so adjacent controls keep their paint order.
		const auto source = shape.GetFrameBounds(frame);
		if (origin.X + source.X < bounds.left || origin.Y + source.Y < bounds.top
			|| origin.X + source.X + source.Width > bounds.right
			|| origin.Y + source.Y + source.Height > bounds.bottom) return false;
		auto* page = Begin_Game_Panel(owner, control, slot, bounds);
		return page && Page_Shape(*page, drawer, const_cast<SHPStruct*>(&shape), origin, controlBounds, frame)
			&& Show_Game_Panel();
	}
	constexpr int sidebarDecoration = 0x71c;
	if (!YR::Display::Game_Menu_Enabled() || GetDlgCtrlID(control) != sidebarDecoration) return false;
	const HWND dialog = Menu_Paint_Dialog(control);
	if (!dialog || WS_Top_Window_ID() != IDD_MAIN_MENU || drawer.Bytes_Per_Pixel() != 2) return false;
	const SHPStruct *resource = &shape;
	if (shape.Flags == -1) {
		// The MIX cache returns a lazy reference for SHP files. Resolve it the
		// same way Draw_Shape does before borrowing its current frame.
		auto &reference = const_cast<SHPReference &>(static_cast<const SHPReference &>(shape));
		if (!reference.Loaded) reference.Load();
		resource = reference.Data;
		if (!resource) return false;
	}
	const auto *pixels = resource->GetPixels(frame);
	const auto *palette = static_cast<const std::uint16_t *>(drawer.Get_Translate_Table());
	const Rect source = resource->GetFrameBounds(frame);
	if (!pixels || !palette || source.Width <= 0 || source.Height <= 0
		|| source.Width > int(YR::Display::MenuTextureLimit) || source.Height > int(YR::Display::MenuTextureLimit)) return false;
	const LONG left = origin.X + source.X;
	const LONG top = origin.Y + source.Y;
	const RECT area{left, top, left + source.Width, top + source.Height};
	if (area.left < controlBounds.X || area.top < controlBounds.Y
		|| area.right > controlBounds.X + controlBounds.Width
		|| area.bottom > controlBounds.Y + controlBounds.Height) return false;

	// Draw_Shape receives SHAPE_WIN_REL without SHAPE_NOTRANS here. Its
	// uncompressed blitter skips index zero regardless of HasTransparency.
	if (!resource->HasCompression(frame)) return YR::Display::Set_Menu_Decoration(dialog, control, area, pixels, palette);
	// Decode only the submitted asset frame. Transparent indices still leave the
	// original background untouched when the GPU composites it.
	std::uint8_t indices[YR::Display::MenuTextureLimit * YR::Display::MenuTextureLimit];
	return YR::Display::Decode_Menu_Shp_Rows(pixels, source.Width, source.Height, indices)
		&& YR::Display::Set_Menu_Decoration(dialog, control, area, indices, palette);
}
#endif

#if defined(YR_X64_DX11)
namespace OwnerDraw {
static int Reading_Label(HWND dialog)
{
	switch (FUN_0060D320(dialog)) {
		case 268: return 1767; // Tab mission briefing
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		case IDD_OPT_CTRL_SP:
		case IDD_OPT_CTRL_MP: return YR::Spawn::CoopBriefingLabel;
#endif
		case IDD_OPT_KEYBOARD: return IDC_KEY_DESCRIPTION;
		default: return 0;
	}
}

static void Layout_Reading_Text(HWND window, WinData &data, RECT area)
{
	data.Static.layoutPending = false;
	data.Static.offset = data.Static.overflow = data.Static.wheel = 0;
	data.scrollBarWidth = 0;
	const int width = area.right - area.left;
	const int height = area.bottom - area.top;
	const int barWidth = 2 * ControlInsetPx + 18;
	const int gutter = barWidth + 4;
	int total = 0;
	if (data.Font && data.text && width > gutter && height > 60) {
		data.Font->GetTextDimension(data.text, nullptr, &total, width);
		if (total > height) data.Font->GetTextDimension(data.text, nullptr, &total, width - gutter);
	}
	if (total <= height) {
		HWND old = data.attachedWindow;
		data.attachedWindow = nullptr;
		if (old) DestroyWindow(old);
		return;
	}

	// As with command lists, the scrollbar is a sibling owned by the dialog.
	HWND parent = GetParent(window);
	POINT pos{area.right - barWidth, area.top};
	MapWindowPoints(MainWindow, parent, &pos, 1);
	HWND bar = data.attachedWindow;
	if (!bar) {
		bar = CreateWindowExA(0, "ScrollBar", nullptr, WS_CHILD | SBS_VERT,
			pos.x, pos.y, barWidth, height, parent, nullptr, ProgramInstance, nullptr);
		if (!bar) return;
		InitializeCtrl(bar, 0);
	}
	auto *scroll = Find_Data(bar);
	if (!scroll) {
		data.attachedWindow = nullptr;
		DestroyWindow(bar);
		return;
	}
	scroll->ownerWindow = window;
	scroll->paintDisabled = data.paintDisabled;
	data.attachedWindow = bar;
	data.scrollBarWidth = gutter;
	data.Static.overflow = total - height;
	const int step = max(1, data.Font->field_1C);
	SCROLLINFO info{sizeof(info), SIF_RANGE | SIF_POS};
	info.nMax = (data.Static.overflow + step - 1) / step;
	SendMessage(bar, SBM_SETSCROLLINFO, 0, (LPARAM)&info);
	SetWindowPos(bar, HWND_TOP, pos.x, pos.y, barWidth, height, SWP_SHOWWINDOW | SWP_NOACTIVATE);
	InvalidateRect(bar, nullptr, FALSE);
}

bool Scroll_Reading_Text(HWND dialog, POINT point, int delta)
{
	const int id = dialog ? Reading_Label(dialog) : 0;
	if (!id || ComboDropActiveDropHwnd || !IsWindowEnabled(dialog)) return false;
	HWND label = GetDlgItem(dialog, id);
	RECT bounds;
	if (!label || !GetWindowRect(label, &bounds) || !PtInRect(&bounds, point)) return false;
	auto *data = Find_Data(label);
	if (!data || !data->attachedWindow || data->Static.layoutPending) return false;
	HWND bar = data->attachedWindow;
	auto *scroll = Find_Data(bar);
	if (!scroll || scroll->ownerWindow != label) return false;
	data->Static.wheel += delta;
	const int ticks = data->Static.wheel / WHEEL_DELTA;
	data->Static.wheel %= WHEEL_DELTA;
	if (ticks) {
		SCROLLINFO info{sizeof(info), SIF_RANGE | SIF_POS};
		info.nMax = scroll->ScrollBar.range;
		info.nPos = max(0, min(info.nMax, scroll->ScrollBar.position - ticks * 3));
		SendMessage(bar, SBM_SETSCROLLINFO, 0, (LPARAM)&info);
	}
	return true;
}
}
#endif

LRESULT CALLBACK OwnerDraw::StaticHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
#if defined(YR_X64_DX11)
	Remove_Menu_Item_On_Window_Change(window, message, wparam, lparam);
#endif
	WinData *data = Find_Data(window);
	RECT text_rect;
	if (data == NULL) {
		return 0;
	}
	switch (message) {
	case WM_DESTROY: {
		if (data->cachedSurface != NULL) {
			delete data->cachedSurface;
			data->cachedSurface = NULL;
		}
#if defined(YR_X64_DX11)
		if (HWND bar = data->attachedWindow) {
			data->attachedWindow = nullptr;
			if (auto *scroll = Find_Data(bar); scroll && scroll->ownerWindow == window) DestroyWindow(bar);
		}
#endif
		if (data->StaticOwnsShape) {
			delete [] (char *)data->StaticShape;
			data->StaticShape = NULL;
		}
		if (data->StaticDrawMode == 1) {
			if (data->StaticAnimationRunning) {
				KillTimer(window, 0);
			}
		} else if (data->StaticDrawMode == 4) {
			KillTimer(window, 0);
		}
		HWND const movieWindow = window;
		if (data->StaticMovieHandle != NULL) {
			delete data->StaticMovieHandle;
			data->StaticMovieHandle = NULL;
		}
		KillTimer(movieWindow, 101);
		if (data->StaticMovieAuxHandle != NULL) {
			delete data->StaticMovieAuxHandle;
			data->StaticMovieAuxHandle = NULL;
		}
	}
	default:
		goto call_original;
	case WM_PAINT: {
		if (data->skipDraw) {
#if defined(YR_X64_DX11)
			YR::Display::Remove_Game_Menu_Item(window);
#endif
			ValidateRect(window, NULL);
			break;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GetDlgCtrlID(window) == 0x468 && ::Paint_Scenario_Preview_Control(window)) {
			ValidateRect(window, NULL);
			break;
		}
#endif
		if (data->StaticMovieHandle != NULL) {
#if defined(YR_X64_DX11)
			YR::Display::Remove_Game_Menu_Item(window);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// A dialog repaint restores its background to AlternateSurface.
			// Composite the current frame again before that surface is presented.
			if (auto *movie = dynamic_cast<BinkMovieHandle *>(data->StaticMovieHandle)) {
				movie->Blit();
			}
#if defined(YR_X64_DX11)
			const HWND menu = GetParent(window);
			if (!YR::Display::Menu_Movie_Ready(menu)) YR::Display::Fail_Menu_Backdrop(menu);
#endif
#endif
			ValidateRect(window, NULL);
			break;
		}
		if (data->cachedSurface == NULL) {
			RECT drect;
			Get_Display_Rect(window, &drect);
			RECT crect;
			GetClientRect(window, &crect);
			BSurface *surf = new BSurface(crect.right + 1, crect.bottom + 1, 2);
			data->cachedSurface = surf;
			++CachedSurfaceCount;
			Rect dst_rect;
			dst_rect.X = 0;
			dst_rect.Y = 0;
			dst_rect.Width = crect.right + 1;
			dst_rect.Height = crect.bottom + 1;
			Rect src_rect;
			src_rect.X = drect.left;
			src_rect.Y = drect.top;
			src_rect.Width = crect.right + 1;
			src_rect.Height = crect.bottom + 1;
#if defined(YR_X64_DX11)
			Read_Menu_Transition(src_rect);
#endif
			surf->Blit_From(dst_rect, *AlternateSurface, src_rect);
		}
		Get_Display_Rect(window, &text_rect);
#if defined(YR_X64_DX11)
		if (data->Static.layoutPending) Layout_Reading_Text(window, *data, text_rect);
		if (data->scrollBarWidth) {
			text_rect.right -= data->scrollBarWidth;
			--text_rect.bottom; // BitFont clips inclusively, Win32 rectangles do not.
		}
		if (data->StaticFillBackground && YR::Display::Menu_Backdrop_Ready(GetParent(window))) {
			YR::Display::Fail_Menu_Backdrop(GetParent(window));
		}
#endif
		if (data->StaticFillBackground) {
			Rect rect(text_rect.left, text_rect.top, text_rect.right - text_rect.left, text_rect.bottom - text_rect.top);
			AlternateSurface->Fill_Rect(rect, DSurface::Build_Hicolor_Pixel(GetRValue(data->StaticFillColor), (unsigned char)(data->StaticFillColor >> 8), GetBValue(data->StaticFillColor)));
		}
		bool text = data->StaticDrawMode == 0;
		bool typewriter = data->StaticDrawMode == 1;
		if (text || typewriter) {
			if (data->text != NULL && (text || (typewriter && data->StaticAnimationRunning))) {
				LONG style = GetWindowLong(window, GWL_STYLE);
				int draw_flags = 16;
				if (style & SS_CENTER) {
					draw_flags = 17;
				} else if (style & SS_RIGHT) {
					draw_flags = 18;
				}
				COLORREF color = data->Static.textColor;
				if (style & WS_DISABLED) {
					color = OD_CONTROL_COLOR(LabelDisabled, DisabledTextColor);
				}
#if defined(YR_X64_DX11)
				using namespace YR::Display;
				const int type = WS_Top_Window_ID();
				const auto slot = Has_Main_Screen_Animation(type) || Has_Flag_D8(type)
					? Score_Text_Slot(type, GetDlgCtrlID(window)) : PanelSlot::Count;
				auto drawText = [&] {
					DrawWideText(AlternateSurface, data->text, (LTRBStruct *)&text_rect, data->Font, color,
						draw_flags, data->StaticTextFlags, data->Static.offset, data->StaticTextRevealCount, data->StaticColorAdjust);
				};
				bool submitted = false;
				if (slot != PanelSlot::Count) {
					// The score panel draws text after bars. Record it only once,
					// leaving the normal menu painter for non-score controls.
					RECT area = text_rect;
					++area.right;
					++area.bottom; // BitFont uses inclusive bounds.
					if (HWND owner = Menu_Paint_Dialog(window)) {
						if (auto* score = Begin_Game_Panel(owner, window, slot, area)) {
							PageCapture capture(AlternateSurface, score);
							drawText();
							if (!Show_Game_Panel()) {
								Fail_Menu_Backdrop(owner);
								Replay_Page(*AlternateSurface, *score);
							}
							submitted = true;
						}
					}
					if (!submitted) {
						Fail_Menu_Backdrop(GetParent(window));
						Remove_Game_Menu_Item(window);
					}
				} else {
					submitted = Try_Menu_Paint(window, Menu_Paint_Dialog(window), AlternateSurface,
						[&](MenuPaint &) { drawText(); });
				}
				if (!submitted) drawText();
#else
				DrawWideText(AlternateSurface, data->text, (LTRBStruct *)&text_rect, data->Font, color, draw_flags, data->StaticTextFlags, 0, data->StaticTextRevealCount, data->StaticColorAdjust);
#endif
				if (data->StaticSoundIndex != -1) {
					VocClass::PlayGlobal(data->StaticSoundIndex, 1.0f, 0x2000, NULL);
				}
				if (typewriter) {
					int length = wcslen(data->text) + data->StaticColorAdjust + 1;
					if (data->StaticTextRevealCount < length) {
						data->StaticTextRevealCount += data->StaticTextRevealStep;
						if (data->StaticTextRevealCount >= length) {
							KillTimer(window, 0);
						}
					}
				}
#if defined(YR_X64_DX11)
			} else {
				YR::Display::Remove_Game_Menu_Item(window);
#endif
			}
		} else {
#if defined(YR_X64_DX11)
			if (data->StaticDrawMode != 4) YR::Display::Remove_Game_Menu_Item(window);
#endif
			bool pcx = data->StaticDrawMode == 2;
			bool shape = data->StaticDrawMode == 3;
			bool animated = data->StaticDrawMode == 4;
			if (pcx || shape || animated) {
				int now = GetTickCount();
				if (now - data->StaticLastFrameTick > data->StaticFrameDelayMs) {
					Rect dst_rect(text_rect.left, text_rect.top, text_rect.right - text_rect.left, text_rect.bottom - text_rect.top);
					RECT crect;
					GetClientRect(window, &crect);
					Rect src_rect(crect.left, crect.top, crect.right - crect.left, crect.bottom - crect.top);
#if defined(YR_X64_DX11)
					const HWND menu = GetParent(window);
					const auto slot = pcx ? YR::Display::Score_Pcx_Slot(WS_Top_Window_ID(), GetDlgCtrlID(window))
						: YR::Display::PanelSlot::Count;
					const bool softwarePcx = pcx && slot == YR::Display::PanelSlot::Count;
					const bool retained = YR::Display::Menu_Backdrop_Ready(menu);
					if (retained && softwarePcx) YR::Display::Fail_Menu_Backdrop(menu);
					if (!retained || softwarePcx)
#endif
					AlternateSurface->Blit_From(dst_rect, *data->cachedSurface, src_rect);
					if (pcx) {
						Surface *image = data->image;
						if (image != NULL) {
							int width = image->Get_Width();
							int height = image->Get_Height();
							Rect rect = dst_rect;
							if (rect.Width > width) {
								rect.X += (rect.Width - width) / 2;
								rect.Width = width;
							}
							if (rect.Height > height) {
								rect.Y += (rect.Height - height) / 2;
								rect.Height = height;
							}
#if defined(YR_X64_DX11)
							using namespace YR::Display;
							bool submitted = false;
							if (slot != PanelSlot::Count) {
								const RECT area{rect.X, rect.Y, rect.X + width, rect.Y + height};
								if (HWND owner = Menu_Paint_Dialog(window)) {
									if (auto* list = Begin_Game_Panel(owner, window, slot, area))
										submitted = Page_Bitmap(*list, Rect(rect.X, rect.Y, width, height), *image, 0xf81f)
											&& Show_Game_Panel();
								}
								if (!submitted) {
									Fail_Menu_Backdrop(menu);
									Remove_Game_Menu_Item(window);
								}
							}
							if (!submitted)
#endif
							SurfaceCache.DrawTrans(rect, *AlternateSurface, *image, DSurface::Build_Hicolor_Pixel(255, 0, 255));
						}
					} else if (shape || animated) {
						SHPStruct const *shapes = data->StaticShape;
						if (shapes != NULL) {
							ConvertClass *drawer = data->StaticShapeDrawer;
							int height = shapes->Get_Height();
							int width = shapes->Get_Width();
							Rect rect = dst_rect;
							if (rect.Width > width) {
								rect.X += (rect.Width - width) / 2;
								rect.Width = width;
							}
							if (rect.Height > height) {
								rect.Y += (rect.Height - height) / 2;
								rect.Height = height;
							}
							Point2D point(rect.X, rect.Y);
							Rect bounds = AlternateSurface->Get_Rect();
							int frame = data->StaticCurrentFrame;
#if defined(YR_X64_DX11)
							if (!drawer || !Try_Draw_Menu_Decoration(window, *shapes, *drawer, frame, point, dst_rect)) {
								YR::Display::Fail_Menu_Backdrop(menu);
								YR::Display::Remove_Game_Menu_Item(window);
								if (drawer) Draw_Shape(*AlternateSurface, *drawer, (ShapeSet const *)shapes, frame, point, bounds, SHAPE_WIN_REL);
							}
#else
							Draw_Shape(*AlternateSurface, *drawer, (ShapeSet const *)shapes, frame, point, bounds, SHAPE_WIN_REL);
#endif
							if (animated && data->StaticAnimationRunning) {
								if (++frame >= data->StaticFrameCount) {
									frame = 0;
								}
								data->StaticCurrentFrame = frame;
								if (data->StaticFrameNotifyHwnd != NULL) {
									SendMessage(data->StaticFrameNotifyHwnd, WM_USER + 216, frame, (LPARAM)window);
								}
							}
						}
					}
				}
			}
		}
		ValidateRect(window, NULL);
		break;
	}

	case WM_USER + 211:
		if (data->StaticShape != NULL && data->StaticDrawMode == 4 && !data->StaticAnimationRunning) {
			data->StaticAnimationRunning = true;
			HWND parent = GetParent(window);
			int interval = Control_Volume(parent, window);
			SetTimer(window, 0, interval, NULL);
		}
		break;

	case OD_SETCOLOR:
		if ((COLORREF)lparam != data->Static.textColor) {
			InvalidateRect(window, NULL, FALSE);
		}
		if (lparam == -1) {
			data->Static.textColor = OD_CONTROL_COLOR(Label, PrimaryTextColor);
		} else {
			data->Static.textColor = lparam;
		}
		break;

	case WM_USER + 177:
		data->StaticFillBackground = true;
		data->StaticFillColor = lparam;
		break;

#if defined(YR_X64_DX11)
	case WM_VSCROLL:
#endif
	case WM_USER + 178:
	case WM_USER + 180: {
#if defined(YR_X64_DX11)
		if (message == WM_VSCROLL) {
			if (!data->attachedWindow || HWND(lparam) != data->attachedWindow || !data->Font) break;
			const auto *scroll = Find_Data(data->attachedWindow);
			if (!scroll) break;
			const int offset = min(data->Static.overflow, scroll->ScrollBar.position * max(1, data->Font->field_1C));
			if (offset == data->Static.offset) break;
			data->Static.offset = offset;
			if (data->StaticDrawMode == 1) {
				KillTimer(window, 0);
				data->StaticTextRevealCount = INT_MAX;
			}
		} else if (const int id = Reading_Label(GetParent(window)); id && id == GetDlgCtrlID(window)) {
			data->Static.layoutPending = true;
			InvalidateRect(window, nullptr, FALSE);
		}
#endif
		Surface *cachedSurf = data->cachedSurface;
		if (cachedSurf != NULL) {
			Get_Display_Rect(window, &text_rect);
			RECT crect;
			GetClientRect(window, &crect);

			Rect src_rect(0, 0, crect.right + 1, crect.bottom + 1);
#if defined(YR_X64_DX11)
			if (message == WM_VSCROLL) src_rect.Width -= data->scrollBarWidth;
#endif
			Rect dst_rect(text_rect.left, text_rect.top, src_rect.Width, src_rect.Height);

			AlternateSurface->Blit_From(dst_rect, *cachedSurf, src_rect);
			InvalidateRect(window, NULL, FALSE);
		}
		return 1;
	}

	case WM_USER + 212:
		if (data->StaticDrawMode == 4 && data->StaticAnimationRunning) {
			KillTimer(window, 0);
			data->StaticAnimationRunning = false;
		}
		break;

	case WM_USER + 238:
		if (data->StaticDrawMode == 1 && !data->StaticAnimationRunning) {
			data->StaticAnimationRunning = true;
			data->StaticTextRevealCount = 1;
			SetTimer(window, 0, data->StaticTextRevealDelay, NULL);
			InvalidateRect(window, NULL, FALSE);
		}
		break;

	case WM_USER + 213:
		if (data->StaticDrawMode == 4) {
			data->StaticCurrentFrame = lparam;
			InvalidateRect(window, NULL, TRUE);
		}
		break;

	case WM_USER + 214: {
		int frame = -1;
		if (data->StaticDrawMode == 4) {
			frame = data->StaticCurrentFrame;
		}
		return frame;
	}

	case WM_USER + 215:
		if (data->StaticDrawMode == 4) {
			data->StaticFrameNotifyHwnd = (HWND)lparam;
		}
		break;

	case WM_USER + 223:
		if ((int)wparam >= 0 && (int)wparam < Movies.Count()) {
			char const *movieName = Movies[(int)wparam];
			Play_Static_Movie(data, window, movieName);
		}
		break;

	case WM_USER + 228: {
		Play_Static_Movie(data, window, (char const *)lparam);
		break;
	}

	case WM_USER + 226: {
		Stop_Static_Movie(data, window);
		break;
	}

	case WM_USER + 240:
		if (data->StaticMovieHandle != NULL) {
			data->StaticMovieHandle->Blit();
		}
		break;

	case WM_USER + 224:
		if (data->StaticMovieHandle != NULL) {
			data->StaticMovieHandle->Pause(true);
		}
		break;

	case WM_USER + 225:
		if (data->StaticMovieHandle != NULL) {
			data->StaticMovieHandle->Pause(false);
		}
		break;

	case WM_USER + 227:
		data->StaticLoopMovie = wparam;
		break;

	case WM_TIMER: {
		if (wparam == 101) {
			if (data->StaticMovieHandle != NULL) {
				if (data->StaticMovieHandle->AdvanceFrame()) {
					InvalidateRect(window, NULL, FALSE);
#if defined(YR_X64_DX11)
					// Compose the decoded frame into the shared RGB565 surface.
					UpdateWindow(window);
#endif
				}
				if (data->StaticMovieHandle->FramesLeft()) {
					if (data->StaticLoopMovie) {
						data->StaticMovieHandle->SeekToFrame(1);
						FUN_004068E0("Looping movie\n");
					} else {
						Stop_Static_Movie(data, window);
					}
				}
			}
			break;
		}
		if (data->StaticDrawMode == 1) {
			InvalidateRect(window, NULL, TRUE);
			break;
		}
		bool animated = data->StaticDrawMode == 4;
		bool still = data->StaticDrawMode == 2 || data->StaticDrawMode == 3;
		if (still || animated) {
			int now = GetTickCount();
			if (now - data->StaticLastFrameTick > data->StaticFrameDelayMs) {
				if (still || (animated && data->StaticAnimationRunning)) {
					InvalidateRect(window, NULL, TRUE);
					if (still) {
						KillTimer(window, 0);
						break;
					}
				}
				if (data->StaticFrameCount == 0) {
					KillTimer(window, 0);
					if (data->StaticShape != NULL) {
						data->StaticFrameCount = data->StaticShape->Get_Count();
						SetTimer(window, 0, data->StaticFrameCount, NULL);
					}
				}
			}
		}
		break;
	}

	case WM_MOVE:
	case WM_SIZE:
	case WM_WINDOWPOSCHANGED:
#if defined(YR_X64_DX11)
		if (message == WM_WINDOWPOSCHANGED && lparam) {
			const UINT flags = reinterpret_cast<const WINDOWPOS*>(lparam)->flags;
			if ((flags & SWP_NOSIZE) == 0 || (data->attachedWindow && !(flags & SWP_NOMOVE))) {
				const int id = Reading_Label(GetParent(window));
				if (id && id == GetDlgCtrlID(window)) data->Static.layoutPending = true;
			}
		}
#endif
		delete data->cachedSurface;
		data->cachedSurface = NULL;
		InvalidateRect(window, NULL, FALSE);
		break;

	case OD_SUBCLASSED: {
		WNDPROC proc = NULL;
		DialogProcs.getValue(window, proc);
		HWND parent = GetParent(window);
		data->StaticDrawMode = 0;
		data->StaticTextFlags = Control_Slot_Count(parent, window);
		data->Static.textColor = OD_CONTROL_COLOR(Label, PrimaryTextColor);
		break;
	}


	}
	return 0;

call_original:
	WNDPROC proc = NULL;
	WNDPROC *found = NULL;
	if (DialogProcs.getPointer(window, &found) && found) {
		proc = *found;
	}
	return CallWindowProc(proc, window, message, wparam, lparam);
}



void __fastcall FUN_00735060(wchar_t *dest, char const *source, int count);
char * __fastcall FUN_007350C0(wchar_t const *source);

// TEMPLATE: GAMEMD 0x006248A0
// ?shrinkVector@?$ArrayList@UCellData@OwnerDraw@@@@AAEDXZ


// FUNCTION: GAMEMD 0x00618D40
LRESULT CALLBACK OwnerDraw::ListBoxHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
	BOOL wide_messages = TRUE;
	WinData * data;
	WNDPROC previous = NULL;
	DialogProcs.getValue(window, previous);
	HWND parent = GetParent(window);
	int needs_scrollbar = -1;
	int max_position = 0;
	bool call_default = true;
	LRESULT result = 0;

	data = Find_Data(window);
	if (data == NULL) return 0;

	int scrollbar_width = 2 * ControlInsetPx + 18;

	RECT client_rect;
	RECT display_rect;
	GetClientRect(window, &client_rect);
	Get_Display_Rect(window, &display_rect);
	Rect content_rect;
	client_rect.bottom -= 2 * ControlInsetPx;
	client_rect.right -= 2 * ControlInsetPx;
	display_rect.left += ControlInsetPx;
	display_rect.right -= ControlInsetPx;
	display_rect.top += ControlInsetPx;
	display_rect.bottom -= ControlInsetPx;
	content_rect.X = display_rect.left;
	content_rect.Y = display_rect.top;
	content_rect.Width = client_rect.right - client_rect.left;
	content_rect.Height = client_rect.bottom - client_rect.top;

	if (message != LB_GETCOUNT && message != LB_GETITEMHEIGHT && message != WM_VSCROLL) {
		int count = SendMessage(window, LB_GETCOUNT, 0, 0);
		int item_height = SendMessage(window, LB_GETITEMHEIGHT, 0, 0);
		if (item_height <= 1) {
			item_height = 1;
		}
		needs_scrollbar = (count * item_height > client_rect.bottom - client_rect.top);
		max_position = count - (client_rect.bottom - client_rect.top) / item_height;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (reinterpret_cast<UINT_PTR>(data->attachedWindow) > 1) {
#else
		if ((unsigned int)data->attachedWindow > 1) {
#endif
			SCROLLINFO info;
			info.fMask = SIF_RANGE | SIF_POS;
			info.nMin = 0;
			info.nMax = max_position;
			info.nPos = data->ListBox.topIndex;
			info.cbSize = sizeof(SCROLLINFO);
			SendMessage(data->attachedWindow, SBM_SETSCROLLINFO, 0, (LPARAM)&info);
		}
	}

	int index;
	int height;
	ColumnData * column;
	wchar_t converted[0x1400];
	switch (message) {
		case OD_GETCELLTIP: {
			int count = SendMessage(window, LB_GETCOUNT, 0, 0);
			int item_height = SendMessage(window, LB_GETITEMHEIGHT, 0, 0);
			ArrayList<ColumnData> * columns = data->ListBox.columns;
			if (columns == NULL) return 0;
			int x = LOWORD(wparam);
			column = NULL;
			int best_x = 0;
			int best = -1;
			int row = HIWORD(wparam) / item_height + data->ListBox.topIndex;
			for (int col = 0; col < columns->length(); ++col) {
				columns->getPointer(&column, col);
				if (column->xPos <= x && column->xPos > best_x) {
					best = col;
					best_x = column->xPos;
				}
			}
			if (best == -1) return 0;
			if (row < 0 || row >= count) return 0;
			columns->getPointer(&column, best);
			if (column == NULL) return 0;
			CellData * cell = NULL;
			if (column->cells.getPointer(&cell, row) && cell != NULL && lparam != 0) {
				wcscpy((wchar_t *)lparam, cell->hint.get());
				if (!wcslen(cell->hint.get())) return 1;
			}
			return 0;
		}

		case WM_USER + 196:
		case WM_USER + 197:
		case WM_USER + 198:
			FUN_00735060(converted, (char const *)lparam, 0x1400);
			lparam = (LPARAM)converted;
		case WM_USER + 201:
		case WM_USER + 202:
		case WM_USER + 203: {
			call_default = false;
			int count = SendMessage(window, LB_GETCOUNT, 0, 0);
			BOOL found = FALSE;
			if (count == -1) break;
			for (index = (int)wparam; index < count; ++index) {
				if (found) break;
				result = CallWindowProc(previous, window, LB_GETITEMDATA, index, 0);
				if (result != -1) {
					WinNode * node = (WinNode *)result;
					if (message == WM_USER + 197 || message == WM_USER + 202) {
						found = (_wcsicmp((wchar_t *)lparam, node->text) == 0);
					} else {
						found = (_wcsnicmp((wchar_t *)lparam, node->text, wcslen((wchar_t *)lparam)) == 0);
					}
					result = index;
				}
			}
			if (!found) {
				result = -1;
			} else if (message == WM_USER + 198) {
				result = SendMessage(window, LB_SETCURSEL, result, 0);
			}
			break;
		}

		case LB_SELITEMRANGE: {
			int first = LOWORD(lparam);
			int last = HIWORD(lparam);
			int count = SendMessageA(window, LB_GETCOUNT, 0, 0);
			if (first < 0 || last < 0 || last < first) {
				return(LB_ERR);
			}
			if (last >= count) {
				last = count - 1;
			}
			ArrayList<int> * selections = data->ListBox.selStates;
			if (!selections) {
				selections = new ArrayList<int>;
				data->ListBox.selStates = selections;
			}
			if (last >= selections->length()) {
				int clear = 0;
				int new_size = last + 1;
				selections->setSize(new_size, clear);
			}
			for (int row = first; row <= last; row++) {
				int selected = (int)wparam;
				selections->replace(selected, row);
			}
			parent = GetParent(window);
			SendMessage(parent, WM_COMMAND, MAKEWPARAM(GetWindowLong(window, GWL_ID), LBN_SELCHANGE), (LPARAM)window);
			return(0);
		}

		case WM_USER + 199:
		case WM_USER + 200:
			wide_messages = FALSE;
		case WM_USER + 204:
		case WM_USER + 205: {
			call_default = false;
			if (message == WM_USER + 200 || message == WM_USER + 205) {
				if (!wide_messages) {
					result = CallWindowProc(previous, window, LB_ADDSTRING, 0, lparam);
				} else {
					result = CallWindowProc(previous, window, LB_ADDSTRING, 0, (LPARAM)FUN_007350C0((wchar_t *)lparam));
				}
			} else {
				if (!wide_messages) {
					result = CallWindowProc(previous, window, LB_INSERTSTRING, wparam, lparam);
				} else {
					result = CallWindowProc(previous, window, LB_INSERTSTRING, wparam, (LPARAM)FUN_007350C0((wchar_t *)lparam));
				}
			}
			if (result == -1 || result == -2) break;
			{
				LRESULT position = result;
				int length;
				if (wide_messages) {
					length = wcslen((wchar_t *)lparam);
				} else {
					length = strlen((char *)lparam);
				}
				WinNode * node = data->Add_Node(length);
				if (node != NULL) {
					node->id = 0;
					node->data = wide_messages;
					if (wide_messages) {
						wcscpy(node->text, (wchar_t *)lparam);
					} else {
						FUN_00735060(node->text, (char *)lparam, -1);
					}
					result = CallWindowProc(previous, window, LB_SETITEMDATA, position, (LPARAM)node);
				} else {
					result = LB_ERRSPACE;
				}
				if (result == LB_ERR || result == LB_ERRSPACE) {
					CallWindowProc(previous, window, LB_DELETESTRING, position, 0);
					if (node != NULL) {
						data->Remove_Node(node);
					}
				} else {
					result = position;
					if (message != WM_USER + 200 && position != -1) {
						ArrayList<int> * row_colors = data->ListBox.rowColors;
						if (row_colors != NULL && row_colors->length() > position) {
							int color = -1;
							row_colors->add(color, position);
						}
						ArrayList<int> * sel_states = data->ListBox.selStates;
						if (sel_states != NULL && sel_states->length() > position) {
							int selected = 0;
							sel_states->add(selected, position);
						}
					}
					if (message == WM_USER + 200 || position < 0) {
						position = SendMessage(window, LB_GETCOUNT, 0, 0);
					}
					ArrayList<ColumnData> * columns = data->ListBox.columns;
					CellData cell;
					if (columns != NULL) {
						ColumnData * column = NULL;
						int col = 0;
						for (; col < columns->length(); ++col) {
							columns->getPointer(&column, col);
							if (col == 0) {
								cell.type = CellData::PRIMARY;
							} else {
								cell.type = CellData::INVALID;
							}
							column->cells.add(cell, position);
						}
					}
				}
			}
			break;
		}

		case OD_ADDCOLUMN: {
			ArrayList<ColumnData> * columns = data->ListBox.columns;
			if (columns == NULL) {
				columns = new ArrayList<ColumnData>;
				data->ListBox.columns = columns;
			}
			column = NULL;
			int col = 0;
			while (col < columns->length()) {
				columns->getPointer(&column, col);
				if (column->xPos == lparam) {
					return(lparam);
				}
				col++;
			}
			ColumnData new_column;
			new_column.xPos = lparam;
			new_column.width = wparam;
			columns->addTail(new_column);
			return(lparam);
		}

		case WM_DELETEITEM:
			data->Remove_Node((WinNode *)((DELETEITEMSTRUCT *)lparam)->itemData);
			result = 1;
			break;

		case OD_REMOVECOLUMN: {
			ArrayList<ColumnData> * columns = data->ListBox.columns;
			if (columns == NULL) {
				return -1;
			}
			column = NULL;
			for (int col = 0; col < columns->length(); col++) {
				columns->getPointer(&column, col);
				if (column->xPos == lparam) {
					columns->remove(col);
					return(lparam);
				}
			}
			return(-1);
		}

		case OD_SETCELL: {
			ArrayList<ColumnData> * columns = data->ListBox.columns;
			if (columns == NULL) {
				return(-1);
			}
			int column_id = LOWORD(wparam);
			int row = HIWORD(wparam);
			column = NULL;
			int found = -1;
			for (int col = 0; col < columns->length(); col++) {
				columns->getPointer(&column, col);
				if (column->xPos == column_id) {
					found = col;
					break;
				}
			}
			if (found == -1) {
				return(-1);
			}
			if (row < 0 || row >= SendMessage(window, LB_GETCOUNT, 0, 0)) {
				return(-1);
			}
			CellData filler;
			if (found == 0) {
				filler.type = CellData::PRIMARY;
			}
			if (row >= column->cells.length()) {
				column->cells.setSize(row + 1, filler);
			}
			column->cells.replace(*(CellData *)lparam, row);
			return(column_id);
		}

		case OD_SUBCLASSED:
			data->ListBox.curSel = -1;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Set_List_Box_Font_Height(window, data->Font);
#else
			height = data->Font->field_1C;
			ListBox_SetItemHeight(window, -1, height + 2);
#endif
			break;

		case LB_GETITEMDATA:
		case LB_SETITEMDATA:

		case CB_GETITEMDATA:
		case CB_SETITEMDATA: {
			call_default = 0;
			result = CallWindowProc(previous, window, LB_GETITEMDATA, wparam, 0);
			if (result != LB_ERR) {
				if (result == 0) {
					result = LB_ERR;
				} else {
					WinNode * item = (WinNode *)result;
					if (message == LB_GETITEMDATA || message == CB_GETITEMDATA) {
						result = item->id;
					} else {
						item->id = lparam;
					}
				}
			}
			break;
		}

		case LB_SETTOPINDEX: {
			int index = (int)wparam;
			int count = SendMessage(window, LB_GETCOUNT, 0, 0);
			int item_height = SendMessage(window, LB_GETITEMHEIGHT, 0, 0);
			if (!count || !item_height) {
				break;
			}
			int visible = (client_rect.bottom - client_rect.top) / item_height;
			if (index < 0) {
				index = 0;
			}
			if (count - visible > 0) {
				if (index > count - visible) {
					index = count - visible;
				}
			} else {
				index = 0;
			}
			if (index != data->ListBox.topIndex) {
				data->ListBox.topIndex = index;
				InvalidateRect(window, NULL, FALSE);
			}
			return(0);
		}

		case LB_SETSEL: {
			index = (int)lparam;
			if (index < -1) {
				return(-1);
			}
			ArrayList<int> * sel_states = data->ListBox.selStates;
			if (sel_states == NULL) {
				sel_states = new ArrayList<int>;
				data->ListBox.selStates = sel_states;
			}
			if (index >= SendMessage(window, LB_GETCOUNT, 0, 0) - 1) {
				index = SendMessage(window, LB_GETCOUNT, 0, 0) - 1;
			}
			int last = MAX(index, SendMessage(window, LB_GETCOUNT, 0, 0) - 1);
			if (last >= sel_states->length()) {
				int unselected = 0;
				sel_states->setSize(last + 1, unselected);
			}
			if (index == -1) {
				for (int i = 0; i < sel_states->length(); i++) {
					int selected = (int)wparam;
					sel_states->replace(selected, i);
				}
			} else {
				int selected = (int)wparam;
				sel_states->replace(selected, index);
			}
			HWND owner = GetParent(window);
			SendMessage(owner, WM_COMMAND, MAKEWPARAM(GetWindowLong(window, GWL_ID), LBN_SELCHANGE), (LPARAM)window);
			InvalidateRect(window, NULL, FALSE);
			return(0);
		}

		case LB_GETTOPINDEX:
			return(data->ListBox.topIndex);

		case LB_GETSELCOUNT: {
			ArrayList<int> * sel_states = data->ListBox.selStates;
			if (sel_states == NULL) {
				return(0);
			}
			int count = sel_states->length();
			int selected = 0;
			int total = 0;
			for (int i = 0; i < count; i++) {
				sel_states->get(selected, i);
				if (selected) {
					total++;
				}
			}
			return(total);
		}

		case LB_GETSELITEMS: {
			ArrayList<int> * sel_states = data->ListBox.selStates;
			int selected = 0;
			int total = 0;
			if (sel_states == NULL) {
				return(0);
			}
			int * out = (int *)lparam;
			int max = (int)wparam;
			for (int i = 0; i < sel_states->length(); i++) {
				sel_states->get(selected, i);
				if (selected) {
					out[total++] = i;
				}
				if (total >= max) {
					break;
				}
			}
			return(total);
		}

		case LB_GETSEL: {
			int selected = 0;
			ArrayList<int> * sel_states = data->ListBox.selStates;
			if (sel_states == NULL) {
				return(0);
			}
			if ((int)wparam >= sel_states->length()) {
				return(0);
			}
			sel_states->get(selected, (int)wparam);
			return(selected);
		}

		case LB_SETCURSEL: {
			int index = (int)wparam;
			if ((int)wparam >= -1 && index < SendMessage(window, LB_GETCOUNT, 0, 0)) {
				if (data->ListBox.curSel != -1) {
					SendMessage(window, LB_SETSEL, 0, data->ListBox.curSel);
				}
				data->ListBox.curSel = index;
				if (index != -1) {
					SendMessage(window, LB_SETSEL, TRUE, index);
				}
			}
			HWND owner = GetParent(window);
			SendMessage(owner, WM_COMMAND, MAKEWPARAM(GetWindowLong(window, GWL_ID), LBN_SELCHANGE), (LPARAM)window);
			InvalidateRect(window, NULL, FALSE);
			return(0);
		}

		case LB_GETCURSEL:
			return(data->ListBox.curSel);

		case LB_GETITEMRECT: {
			int index = (int)wparam;
			if (index < data->ListBox.topIndex) {
				return(-1);
			}
			if (index >= SendMessage(window, LB_GETCOUNT, 0, 0)) {
				return(-1);
			}
			int item_height = SendMessage(window, LB_GETITEMHEIGHT, 0, 0);
			if (index - data->ListBox.topIndex > (client_rect.bottom - client_rect.top) / item_height) {
				return(-1);
			}
			RECT * out = (RECT *)lparam;
			int relative = index - data->ListBox.topIndex;
			out->top = relative * item_height;
			out->bottom = out->top + item_height;
			out->left = client_rect.left;
			out->right = client_rect.right - client_rect.left;
			return(0);
		}

		case WM_LBUTTONDBLCLK:
			PostMessage(parent, WM_COMMAND, MAKEWPARAM(GetWindowLong(window, GWL_ID), LBN_DBLCLK), (LPARAM)window);
			return(0);

		case WM_LBUTTONDOWN: {
			int top = SendMessage(window, LB_GETTOPINDEX, 0, 0);
			int item_height = SendMessage(window, LB_GETITEMHEIGHT, 0, 0);
			int index = top + (int)HIWORD(lparam) / item_height;
			if (index >= SendMessage(window, LB_GETCOUNT, 0, 0)) {
				return(0);
			}
			LONG style = GetWindowLong(window, GWL_STYLE);
			SetFocus(window);
			LRESULT paint_disabled = SendMessage(window, OD_DISABLEPAINT, 0, TRUE);
			if (style & LBS_MULTIPLESEL) {
				int select = (SendMessage(window, LB_GETSEL, index, 0) == 0);
				VocClass::PlayGlobal(Rule->GenericClick, 1.0f, 0x2000, 0);
				SendMessage(window, LB_SETSEL, select, index);
			} else if (!(style & LBS_NOSEL)) {
				VocClass::PlayGlobal(Rule->GenericClick, 1.0f, 0x2000, 0);
				SendMessage(window, LB_SETCURSEL, index, 0);
			}
			SendMessage(window, OD_DISABLEPAINT, 0, paint_disabled);
			InvalidateRect(window, NULL, FALSE);
			HWND owner = GetParent(window);
			SendMessage(owner, WM_COMMAND, MAKEWPARAM(GetWindowLong(window, GWL_ID), LBN_SELCHANGE), (LPARAM)window);
			return(0);
		}

		case WM_RBUTTONDOWN:
			if (GetWindowLong(window, GWL_STYLE) & LBS_MULTIPLESEL) {
				SendMessage(window, LB_SETSEL, 0, -1);
				SendMessage(window, LB_SETCURSEL, (WPARAM)-1, 0);
				HWND owner = GetParent(window);
				SendMessage(owner, WM_COMMAND, MAKEWPARAM(GetWindowLong(window, GWL_ID), LBN_SELCHANGE), (LPARAM)window);
				InvalidateRect(window, NULL, FALSE);
				return(0);
			}
			break;

		case OD_SETCOLOR: {
			ArrayList<int> * row_colors = data->ListBox.rowColors;
			if (row_colors == NULL) {
				row_colors = new ArrayList<int>;
				data->ListBox.rowColors = row_colors;
			}
			int index = (int)wparam;
			if (index >= row_colors->length()) {
				int blank = -1;
				row_colors->setSize(index + 1, blank);
			}
			int color = (int)lparam;
			row_colors->replace(color, index);
			InvalidateRect(window, NULL, FALSE);
			break;
		}

		case WM_USER + 181:
		case WM_USER + 183:
			wide_messages = FALSE;
		case WM_USER + 179:
		case WM_USER + 182:
		case WM_USER + 207:
		case LB_GETTEXTLEN: {
			call_default = false;
			if (lparam && message != LB_GETTEXTLEN && message != WM_USER + 207) {
				if (wide_messages) {
					*(wchar_t *)lparam = 0;
				} else {
					*(char *)lparam = 0;
				}
			}
			result = CallWindowProcA(previous, window, LB_GETITEMDATA, wparam, 0);
			if (result != LB_ERR && result != 0) {
				WinNode * node = (WinNode *)result;
				if (message == WM_USER + 207) {
					result = node->data;
				} else {
					result = wcslen(node->text);
					if (message != LB_GETTEXTLEN) {
						if (wide_messages) {
							wcscpy((wchar_t *)lparam, node->text);
						} else {
							WideToCharString((char *)lparam, node->text, -1);
						}
					}
				}
			}
			if (result < 0) {
				result = 0;
			}
			break;
		}

		case WM_USER + 232: {
			int x = LOWORD(lparam);
			int y = HIWORD(lparam);
			index = -1;
			if (x >= 0 && y >= 0 && x < client_rect.right && y < client_rect.bottom) {
				int item_height = SendMessage(window, LB_GETITEMHEIGHT, 0, 0);
				int count = SendMessage(window, LB_GETCOUNT, 0, 0);
				index = y / item_height + data->ListBox.topIndex;
				if (index < 0 || index > count - 1) return -1;
			}
			return index;
		}

		case WM_USER + 239:
			return (LRESULT)data->attachedWindow;

		case WM_SIZE: {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (reinterpret_cast<INT_PTR>(data->attachedWindow) > 1) {
#else
			if ((int)data->attachedWindow > 1) {
#endif
				parent = GetParent(window);
				RECT parent_display;
				Get_Display_Rect(parent, &parent_display);
				Rect win_display;
				Get_Display_Rect(window, (LPRECT)&win_display);
				MoveWindow(data->attachedWindow, win_display.Width - parent_display.left, win_display.Y - parent_display.top, scrollbar_width, win_display.Height - win_display.Y, TRUE);
			}
			Surface * surface = data->cachedSurface;
			if (surface != NULL) {
				if ((unsigned short)lparam != surface->Get_Width() || HIWORD(lparam) != surface->Get_Height()) {
					On_WM_NCDESTROY(window);
				}
			}
			break;
		}

		case WM_SETFONT: {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Set_List_Box_Font_Height(window, data->Font);
#else
			HDC dc = GetDC(window);
			TEXTMETRIC tm;
			GetTextMetrics(dc, &tm);
			ReleaseDC(window, dc);
			SendMessage(window, LB_SETITEMHEIGHT, (WPARAM)-1, (unsigned short)(LOWORD(tm.tmHeight) + 2));
#endif
			data->font = (HFONT)wparam;
			return(0);
		}

		case WM_ERASEBKGND:
			return(0);

		case WM_PAINT: {
			call_default = false;
			BitFont * font = data->Font;
#if defined(YR_X64_DX11)
			RECT pending{};
			const bool update = GetUpdateRect(window, &pending, FALSE) != FALSE;
			auto drawList = [&](YR::Display::MenuPaint *paint) {
			if (paint) {
				auto *owner = Find_Data(parent);
				RECT parentRect{};
				Get_Display_Rect(parent, &parentRect);
				auto *background = data->cachedSurface ? data->cachedSurface : owner ? owner->cachedSurface : nullptr;
				const POINT position = data->cachedSurface ? POINT{ControlInsetPx, ControlInsetPx}
					: POINT{content_rect.X - parentRect.left, content_rect.Y - parentRect.top};
				RECT outer = YR::Display::Menu_Rect(content_rect);
				YR::Display::Menu_Image(*paint, outer, background, false, {content_rect.Width, content_rect.Height},
					position, data->cachedSurface ? -1 : data->alpha);
				InflateRect(&outer, 2, 2);
				YR::Display::Menu_Bevel(*paint, outer);
			} else {
#endif
			CopyDimmedBackground(content_rect, window, data->alpha);
			DrawBeveledBorder(*AlternateSurface, content_rect, 2, -1);
#if defined(YR_X64_DX11)
			}
#endif
			int fill_color = ODColorToHiColor(OD_CONTROL_COLOR(ListSelection, ListSelectionFillColor));
#if defined(YR_X64_DX11)
			if (update) {
#else
			RECT update_rect;
			if (GetUpdateRect(window, &update_rect, FALSE)) {
#endif
				int count = SendMessage(window, LB_GETCOUNT, 0, 0);
				LONG style = GetWindowLong(window, GWL_STYLE);
				int index = SendMessage(window, LB_GETTOPINDEX, 0, 0);
				while (index < count) {
					RECT item_rect;
					if (SendMessage(window, LB_GETITEMRECT, index, (LPARAM)&item_rect) != -1) {
						if (client_rect.top + item_rect.bottom > client_rect.bottom) {
							break;
						}
						wchar_t string[512];
						Get_Item_Text(window, index, string, 512);
						ArrayList<ColumnData> * columns = data->ListBox.columns;
						if (columns != NULL) {
#if defined(YR_X64_DX11)
							int occupied = item_rect.left + display_rect.left;
							int selected = -1;
#endif
							if (SendMessage(window, LB_GETSEL, index, 0) > 0) {
								Rect fill;
								fill.X = item_rect.left + display_rect.left;
								fill.Y = item_rect.top + display_rect.top;
								fill.Width = item_rect.right - item_rect.left;
								fill.Height = item_rect.bottom - item_rect.top;
#if defined(YR_X64_DX11)
								if (paint) {
									selected = fill_color & 0xffff;
									paint->Fill(YR::Display::Menu_Rect(fill), fill_color);
								}
								else
#endif
								AlternateSurface->Fill_Rect(fill, fill_color);
							}
							ColumnData * column = NULL;
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
							HDC dc = GetDC(window);
#endif
							for (int col = 0; col < columns->length(); ++col) {
								columns->getPointer(&column, col);
								CellData * cell;
								if (!column->cells.getPointer(&cell, index) || cell == NULL || cell->type == CellData::INVALID) {
									continue;
								}
								if (cell->type == CellData::TEXT || cell->type == CellData::PRIMARY) {
									Rect area((display_rect.left + item_rect.left) + column->xPos, item_rect.top + display_rect.top, item_rect.right - item_rect.left, item_rect.bottom - item_rect.top);
									if (cell->type == CellData::TEXT) {
										wcscpy(string, cell->string.get());
									} else if (cell->type == CellData::PRIMARY) {
										Get_Item_Text(window, index, string, 0x200);
									}
									int color = cell->color;
									if (color == -1) {
										color = OD_CONTROL_COLOR(List, PrimaryTextColor);
									}
									if (style & WS_DISABLED) {
										color = OD_CONTROL_COLOR(ListDisabled, DisabledTextColor);
									}
									if (column->width) {
										area.Width = column->width;
									}
									int limit = area.Width;
									if (limit == 0) {
										limit = 0xffff;
									}
									int room = display_rect.right - limit - item_rect.left - display_rect.left - column->xPos;
									if (room < 0) limit += room;
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
									SendMessageA(window, OD_RESTOREDC, 0, (LPARAM)dc);
#endif
									Point2D dim;
									int length = wcslen(string);
									font->GetTextDimension(string, &dim.X, &dim.Y, 0);
									while (length && dim.X > limit) {
										length--;
										string[length] = 0;
										wcscat(string, L"...");
										font->GetTextDimension(string, &dim.X, &dim.Y, 0);
									}
#if defined(YR_X64_DX11)
									const int advance =
#endif
									PrintTextFixedLength(color, font, area, string, wcslen(string), 0, 0, 0, 0);
#if defined(YR_X64_DX11)
									if (paint && advance > 0) occupied = (std::max)(occupied, area.X + advance);
#endif
								} else if (cell->type == CellData::SURFACE) {
									if (cell->surf) {
										height = cell->surf->Get_Height();
										int width = cell->surf->Get_Width();
										Rect image(column->xPos + item_rect.left + display_rect.left, (item_rect.bottom - item_rect.top - height) / 2 + item_rect.top + display_rect.top, width, height);
#if defined(YR_X64_DX11)
										if (paint) {
											occupied = (std::max)(occupied, image.X + width);
											YR::Display::Menu_Image(*paint, YR::Display::Menu_Rect(image), cell->surf,
												false, {}, {}, -1, 0, 0xf81f);
										} else
#endif
										SurfaceCache.DrawTrans(image, *AlternateSurface, *cell->surf, DSurface::Build_Hicolor_Pixel(0xff, 0, 0xff));
									}
								} else if (cell->type == CellData::PING) {
									Rect bar;
									bar.X = column->xPos + item_rect.left + display_rect.left;
									bar.Y = item_rect.top + display_rect.top;
									bar.Width = 32;
									bar.Height = 12;
									int ping = cell->pingtime;
									int color;
									if (ping < 0) {
										color = DSurface::Build_Hicolor_Pixel(0, 0, 0xc0);
										ping = 1000;
									} else if (ping < 300) {
										color = DSurface::Build_Hicolor_Pixel(0, 0xc0, 0);
									} else if (ping < 500) {
										color = DSurface::Build_Hicolor_Pixel(0xc0, 0xc0, 0);
									} else {
										color = DSurface::Build_Hicolor_Pixel(0xc0, 0, 0);
									}
#if defined(YR_X64_DX11)
									if (paint) {
										// The ends blend with the row. Overlapping custom
										// columns need the exact already-painted destination.
										if (bar.X < occupied || bar.Height > item_rect.bottom - item_rect.top
											|| ping > 1000 || bar.X + bar.Width > display_rect.left + item_rect.right) {
											paint->failed = true;
											return;
										}
										paint->Ping({bar.X, bar.Y}, (ping << 16) / 1000, color, selected);
										occupied = bar.X + bar.Width;
									} else
#endif
									BlendGradientRect(bar, *AlternateSurface, color, (ping << 16) / 1000);
								}
							}
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
							ReleaseDC(window, dc);
#endif
						} else {
							ArrayList<int> * row_colors = data->ListBox.rowColors;
							int text_color;
							int value;
							if (row_colors == NULL || !row_colors->get(value, index) || value == -1) {
								text_color = OD_CONTROL_COLOR(List, PrimaryTextColor);
							} else {
								text_color = value;
							}
							if ((style & WS_DISABLED) != 0) text_color = OD_CONTROL_COLOR(ListDisabled, DisabledTextColor);
							if (SendMessage(window, LB_GETSEL, index, 0) > 0) {
								Rect fill;
								fill.X = item_rect.left + display_rect.left;
								fill.Y = item_rect.top + display_rect.top;
								fill.Width = item_rect.right - item_rect.left;
								fill.Height = item_rect.bottom - item_rect.top;
#if defined(YR_X64_DX11)
								if (paint) paint->Fill(YR::Display::Menu_Rect(fill), fill_color);
								else
#endif
								AlternateSurface->Fill_Rect(fill, fill_color);
							}
							Rect text_rect;
							text_rect.X = item_rect.left + display_rect.left + 2;
							text_rect.Y = display_rect.top + item_rect.top;
							text_rect.Width = item_rect.right - item_rect.left;
							text_rect.Height = item_rect.bottom - item_rect.top;
							PrintTextFixedLength(text_color, font, text_rect, string, wcslen(string), 0, 0, NULL, 0);
						}
					}
					++index;
				}
#if !defined(YR_X64_DX11)
				ValidateRect(window, &update_rect);
				if (data->attachedWindow != NULL) InvalidateRect(data->attachedWindow, NULL, FALSE);
#endif
			}
#if defined(YR_X64_DX11)
			};
			if (!Try_Menu_Paint(window, Menu_Paint_Dialog(window), AlternateSurface,
				[&](YR::Display::MenuPaint &paint) { drawList(&paint); })) drawList(nullptr);
			if (update) {
				ValidateRect(window, &pending);
				if (data->attachedWindow) InvalidateRect(data->attachedWindow, NULL, FALSE);
			}
#endif
			break;
		}

		case WM_VSCROLL: {
			call_default = false;
			LRESULT position = SendMessage(data->attachedWindow, SBM_GETPOS, 0, 0);
			if (position != SendMessage(window, LB_GETTOPINDEX, 0, 0)) {
				SendMessage(window, LB_SETTOPINDEX, position, 0);
			}
			break;
		}

		case LB_DELETESTRING: {
			ArrayList<int> * list = data->ListBox.rowColors;
			if (list != NULL && list->length() > (int)wparam) {
				list->remove((int)wparam);
			}
			list = data->ListBox.selStates;
			if (list != NULL && list->length() > (int)wparam) {
				list->remove((int)wparam);
			}
			ArrayList<ColumnData> * columns = data->ListBox.columns;
			if (columns != NULL) {
				ColumnData * column = NULL;
				for (int col = 0; col < columns->length(); col++) {
					columns->getPointer(&column, col);
					column->cells.remove((int)wparam);
				}
			}
			break;
		}

		case WM_NCDESTROY:
		case LB_RESETCONTENT: {
			ArrayList<int> * list = data->ListBox.rowColors;
			delete list;
			list = data->ListBox.selStates;
			delete list;
			data->ListBox.rowColors = 0;
			data->ListBox.selStates = 0;
			data->ListBox.topIndex = 0;
			data->ListBox.curSel = -1;

			ArrayList<ColumnData> * columns = data->ListBox.columns;
			if (columns != NULL) {
				ColumnData * column = NULL;
				for (int col = 0; col < columns->length(); col++) {
					columns->getPointer(&column, col);
					column->cells.clear();
				}
			}

			if (message == WM_NCDESTROY) {
				delete columns;
				data->ListBox.columns = NULL;
			} else {
				HWND owner = GetParent(window);
				SendMessage(owner, WM_COMMAND, MAKEWPARAM(GetWindowLong(window, GWL_ID), LBN_SELCHANGE), (LPARAM)window);
			}
			break;
		}
	}

	if (needs_scrollbar == 1) {
		if (data->attachedWindow == NULL) {
			data->attachedWindow = (HWND)1;
			GetWindowLong(window, GWL_ID);
			parent = GetParent(window);
			RECT parent_display;
			RECT win_display;
			Get_Display_Rect(parent, &parent_display);
			Get_Display_Rect(window, &win_display);
			int x = win_display.left - parent_display.left;
			int y = win_display.top - parent_display.top;
			data->attachedWindow = CreateWindowEx(0, "Scrollbar", NULL, 0x50010001,
				x - scrollbar_width + client_rect.right + 1,
				y + client_rect.top,
				scrollbar_width, win_display.bottom - win_display.top,
				parent, NULL, ProgramInstance, NULL);
			data->scrollBarWidth = scrollbar_width;
			InitializeCtrl(data->attachedWindow, 0);

			WinData * sb_data = NULL;
			Dialogs.getPointer(data->attachedWindow, &sb_data);
			sb_data->ownerWindow = window;
			sb_data->disabled = false;

			SCROLLINFO info;
			info.nMax = max_position;
			info.fMask = SIF_RANGE | SIF_POS;
			info.nMin = 0;
			info.nPos = data->ListBox.topIndex;
			info.cbSize = sizeof(SCROLLINFO);
			SendMessage(data->attachedWindow, SBM_SETSCROLLINFO, 0, (LPARAM)&info);

			SetWindowPos(window, NULL, 0, 0, win_display.right - win_display.left - scrollbar_width, win_display.bottom - win_display.top, SWP_NOMOVE);
			ShowWindow(data->attachedWindow, SW_SHOW);
			BringWindowToTop(data->attachedWindow);
			InvalidateRect(data->attachedWindow, NULL, FALSE);
			UpdateWindow(data->attachedWindow);

			Rect validate_rect;
			validate_rect.X = x;
			validate_rect.Y = y;
			validate_rect.Width = x + client_rect.right + 1;
			validate_rect.Height = client_rect.bottom + y + 1;
			ValidateRect(parent, (const RECT *)&validate_rect);
		}
	} else if (needs_scrollbar == 0 && data->attachedWindow != NULL && !data->paintDisabled) {
		DestroyWindow(data->attachedWindow);
		ODRemoveFromDict(data->attachedWindow, 0);
		data->attachedWindow = NULL;
		data->scrollBarWidth = 0;
		SetWindowPos(window, NULL, 0, 0, client_rect.right - client_rect.left + ControlInsetPx + scrollbar_width + 1, client_rect.bottom - client_rect.top + 2 * ControlInsetPx, SWP_NOMOVE);
		parent = GetParent(window);
		RECT parent_display;
		Get_Display_Rect(parent, &parent_display);
		RECT validate_rect;
		int x = display_rect.left - parent_display.left;
		int y = display_rect.top - parent_display.top;
		validate_rect.left = x - 1;
		validate_rect.top = y - 1;
		validate_rect.right = x + client_rect.right + scrollbar_width;
		validate_rect.bottom = y + client_rect.bottom + 1;
		ValidateRect(parent, &validate_rect);
	}

	if (call_default) {
		result = CallWindowProc(previous, window, message, wparam, lparam);
	}

	if (message == WM_NCDESTROY) {
		ArrayList<int> * row_colors = data->ListBox.rowColors;
		delete row_colors;
		ArrayList<int> * sel_states = data->ListBox.selStates;
		delete sel_states;
	}

	return(result);
}



// SYNTHETIC: GAMEMD 0x00624460
// ??1CellData@OwnerDraw@@QAE@XZ

// TEMPLATE: GAMEMD 0x006244E0
// ?clear@?$ArrayList@UCellData@OwnerDraw@@@@QAEXXZ

// TEMPLATE: GAMEMD 0x006254D0
// ?shrinkVector@?$ArrayList@UColumnData@OwnerDraw@@@@AAEDXZ

#undef OD_CONTROL_COLOR

// TEMPLATE: GAMEMD 0x00625A20
// ?growVector@?$ArrayList@UColumnData@OwnerDraw@@@@AAEDXZ
