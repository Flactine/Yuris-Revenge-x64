// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/player_name.h"
#if defined(YR_X64_DX11)
#include "game/vector_font.h"
#endif
#endif
#include "geometry.h"
#include "rect.h"
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <wchar.h>
#include <windows.h>
#undef LoadString
#include "stringtable.h"

// SYNTHETIC: GAMEMD 0x00734430 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x00734460 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x00734480 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x007344A0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x007344C0 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x007344E0 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x00734500 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x00734540 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x00734570 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x007345A0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x007345D0 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x007345E0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x00734600 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x00734620 SYMBOL
// _$E41

CSFLanguage DAT_00845678[] = {
	{CSF_US, "US", "us", "e"},
	{CSF_UK, "UK", "uk", "e"},
	{CSF_GERMAN, "German", "ge", "g"},
	{CSF_FRENCH, "French", "fr", "f"},
	{CSF_SPANISH, "Spanish", "sp", "s"},
	{CSF_ITALIAN, "Italian", "it", "i"},
	{CSF_JAPANESE, "Japanese", "ja", "j"},
	{CSF_JABBERWOCKIE, "Jabberwockie", "jb", "e"},
	{CSF_KOREAN, "Korean", "ko", "k"},
	{CSF_CHINESE, "Chinese", "ch", "c"},
	{CSF_UNKNOWN, "Unknown", NULL, NULL},
};

// FUNCTION: GAMEMD 0x00734640
CSFLanguage const * __fastcall StringTable::GetLanguage(CSFLanguages language)
{
	for (CSFLanguage const * entry = DAT_00845678; entry->Index != CSF_UNKNOWN; entry++) {
		if (entry->Index == language) {
			return entry;
		}
	}
	return NULL;
}

// FUNCTION: GAMEMD 0x00734670
char const * __fastcall StringTable::GetLanguageName(CSFLanguages language)
{
	CSFLanguage const * entry = GetLanguage(language);
	if (entry) {
		return entry->Name;
	}
	return "unknown";
}

#include "ccfile.h"
#include "session.h"
#include "mapgen.h"

void __cdecl FUN_004068E0(char const * format, ...);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/llf.h"
#include "game/extensions/yrpp_b2_ui.inc"
#include "game/debug_log.h"
#include "game/spawn.h"
#include "rawfile.h"
const wchar_t *AresReleaseNote = nullptr;
#include <memory>

namespace {
struct DynamicHash {
	using is_transparent = void;
	size_t operator()(std::string_view text) const noexcept { return std::hash<std::string_view>{}(text); }
};
unsigned textRevision{};
struct LocalizedText {
	AresCSF::Table Table;
	std::unordered_map<std::string, std::wstring, DynamicHash, std::equal_to<>> Dynamic;
};
LocalizedText &Current_Text()
{
	// LoadString can be called by other translation units' static constructors.
	static LocalizedText text;
	return text;
}

void Load_LLF_Tables(AresCSF::Table &table)
{
	// Probe sparse slots only at language load. CCFileClass resolves loose
	// overrides and MIX entries with the same precedence as binary tables.
	std::unique_ptr<FILE, decltype(&fclose)> log(nullptr, fclose);
	bool attempted = false;
	for (int index = 0; index < 100; ++index) {
		char name[32];
		sprintf_s(name, "stringtable%02d.llf", index);
		CCFileClass input(name);
		if (!input.Is_Available()) continue;
		if (!attempted && !YR::DebugLog::enabled) {
			attempted = true;
			FILE *file = nullptr;
			if (!fopen_s(&file, "YR-LLF.log", "w")) log.reset(file);
		}
		int warnings = 0;
		auto report = [&](int line, std::string_view label, const char *reason) {
			if (++warnings > 100) return;
			char message[AresCSF::MaxLabelBytes + 256];
			sprintf_s(message, "%s(%d) [%.*s] %s\n", name, line, int(label.size()),
				label.empty() ? "" : label.data(), reason);
			if (log) fputs(message, log.get());
			else YR::DebugLog::Message(message);
		};
		if (!input.Open()) {
			report(0, {}, "cannot open file");
			continue;
		}
		const int size = input.Size();
		try {
			std::string bytes;
			if (size > 0) bytes.resize(size);
			if (size < 0 || (size && input.Read(bytes.data(), size) != size)) {
				report(0, {}, "incomplete read, file skipped");
				continue;
			}
			const int applied = YR::LLF::Read(table, bytes, index, report);
			if (YR::DebugLog::enabled) YR::DebugLog::Write("LLF: %s records=%d warnings=%d",name,applied,warnings);
			if (log) fprintf(log.get(), "%s: %d records, %d warnings (first 100 shown)\n", name, applied, warnings);
		} catch (const std::bad_alloc &) {
			report(0, {}, "out of memory, remaining records skipped");
		}
	}
}
}

