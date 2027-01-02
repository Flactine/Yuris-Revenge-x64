// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include "rect.h"

#include "ccfile.h"

#include "_mixfile.h"
#include "assert.h"
#include "cd.h"
#include "mixfile.h"
#include "wstring.h"

#include <new>
#include <math.h>

#ifdef YR_MODERN_BUILD
#include <cstdint>
#if defined(_WIN64)
#include "game/extensions/archive_file.h"
#include "game/extensions/resource_files.h"
#endif
#endif

// SYNTHETIC: GAMEMD 0x004739D0 SYMBOL
// _$E2

// FUNCTION: GAMEMD 0x004739F0
CCFileClass::CCFileClass(char const * filename) :
	Position(0)
{
	Availability = 0;
	CDFileClass::Set_Name(filename);
}

// FUNCTION: GAMEMD 0x00473A30
CCFileClass::CCFileClass(Wstring const & filename) :
	Position(0)
{
	Availability = 0;
	char const * name = filename.text();
	Availability = 0;
	CDFileClass::Set_Name(name);
}

// FUNCTION: GAMEMD 0x00473A80
CCFileClass::CCFileClass(void) :
	Position(0)
{
	Availability = 0;
}

// FUNCTION: GAMEMD 0x00473AB0
void CCFileClass::Error(int, int, char const *)
{
	if (!SkipCDCheck) {
		CD().Force_Available(CD::Get_Required_Disk());
	}
}

// FUNCTION: GAMEMD 0x00473AE0
int CCFileClass::Write(void const * buffer, int size)
{
	if (Is_Resident()) {
		Error(13, false, File_Name());
	}
	return(BASECLASS::Write(buffer, size));
}

// FUNCTION: GAMEMD 0x00473B10
int CCFileClass::Read(void * buffer, int size)
{
	bool opened = false;

	if (!Is_Open()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// A one-shot whole-file read closes immediately. Let the provider
		// copy verified bytes directly, preserving the normal loose override.
		if (auto resolve=GameExtensions::LooseAssets::resolve; resolve && buffer && size>0 && size<=YR_RESOURCE_LIMIT) {
			const int n=resolve(File_Name(),nullptr,0);
			if (n==-size && GameExtensions::LooseAssets::CanPreload() &&
				!BASECLASS::Is_Available() && resolve(File_Name(),buffer,size)==size) return size;
		}
#endif
		if (Open()) {
			opened = true;
		}
	}

	if (Is_Resident()) {
		int maximum = Data.Get_Size() - Position;
		size = maximum < size ? maximum : size;
		if (size) {
			memmove(buffer, (char *)Data + Position, size);
			Position += size;
		}
		if (opened) Close();
		return(size);
	}

	int s = BASECLASS::Read(buffer, size);
	if (opened) Close();
	return(s);
}

// FUNCTION: GAMEMD 0x00473BA0
int CCFileClass::Seek(int pos, int dir)
{
	if (Is_Resident()) {
		switch (dir) {
			case SEEK_END:
				Position = Data.Get_Size();
				break;
			case SEEK_SET:
				Position = 0;
				break;
			case SEEK_CUR:
			default:
				break;
		}
		Position += pos;
		Position = Position < 0 ? 0 : Position;
		Position = Position > Data.Get_Size() ? Data.Get_Size() : Position;
		return(Position);
	}
	return(BASECLASS::Seek(pos, dir));
}

// FUNCTION: GAMEMD 0x00473C00
int CCFileClass::Size(void)
{
	if (Is_Resident()) return(Data.Get_Size());

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!BASECLASS::Is_Open()) {
		if (auto resolve=GameExtensions::LooseAssets::resolve) {
			const auto n=resolve(File_Name(),nullptr,0);
			if (n>0 || (n<0 && !BASECLASS::Is_Available())) return n>0 ? n : -n;
		}
	}
#endif
	if (!BASECLASS::Is_Available()) {
		int length = 0;
		MFCD::Offset(File_Name(), NULL, NULL, NULL, &length);
		return(length);
	}
	return(BASECLASS::Size());
}

