// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#pragma once

// WinUser defines LoadString as LoadStringA or LoadStringW.
#undef LoadString
#include "csf.h"

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Missing-label diagnostics need the filename, never a developer's build path.
// Materialize only the basename, including for legacy literal call sites.
struct StringLookupSite
{
	char name[40]{};
	consteval StringLookupSite(const char *path)
	{
		if (!path) return;
		const char *base = path;
		for (const char *p = path; *p; ++p)
			if (*p == '/' || *p == '\\') base = p + 1;
		for (unsigned i = 0; i + 1 < sizeof(name) && base[i]; ++i)
			name[i] = base[i];
	}
};
using StringLookupFile = const StringLookupSite &;
#else
typedef char const * StringLookupFile;
#endif

// The game's localised text, keyed by label; the source file and line of each lookup
// are passed for its error report.
class StringTable
{
	public:
		static CSFString * LastLoadedString;
		static int MaxLabelLen;
		static int LabelCount;
		static int ValueCount;
		static CSFLanguages Language;
		static int IsLoaded;
		static char * FileName;
		static CSFLabel * Labels;
		static wchar_t ** Values;
		static char ** ExtraValues;

		static wchar_t const * LoadString(char const * label, char ** extra, StringLookupFile file, int line);
		static int __fastcall LoadFile(char const * filename);
		static int __fastcall ReadFile(char const * filename);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		static int ReadTable(char const *name, bool archiveFallback);
		static void PublishTable();
#endif
		static CSFLanguage const * __fastcall GetLanguage(CSFLanguages language);
		static char const * __fastcall GetLanguageName(CSFLanguages language);
		static void Unload(void);
};

char * __fastcall FUN_007350C0(wchar_t const * text);
wchar_t * __fastcall Narrow_To_Wide(char const * text);