unsigned AresCSF::TextRevision() { return textRevision; }

const wchar_t *AresCSF::OptionalText(const char *label, const wchar_t *fallback)
{
	auto *entry = Current_Text().Table.Find(label);
	return entry && !entry->Text.empty() ? entry->Text.c_str() : fallback;
}

const wchar_t *AresCSF::CommandText(const char *label, const wchar_t *english, const wchar_t *chinese)
{
	// Stock CSF files need not contain the additional Ares command labels.
	auto &table = Current_Text().Table;
	if (auto *entry = table.Find(label)) return entry->Text.c_str();
	return table.Language == CSF_CHINESE ? chinese : english;
}

int __fastcall StringTable::ReadFile(char const *name)
{
	return ReadTable(name, false);
}

int StringTable::ReadTable(char const *name, bool archiveFallback)
{
	CCFileClass input(name);
	if (archiveFallback) {
		if (!input.Open_Mix_Entry(name)) return 0;
	} else if (!input.Is_Available() || !input.Open()) return 0;
	const int size = input.Size();
	if (size < int(sizeof(CSFHeader))) return 0;
	std::unique_ptr<unsigned char[]> buffer(new unsigned char[size]);
	if (input.Read(buffer.get(), size) != size) return 0;
	auto &table = Current_Text().Table;
	if (!table.Merge({buffer.get(), size_t(size)}, !IsLoaded, archiveFallback)) return 0;
	PublishTable();
	return 1;
}

void StringTable::PublishTable()
{
	++textRevision;
	auto &table = Current_Text().Table;
	AresReleaseNote = table.HasReleaseNote ? table.Find("TXT_RELEASE_NOTE")->Text.c_str() : nullptr;
	LabelCount = table.Count();
	ValueCount = table.Values;
	MaxLabelLen = table.Longest;
	Language = static_cast<CSFLanguages>(table.Language);
}

int __fastcall StringTable::LoadFile(char const *filename)
{
	if (IsLoaded) return 1;
	if (!filename || !*filename) return 0;
	static std::string original;
	if (filename != original.data()) original = filename;
	FileName = original.data();
	auto base = original;
	const auto dot = base.find_last_of('.');
	const auto slash = base.find_last_of("/\\");
	if (dot != std::string::npos && (slash == std::string::npos || slash < dot)) base.resize(dot);
	base += ".csf";
	if (!ReadFile(base.c_str())) return 0;
	IsLoaded = 1;
	// Loose files and MIX entries share the CCFileClass lookup. Ares 3.0p1
	// assigns priority by number, including sparse tables and neutral files.
	int patches[100], patchCount = 0;
	char name[32];
	const bool client = YR::Spawn::Enabled();
	for (int index = 0; index < 100; ++index) {
		sprintf_s(name, "stringtable%02d.csf", index);
		if (ReadFile(name) && client && RawFileClass(name).Is_Available())
			patches[patchCount++] = index;
	}
	// Only revisit loose patches accepted at startup (at most 100). Resolve
	// shadowed MIX labels highest-number-first so local translations win
	// without retaining a second table or adding lookups to LoadString.
	while (patchCount) {
		sprintf_s(name, "stringtable%02d.csf", patches[--patchCount]);
		ReadTable(name, true);
	}
	// Even stringtable00.llf takes precedence over stringtable99.csf.
	Load_LLF_Tables(Current_Text().Table);
	PublishTable();
	Session.Load_Call_Wait_Strings();
	RandomMapGen.SeedData.Reload_Description();
	return 1;
}