// FUNCTION: GAMEMD 0x00473C50
bool CCFileClass::Is_Available(int)
{
	if (Availability == 1) return(true);
	if (Is_Open()) {
		Availability = 1;
		return(true);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (auto resolve=GameExtensions::LooseAssets::resolve; resolve && resolve(File_Name(),nullptr,0)) return true;
#endif
	if (MFCD::Offset(File_Name())) {
		Availability = 1;
		return(true);
	}
	if (BASECLASS::Is_Available()) {
		Availability = 1;
		return(true);
	}
	Availability = 2;
	return(false);
}

// FUNCTION: GAMEMD 0x00473CD0
bool CCFileClass::Is_Open(void) const
{
	if (Is_Resident()) return(true);
	return(BASECLASS::Is_Open());
}

// FUNCTION: GAMEMD 0x00473CE0
void CCFileClass::Close(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Data=::Buffer();
#else
	new(&Data) ::Buffer;
#endif
	Position = 0;
	BASECLASS::Close();
}

// FUNCTION: GAMEMD 0x00473D10
int CCFileClass::Open(int rights)
{
	Close();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	bool triedLoose=false;
	bool archiveCandidate=false;
	if (rights==READ) {
		if (auto resolve=GameExtensions::LooseAssets::resolve) {
			const int n=resolve(File_Name(),nullptr,0);
			if (n<0 && BASECLASS::Is_Available()) {
				if (BASECLASS::Open(rights)) return true;
				BASECLASS::Close();
				triedLoose=true;
			}
			if (n!=0 && n>=-YR_RESOURCE_LIMIT && n<=YR_RESOURCE_LIMIT) {
				archiveCandidate=true;
				const auto bytes=n>0 ? n : -n;
				// Buffer owns the copy. An open stream survives DLL unload.
				try { new(&Data) ::Buffer(bytes); }
				catch (...) { new(&Data) ::Buffer; }
				if (Data.Get_Buffer() && resolve(File_Name(),Data.Get_Buffer(),bytes)==bytes) return true;
				Data=::Buffer();
			}
		}
	}
	// A failed loose open must not mask the package or native MIX stream.
	if (!triedLoose && ((rights & WRITE) || BASECLASS::Is_Available())) {
		if (BASECLASS::Open(rights)) return true;
		if (!archiveCandidate) return false;
		BASECLASS::Close();
	}
#else
	if ((rights & WRITE) || BASECLASS::Is_Available()) {
		return(BASECLASS::Open(rights));
	}
#endif

	MFCD * mixfile = NULL;
	void * pointer = NULL;
	int length = 0;
	int start = 0;
	if (MFCD::Offset(File_Name(), &pointer, &mixfile, &start, &length)) {
		if (pointer == NULL && mixfile != NULL) {
			if (Open(mixfile->Filename, READ)) {
				char * dupfile = strdup(File_Name());
				Searching(false);
				Set_Name(dupfile);
				Searching(true);
				Bias(0);
				Bias(start, length);
				Seek(0, SEEK_SET);
				free(dupfile);
				return(true);
			}
			return(false);
		} else {
			new (&Data) ::Buffer(pointer, length);
			Position = 0;
		}
	} else {
		return(BASECLASS::Open(rights));
	}
	return(true);
}

#ifdef YR_MODERN_BUILD
bool CCFileClass::Open_Mix_Entry(char const * filename)
{
	Close();
	Set_Name(filename);

	MixFileClass * mix = nullptr;
	void * resident = nullptr;
	int offset = 0;
	int length = 0;
	if (!MixFileClass::Offset(filename, &resident, &mix, &offset, &length) || length < 0) {
		return false;
	}

	if (resident != nullptr) {
		new (&Data) ::Buffer(resident, length);
		return true;
	}
	if (!Open(mix->Filename, READ)) return false;

	// The MIX directory records a physical offset. A nested archive may
	// already have a bias, so first locate the entry within this archive.
	const auto start = static_cast<std::int64_t>(offset) - BiasStart;
	const auto archiveSize = Size();
	if (start <= 0 || start > archiveSize || length > archiveSize - start) {
		Close();
		return false;
	}
	if (Is_Resident()) {
		auto* startOfArchive = static_cast<char*>(Data.Get_Buffer());
		new (&Data) ::Buffer(startOfArchive + start, length);
		Position = 0;
	} else {
		Bias(static_cast<int>(start), length);
	}
	return true;
}
#endif

// FUNCTION: GAMEMD 0x00473E50
unsigned int CCFileClass::Get_Date_Time(void)
{
	unsigned int datetime;
	MFCD * mixfile = NULL;

	datetime = BASECLASS::Get_Date_Time();

	if (!datetime) {
		if (MFCD::Offset(File_Name(), NULL, &mixfile, NULL, NULL)) {
			return(CCFileClass(mixfile->Filename).Get_Date_Time());
		}
	}

	return(datetime);
}

// FUNCTION: GAMEMD 0x00473F00
bool CCFileClass::Set_Date_Time(unsigned int datetime)
{
	bool status;
	MFCD * mixfile = NULL;

	status = BASECLASS::Set_Date_Time(datetime);

	if (!status) {
		if (MFCD::Offset(File_Name(), NULL, &mixfile, NULL, NULL)) {
			return(CCFileClass(mixfile->Filename).Set_Date_Time(datetime));
		}
	}

	return(status);
}

// FUNCTION: GAMEMD 0x00473FC0
char const * CCFileClass::Set_Name(char const * filename)
{
	Availability = 0;
	return(CDFileClass::Set_Name(filename));
}
