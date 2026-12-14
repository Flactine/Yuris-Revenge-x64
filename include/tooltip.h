// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once

#include "index.h"
#include "noinit.h"
#include "rect.h"
#include "vector.h"
#include "win.h"

class ToolTip
{
public:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ToolTip(void) : ID(0), Region(0, 0, 0, 0), Text(0), Flag(false), OnSidebar(false) {}
#else
	ToolTip(void) : ID(0), Region(0, 0, 0, 0), Text(0), Flag(false) {}
#endif
	~ToolTip(void){}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ToolTip(ToolTip const &that) : ID(that.ID), Region(that.Region), Text(that.Text), Flag(that.Flag), OnSidebar(that.OnSidebar) {}
#else
	ToolTip(ToolTip const &that) : ID(that.ID), Region(that.Region), Text(that.Text), Flag(that.Flag) {}
#endif
	ToolTip(NoInitClass const &) {}

	unsigned ID;

	Rect Region;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	char const * Text;
#else
	int Text;
#endif

	bool Flag;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// The region is measured in the sidebar's original layout, which a scaled
	// sidebar maps from the screen like its controls.
	bool OnSidebar;
#endif
};

struct ToolTipText
{
	POINT Pos;
	int TextWidth;
	int TextHeight;
	wchar_t Text[256];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	bool OnSidebar;
#endif
};

class ToolTipManager
{
	public:
		ToolTipManager(HWND window);
		ToolTipManager(NoInitClass const &) {}
		virtual ~ToolTipManager(void);

		void Activate(bool state);

		void Message_Handler(MSG *msg);

		int Get_Timer_Delay(void);
		void Set_Timer_Delay(int delay);

		void Save_Timer_Delay(void);
		void Restore_Timer_Delay(void);

		int Get_Lifetime(void);
		void Set_Lifetime(int lifetime);

		int Get_Count(void);

		bool Add(ToolTip const * tooltip);
		void Remove(unsigned id);

		bool Find(unsigned id, ToolTip * tooltip);

		ToolTip const * Find_From_Pos(Point2D &xy);

		virtual bool Update(ToolTipText *text);
		virtual void Reset(ToolTipText const *text);

		bool Process(void);

		virtual void Draw_Current(bool refresh = false);
		virtual void Draw(const ToolTipText *text);
		virtual const char *ToolTip_Text(int id);

		void Hide(void);
		bool IsToolTipShowing(void);

		void Reset_Current(void)
		{
			if (CurrentToolTip != NULL) {
				Reset(&CurrentToolTipInfo);
			}
		}

		enum {
			TOOLTIP_EVENT = 'TTIP',
			TOOLTIP_DELAY = 1000,
			TOOLTIP_LIFETIME = 10000,
		};

	protected:

		ToolTip const * CurrentToolTip;

		HWND Window;

		bool IsActive;

		POINT LastMousePos;

		ToolTipText CurrentToolTipInfo;

		int ToolTipDelay;

		int SavedToolTipDelay;

		int ToolTipLifetime;

		DynamicVectorClass<ToolTip const *> ToolTips;

		IndexClass<unsigned, ToolTip const *> ToolTipIndex;
};