void StringTable::Unload(void)
{
	AresReleaseNote = nullptr;
	++textRevision;
	Current_Text() = LocalizedText{};
	LabelCount = ValueCount = MaxLabelLen = IsLoaded = 0;
	Language = CSF_UNKNOWN;
}
#else
static int Read_CSF_Header(char const * name)
{
	CCFileClass file(name);
	int ok = 0;
	if (file.Is_Available(0) && file.Open()) {
		CSFHeader header;
		if (file.Read(&header, sizeof(header)) == sizeof(header) && header.Signature == CSF_SIGNATURE) {
			StringTable::LabelCount = header.NumLabels;
			StringTable::ValueCount = header.NumValues;
			StringTable::Language = (CSFLanguages)((header.CSFVersion < 2) ? 0 : header.Language);
			ok = 1;
		}
		return ok;
	}
	return 0;
}

// FUNCTION: GAMEMD 0x007346A0
int __fastcall StringTable::LoadFile(char const * filename)
{
	static char csf_name[104];
	if (IsLoaded) {
		return 1;
	}
	if (!filename || !*filename) {
		return 0;
	}
	FileName = (char *)filename;
	IsLoaded = 1;
	MaxLabelLen = 0;
	strcpy(csf_name, filename);
	char * dot = strchr(csf_name, '.');
	if (dot) {
		*dot = '\0';
	}
	strcat(csf_name, ".csf");

	int ok = Read_CSF_Header(csf_name);
	if (!ok || !ValueCount || !LabelCount) {
		return 0;
	}

	Labels = new CSFLabel[LabelCount];
	if (!Labels) {
		return 0;
	}
	memset(Labels, 0, LabelCount * sizeof(CSFLabel));
	Values = new wchar_t *[ValueCount];
	if (!Values) {
		return 0;
	}
	memset(Values, 0, ValueCount * sizeof(wchar_t *));
	ExtraValues = new char *[ValueCount];
	if (!ExtraValues) {
		return 0;
	}
	memset(ExtraValues, 0, ValueCount * sizeof(char *));

	ReadFile(csf_name);
	qsort(Labels, LabelCount, sizeof(CSFLabel), (int (__cdecl *)(const void *, const void *))stricmp);
	FUN_004068E0("MaxLabelLen = %d\n", MaxLabelLen);
	FUN_004068E0("Language: %s\n", GetLanguageName(Language));
	Session.Load_Call_Wait_Strings();
	RandomMapGen.SeedData.Reload_Description();
	return 1;
}

void * DAT_00B1CF8C;

char DAT_00B1BF38[0x1000];
wchar_t DAT_00B17F24[0x1000];

static void Decode_String(wchar_t *string)
{
	for (; *string != 0; string++) {
		*string = ~*string;
	}
}

// FUNCTION: GAMEMD 0x00734990
int __fastcall StringTable::ReadFile(char const *name)
{
	CCFileClass file(name);
	int string_index = 0;
	if (!file.Is_Available() || !file.Open()) {
		return 0;
	}
	CSFHeader header;
	if (file.Read(&header, sizeof(header)) != sizeof(header)) {
		return 0;
	}
	int id;
	int count;
	int length;
	int label = 0;
	while (file.Read(&id, 4) == 4) {
		if (id != CSF_LABEL_SIGNATURE) {
			return 0;
		}
		file.Read(&count, 4);
		file.Read(&length, 4);
		if (length != 0) {
			file.Read(DAT_00B1BF38, length);
		}
		DAT_00B1BF38[length] = 0;
		strcpy(Labels[label].Name, DAT_00B1BF38);
		if (length > MaxLabelLen) {
			MaxLabelLen = length;
		}
		Labels[label].FirstValueIndex = string_index;
		Labels[label].NumValues = count;
		for (int index = 0; index < count; index++) {
			file.Read(&id, 4);
			if (id != CSF_VALUE_SIGNATURE && id != CSF_EXVALUE_SIGNATURE) {
				return 0;
			}
			file.Read(&length, 4);
			if (length != 0) {
				file.Read(DAT_00B17F24, length * 2);
			}
			DAT_00B17F24[length] = 0;
			Decode_String(DAT_00B17F24);
			{
				wchar_t *in = DAT_00B17F24;
				wchar_t previous = 0;
				int line_start = 1;
				wchar_t *out = DAT_00B17F24;
				for (wchar_t c = *in++; c != 0; c = *in++) {
					if (c == ' ') {
						if (previous == c || line_start) {
							continue;
						}
					} else if (c == '\n' || c == '\t') {
						if (previous == ' ') {
							out--;
						}
						*out = c;
						line_start = 1;
						previous = c;
						out++;
						continue;
					}
					*out++ = c;
					previous = c;
					line_start = 0;
				}
				if (previous == ' ') {
					out--;
				}
				*out = 0;
			}
			Values[string_index + index] = (wchar_t *)::operator new((wcslen(DAT_00B17F24) + 1) * sizeof(wchar_t));
			wcscpy(Values[string_index + index], DAT_00B17F24);
			if (id == CSF_EXVALUE_SIGNATURE) {
				file.Read(&length, 4);
				if (length != 0) {
					file.Read(DAT_00B1BF38, length);
				}
				DAT_00B1BF38[length] = 0;
				if (length != 0) {
					ExtraValues[string_index + index] = (char *)::operator new(length + 1);
					strcpy(ExtraValues[string_index + index], DAT_00B1BF38);
				}
			}
		}
		label++;
		string_index += count;
	}
	return 1;
}

// FUNCTION: GAMEMD 0x00734D30
void StringTable::Unload(void)
{
	void ** node;
	while ((node = (void **)DAT_00B1CF8C) != NULL) {
		DAT_00B1CF8C = *node;
		delete node;
	}
	DAT_00B1CF8C = NULL;

	if (Values) {
		for (int i = 0; i < ValueCount; i++) {
			if (Values[i]) {
				delete Values[i];
			}
		}
		delete Values;
		Values = NULL;
	}
	if (ExtraValues) {
		for (int i = 0; i < ValueCount; i++) {
			if (ExtraValues[i]) {
				delete ExtraValues[i];
			}
		}
		delete ExtraValues;
		ExtraValues = NULL;
	}
	if (Labels) {
		delete Labels;
		Labels = NULL;
	}
	CSFString * string = LastLoadedString;
	while (string) {
		CSFString * previous = string->PreviousEntry;
		delete string;
		string = previous;
	}
	LastLoadedString = NULL;
	IsLoaded = 0;
}

#endif

// FUNCTION: GAMEMD 0x00734E30
int __fastcall Is_Narrow_Text(wchar_t const * text)
{
	while (*text) {
		if (*text++ > 0xFF) {
			return 0;
		}
	}
	return 1;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace GameExtensions::Battle {
// Do not intern failed requests or dynamic NOSTR literals in the CSF cache.
// The returned text is borrowed only for this synchronous drawing call.
const wchar_t* ExistingLabel(const char* key) {
    if (!StringTable::IsLoaded || !key || !*key || strnlen(key,32)>=32 ||
        !strncmp(key,"NOSTR:",6) || !Current_Text().Table.Find(key)) return nullptr;
    return StringTable::LoadString(key,nullptr,__FILE__,__LINE__);
}
}
#endif

// FUNCTION: GAMEMD 0x00734E60
wchar_t const * StringTable::LoadString(char const * label, char ** extra, StringLookupFile file, int line)
{
	if (extra) {
		*extra = NULL;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!label) return L"";
	auto &text = Current_Text();
	const bool literal = !strncmp(label, "NOSTR:", 6);
	if (!literal) {
		if (!IsLoaded) return L"***FATAL*** String Manager failed to initilaized properly";
		if (auto *entry = text.Table.Find(label)) {
			if (extra && !entry->Extra.empty()) *extra = entry->Extra.data();
			const bool preserve = !extra && entry->original && GameExtensions::Battle::LocalUI::Flag(YR_B_UI_CSF_SPACES);
#if defined(YR_X64_DX11)
			if (YR::Text::RichTextEnabled()) {
				if (!entry->prepared) {
					// Keep previously handed-out strings and both spacing modes valid.
					auto compile = [](const std::wstring& source, auto& target) {
						if (source.find(L'[') == std::wstring::npos) return;
						auto value = source;
						YR::Text::CompileCsf(value);
						if (value.size() < source.size())
							target = std::make_shared<const std::wstring>(std::move(value));
					};
					compile(entry->Text,entry->styled);
					if (entry->original) compile(*entry->original,entry->styledOriginal);
					entry->prepared = true;
				}
				if (preserve && entry->styledOriginal) {
					entry->borrowed = true;
					return entry->styledOriginal->c_str();
				}
				if (!preserve && entry->styled) return entry->styled->c_str();
			}
#endif
			return preserve ? entry->BorrowOriginal() : entry->Text.c_str();
		}
	}
	// Literal casing matters. Keep a stable address for type names, including
	// NoInit restoration, and log each missing label at most once per load.
	const std::string_view key(label, strnlen(label, literal ? 31 : 245));
	auto found = text.Dynamic.find(key);
	if (found != text.Dynamic.end()) return found->second.c_str();
	if (text.Dynamic.size() >= AresCSF::Table::Limit) return L"";
	const auto bytes = literal ? key.substr(6) : key;
	wchar_t wide[246]{};
	const int length = YR::Unicode::Decode(bytes.data(), int(bytes.size()), wide, 245);
	std::wstring value(wide, length);
	if (!literal) {
		value = L"MISSING:'" + value + L"'";
		FUN_004068E0("***NO_STRING*** '%s' -> file:%s line:%d\n", label, file.name, line);
	}
	return text.Dynamic.emplace(std::string(key), std::move(value)).first->second.c_str();
#else
	if (!Labels) {
		return L"***FATAL*** String Manager failed to initilaized properly";
	}
	CSFLabel * found = (CSFLabel *)bsearch(label, Labels, LabelCount, sizeof(CSFLabel), (int (__cdecl *)(const void *, const void *))stricmp);
	if (found) {
		if (extra) {
			*extra = ExtraValues[found->FirstValueIndex];
		}
		return Values[found->FirstValueIndex];
	}
	CSFString * string = new CSFString;
	swprintf(string->Text, L"MISSING:\'%hs\'", label, file, line);
	FUN_004068E0("***NO_STRING*** '%s' -> file:%s line:%d\n", label, file, line);
	string->PreviousEntry = LastLoadedString;
	LastLoadedString = string;
	return string->Text;
#endif
}

// FUNCTION: GAMEMD 0x00734F20
int Is_Language_English(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto *language = StringTable::GetLanguage(StringTable::Language);
	char const *letter = language ? language->Letter : nullptr;
#else
	char const * letter = DAT_00845678[StringTable::Language].Letter;
#endif
	if (!letter) {
		return 1;
	}
	return stricmp(letter, "e") == 0;
}

int DAT_00B1CF84;
int DAT_00B1CF60;

// FUNCTION: GAMEMD 0x00734F50
void __fastcall FUN_00734F50(int value)
{
	if (DAT_00B1CF84 != value) {
		StringTable::Unload();
		DAT_00B1CF84 = value;
		StringTable::LoadFile(StringTable::FileName);
	}
}

// FUNCTION: GAMEMD 0x00734F80
void __fastcall FUN_00734F80(int value)
{
	if (DAT_00B1CF60 != value) {
		StringTable::Unload();
		DAT_00B1CF60 = value;
		StringTable::LoadFile(StringTable::FileName);
	}
}

// FUNCTION: GAMEMD 0x00734FB0
int FUN_00734FB0(void)
{
	return DAT_00B1CF84;
}

// FUNCTION: GAMEMD 0x00734FC0
int FUN_00734FC0(void)
{
	return DAT_00B1CF60;
}

// FUNCTION: GAMEMD 0x00734FD0
int FUN_00734FD0(void)
{
	return StringTable::IsLoaded;
}

// FUNCTION: GAMEMD 0x00734FE0
int __fastcall Wide_Message_Box(HWND window, wchar_t const * text, wchar_t const * caption, UINT type)
{
	char text_buffer[0x1400];
	char caption_buffer[0x800];
	WideCharToMultiByte(0, 0, text, -1, text_buffer, sizeof(text_buffer), 0, 0);
	WideCharToMultiByte(0, 0, caption, -1, caption_buffer, sizeof(caption_buffer), 0, 0);
	return MessageBoxA(window, text_buffer, caption_buffer, type);
}

// FUNCTION: GAMEMD 0x00735060
void __fastcall FUN_00735060(wchar_t * dest, char const * src, int max)
{
	while (*src && max) {
		*dest++ = (unsigned char)*src++;
		if (max != -1) {
			max--;
		}
	}
	*dest = 0;
}

// FUNCTION: GAMEMD 0x00735090
void __fastcall WideToCharString(char * dest, wchar_t const * src, int max)
{
	while (*src && max) {
		*dest++ = (char)*src++;
		if (max != -1) {
			max--;
		}
	}
	*dest = 0;
}

char DAT_00B0FE94[8][0x400];
wchar_t DAT_00B13F24[8][0x400];
int DAT_00B1CF90;
int DAT_00B1CF94;

// FUNCTION: GAMEMD 0x007350C0
char * __fastcall FUN_007350C0(wchar_t const * text)
{
	if (!text) {
		return NULL;
	}
	char * buffer = DAT_00B0FE94[DAT_00B1CF90];
	WideToCharString(buffer, text, 0x400);
	buffer[0x3FF] = 0;
	DAT_00B1CF90 = (DAT_00B1CF90 + 1) & 7;
	return buffer;
}

// FUNCTION: GAMEMD 0x00735120
wchar_t * __fastcall Narrow_To_Wide(char const * text)
{
	if (!text) {
		return NULL;
	}
	wchar_t * buffer = DAT_00B13F24[DAT_00B1CF94];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (YR::PlayerName::local.Matches(text)) {
		wcscpy_s(DAT_00B13F24[DAT_00B1CF94], YR::PlayerName::local.display);
	} else if (!YR::Unicode::Decode(text, -1, buffer, 0x400)) {
		FUN_00735060(buffer, text, 0x3ff);
	}
#else
	FUN_00735060(buffer, text, 0x400);
#endif
	buffer[0x3FF] = 0;
	DAT_00B1CF94 = (DAT_00B1CF94 + 1) & 7;
	return buffer;
}

CSFLanguages StringTable::Language = CSF_UNKNOWN;
int StringTable::MaxLabelLen;
char * StringTable::FileName;
int StringTable::LabelCount;
int StringTable::ValueCount;
CSFLabel * StringTable::Labels;
wchar_t ** StringTable::Values;
char ** StringTable::ExtraValues;
int StringTable::IsLoaded;
CSFString * StringTable::LastLoadedString;
