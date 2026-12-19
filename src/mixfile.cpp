// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include "rect.h"
#include "mixfile.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include <algorithm>
#include <vector>
#endif
#include "bsearch.h"
#include "buff.h"
#include "ccfile.h"
#include "cd.h"
#include "conquer.h"
#include "crc.h"
#include "data.h"
#include "globals.h"
#include "pk.h"
#include "pkstraw.h"
#include "shastraw.h"
#include "xstraw.h"
#include "blwstraw.h"

// SYNTHETIC: GAMEMD 0x005B3AA0 SYMBOL
// _$E2


struct CacheNode {
	CacheNode * Left;
	CacheNode * Right;
	int Key;
	void * Value;
};

static CacheNode * DAT_00ABF00C = NULL;
void Exit_Process(int code);

#include "msanim.h"


// SYNTHETIC: GAMEMD 0x005B3AC0 SYMBOL
// _$E22
// SYNTHETIC: GAMEMD 0x005B3B10 SYMBOL
// _$E19
List<MixFileClass *> MixFileClass::List;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void MixFileClass::Visit_Zip_Members(int (__cdecl *accept)(const unsigned char*,unsigned))
{
	if (!accept) return;
	// Only at global configuration. A MIX directory can lack file names.
	// Probe signatures through one handle per uncached archive and reuse
	// a 64 KiB read window. Never change the engine's archive cache.
	std::vector<unsigned char> window,payload;
	std::vector<int> order,matches;
	for (auto* mix=List.First();mix && mix->Is_Valid();mix=mix->Next()) {
		if (!mix->HeaderBuffer || mix->DataSize<=0 || mix->Count<=0) continue;
		const auto size=unsigned(mix->DataSize);
		auto valid=[size](const SubBlock& e) {
			return e.Offset>=0 && e.Size>=22 && unsigned(e.Offset)<=size && unsigned(e.Size)<=size-unsigned(e.Offset);
		};
		auto zip=[](const unsigned char* p){return p[0]=='P' && p[1]=='K' && p[2]==3 && p[3]==4;};
		if (mix->Data) {
			for (int i=0;i<mix->Count;++i) {
				const auto& block=mix->HeaderBuffer[i];
				if (!valid(block)) continue;
				auto* bytes=static_cast<const unsigned char*>(mix->Data)+block.Offset;
				if (zip(bytes)) accept(bytes,unsigned(block.Size));
			}
			continue;
		}
		if (!mix->Filename || mix->DataStart<=0) continue;
		CCFileClass file(mix->Filename);
		if (!file.Open(FileClass::READ)) continue;
		const auto base=static_cast<long long>(mix->DataStart)-file.BiasStart;
		if (base<0 || base+size>file.Size()) continue;
		auto read=[&](int offset,unsigned char* dst,int n) {
			const int pos=int(base+offset);
			return file.Seek(pos,SEEK_SET)==pos && file.Read(dst,n)==n;
		};
		// Directories are sorted by file ID, not disk position. Probe
		// adjacent signatures together, then publish in directory order.
		order.clear();
		matches.clear();
		try {
			order.reserve(mix->Count);
			matches.reserve(mix->Count);
		} catch (...) { return; }
		for (int i=0;i<mix->Count;++i) {
			const auto& e=mix->HeaderBuffer[i];
			if (valid(e) && e.Size<=64*1024*1024) order.push_back(i);
		}
		std::sort(order.begin(),order.end(),[&](int a,int b) {
			return mix->HeaderBuffer[a].Offset<mix->HeaderBuffer[b].Offset;
		});
		int begin=0,end=0;
		for (const int i:order) {
			const auto& e=mix->HeaderBuffer[i];
			if (e.Offset<begin || e.Offset+4>end) {
				begin=e.Offset;
				const int n=(std::min)(65536,mix->DataSize-begin);
				try { window.resize(n); } catch (...) { return; }
				if (!read(begin,window.data(),n)) break;
				end=begin+n;
			}
			if (zip(window.data()+(e.Offset-begin))) matches.push_back(i);
		}
		std::sort(matches.begin(),matches.end());
		for (const int i:matches) {
			const auto& e=mix->HeaderBuffer[i];
			try { payload.resize(e.Size); } catch (...) { return; }
			if (read(e.Offset,payload.data(),e.Size) && zip(payload.data()))
				accept(payload.data(),unsigned(e.Size));
		}
	}
}

int MixFileClass::Read_Member(char const* name, void* output, int capacity) const
{
	if (!Filename || !HeaderBuffer || DataStart <= 0 || !name || !output || capacity <= 0) return 0;
	char upper[_MAX_PATH];
	if (strnlen_s(name, sizeof upper) >= sizeof upper) return 0;
	strcpy_s(upper, name);
	_strupr_s(upper);
	CRCEngine crc;
	SubBlock key{crc(upper, strlen(upper)), 0, 0};
	auto* block = Binary_Search<SubBlock>(HeaderBuffer, Count, key);
	if (!block || block->Offset < 0 || block->Size <= 0 || block->Size > capacity ||
		block->Offset > DataSize - block->Size) return 0;
	if (Data) {
		memcpy(output, static_cast<const char*>(Data) + block->Offset, block->Size);
	} else {
		CCFileClass file(Filename);
		if (!file.Open(FileClass::READ)) return 0;
		const auto pos = static_cast<long long>(DataStart) - file.BiasStart + block->Offset;
		if (pos < 0 || pos > file.Size() - block->Size || file.Seek(int(pos), SEEK_SET) != pos ||
			file.Read(output, block->Size) != block->Size) return 0;
	}
	return block->Size;
}
#endif

// FUNCTION: GAMEMD 0x005B3C00
int __cdecl compfunc(void const * ptr1, void const * ptr2)
{
	if (*(int const *)ptr1 < *(int const *)ptr2) return(-1);
	if (*(int const *)ptr1 > *(int const *)ptr2) return(1);
	return(0);
}

// FUNCTION: GAMEMD 0x005B3C20
MixFileClass::MixFileClass(char const * filename, PKey const * key) :
	IsDigest(false),
	IsEncrypted(false),
	IsAllocated(false),
	Filename(NULL),
	Count(0),
	DataSize(0),
	DataStart(0),
	HeaderBuffer(NULL),
	Data(NULL)
{
	if (!CD::Force_Available()) {
		Emergency_Exit();
		Exit_Process(EXIT_FAILURE);
	}

	CCFileClass file(filename);
	Filename = strdup(file.File_Name());
	FileStraw fstraw(file);
	PKStraw pstraw(PKStraw::DECRYPT, CryptRandom);
	Straw * straw = &fstraw;

	if (!file.Is_Available()) return;

	FileHeader fileheader;
	struct {
		short First;
		short Second;
	} alternate;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (straw->Get(&alternate, sizeof(alternate)) != sizeof(alternate)) return;
#else
	straw->Get(&alternate, sizeof(alternate));
#endif

	if (alternate.First == 0) {
		IsDigest = ((alternate.Second & 0x01) != 0);
		IsEncrypted = ((alternate.Second & 0x02) != 0);

		if (IsEncrypted) {
			pstraw.Key(key);
			pstraw.Get_From(&fstraw);
			straw = &pstraw;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (straw->Get(&fileheader, sizeof(fileheader)) != sizeof(fileheader)) return;
#else
		straw->Get(&fileheader, sizeof(fileheader));
#endif

	} else {
		memmove(&fileheader, &alternate, sizeof(alternate));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		constexpr int remaining = sizeof(fileheader) - sizeof(alternate);
		if (straw->Get(reinterpret_cast<char*>(&fileheader) + sizeof(alternate), remaining) != remaining) return;
#else
		straw->Get(((char*)&fileheader)+sizeof(alternate), sizeof(fileheader)-sizeof(alternate));
#endif
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (fileheader.count <= 0) return;
#endif
	Count = fileheader.count;
	DataSize = fileheader.size;
	HeaderBuffer = new SubBlock [Count];
	if (HeaderBuffer == NULL) return;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int indexSize = Count * sizeof(SubBlock);
	if (straw->Get(HeaderBuffer, indexSize) != indexSize) return;
	const int start = file.Seek(0, SEEK_CUR);
	// Some mod archives (including Mental Omega expansions) may
	// underreport the payload. Use the physical extent of this file or
	// nested MIX, without reading or scanning its contents.
	const int length = file.Size();
	if (start < 0 || start >= length) return;
	DataSize = length - start;
	DataStart = start + file.BiasStart;
#else
	straw->Get(HeaderBuffer, Count * sizeof(SubBlock));

	DataStart = file.Seek(0, SEEK_CUR) + file.BiasStart;
#endif

	List.Add_Tail(this);
}

// FUNCTION: GAMEMD 0x005B3E90
bool MixFileClass::Free(char const * filename)
{
	MixFileClass * ptr = Finder(filename);

	if (ptr) {
		ptr->Free();
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x005B3F50
MixFileClass::~MixFileClass(void)
{
	if (Filename) {
		free((char *)Filename);
	}
	if (Data != NULL && IsAllocated) {
		delete [] Data;
		IsAllocated = false;
	}
	Data = NULL;

	if (HeaderBuffer != NULL) {
		delete [] HeaderBuffer;
		HeaderBuffer = NULL;
	}

	Unlink();
}

// FUNCTION: GAMEMD 0x005B3FF0
void CacheTree_Insert(CacheNode * node, CacheNode ** link)
{
	CacheNode * cur = *link;
	if (cur == NULL) {
		*link = node;
		node->Left = NULL;
		node->Right = NULL;
	} else {
		if (cur->Key < node->Key) {
			CacheTree_Insert(node, &cur->Right);
		} else {
			CacheTree_Insert(node, &cur->Left);
		}
	}
}

// FUNCTION: GAMEMD 0x005B4020
CacheNode * CacheTree_Find(int key, CacheNode * node)
{
	while (node) {
		if (node->Key == key && node->Value) return(node);
		node = (node->Key < key) ? node->Right : node->Left;
	}
	return(NULL);
}

// FUNCTION: GAMEMD 0x005B4050
CacheNode * CacheTree_Clear(int key, CacheNode * node)
{
	while (node) {
		if (node->Key == key && node->Value) {
			node->Value = NULL;
			return(node);
		}
		node = (node->Key < key) ? node->Right : node->Left;
	}
	return(node);
}

// FUNCTION: GAMEMD 0x005B4080
void CacheTree_Destroy(CacheNode * node)
{
	if (node) {
		if (node->Left) CacheTree_Destroy(node->Left);
		if (node->Right) CacheTree_Destroy(node->Right);
		delete node;
	}
}

#include "filesystem.h"

// FUNCTION: GAMEMD 0x005B40B0
void const * FileSystem::LoadFile(char const * name, bool as_shape)
{
	char upper[_MAX_PATH];
	strcpy(upper, name);
	strupr(upper);

	CRCEngine crc;
	int id = crc(upper, strlen(upper));

	CacheNode * node = CacheTree_Find(id, DAT_00ABF00C);
	if (node) return(node->Value);

	CCFileClass file(name);
	if (!file.Is_Available()) return(NULL);

	node = new CacheNode;
	node->Key = id;
	CacheTree_Insert(node, &DAT_00ABF00C);

	void * data;
	if (!as_shape && strstr(upper, ".SHP") == NULL) {
		data = Load_Alloc_Data(file);
	} else {
		data = new SHPReference(name);
	}
	node->Value = data;
	return(data);
}

// FUNCTION: GAMEMD 0x005B4270
void Uncache_Shape(char const * name)
{
	char upper[_MAX_PATH];
	strcpy(upper, name);
	strupr(upper);

	CRCEngine crc;
	int id = crc(upper, strlen(upper));
	CacheTree_Clear(id, DAT_00ABF00C);
}

// FUNCTION: GAMEMD 0x005B4310
void MixFileClass::DestroyCache(void)
{
	CacheTree_Destroy(DAT_00ABF00C);
	DAT_00ABF00C = NULL;
}

// FUNCTION: GAMEMD 0x005B4350
MixFileClass * MixFileClass::Finder(char const * filename)
{
	MixFileClass * ptr = List.First();
	while (ptr->Is_Valid()) {
		char path[_MAX_PATH];
		char name[_MAX_FNAME];
		char ext[_MAX_EXT];

		_splitpath(ptr->Filename, NULL, NULL, name, ext);
		_makepath(path, NULL, NULL, name, ext);

		if (stricmp(path, filename) == 0) {
			return(ptr);
		}
		ptr = ptr->Next();
	}
	return(NULL);
}

// FUNCTION: GAMEMD 0x005B43E0
bool MixFileClass::Cache(char const *, Buffer const *)
{
	return(true);
}

// FUNCTION: GAMEMD 0x005B43F0
bool MixFileClass::Cache(Buffer const *)
{
	return(true);
}

// FUNCTION: GAMEMD 0x005B4400
void MixFileClass::Free(void)
{
	if (Data != NULL && IsAllocated) {
		delete [] Data;
	}
	Data = NULL;
	IsAllocated = false;
}

// FUNCTION: GAMEMD 0x005B4430
bool MixFileClass::Offset(char const * filename, void ** realptr, MixFileClass ** mixfile, int * offset, int * size)
{
	MixFileClass * ptr;

	if (filename == NULL) {
		return(false);
	}

	char upper[_MAX_PATH];
	strcpy(upper, filename);
	strupr(upper);

	CRCEngine engine;
	int crc = engine(upper, strlen(upper));

	SubBlock key;
	key.CRC = crc;

	ptr = List.First();
	while (ptr->Is_Valid()) {
		SubBlock * block;

		block = Binary_Search<SubBlock>(ptr->HeaderBuffer, ptr->Count, key);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Validate only a matched entry. An unusable override must not hide
		// a valid file in a lower-priority archive.
		if (block && (block->Offset < 0 || block->Size < 0 || block->Offset > ptr->DataSize - block->Size))
			block = nullptr;
#endif
		if (block != NULL) {
			if (mixfile != NULL) *mixfile = ptr;
			if (size != NULL) *size = block->Size;
			if (realptr != NULL) *realptr = NULL;
			if (offset != NULL) *offset = block->Offset;
			if (realptr != NULL && ptr->Data != NULL) {
				*realptr = (char *)ptr->Data + block->Offset;
			}
			if (ptr->Data == NULL && offset != NULL) {
				*offset += ptr->DataStart;
			}
			return(true);
		}

		ptr = ptr->Next();
	}

	return(false);
}

// FUNCTION: GAMEMD 0x005B4590
// GenericNode::Unlink

// SYNTHETIC: GAMEMD 0x005B45C0
// ??_GBlowStraw@@UAEPAXI@Z

// SYNTHETIC: GAMEMD 0x005B4610
// ??_GBlowfishEngine@@QAEPAXI@Z

// SYNTHETIC: GAMEMD 0x005B4630
// ??_GMixFileClass@@UAEPAXI@Z

// SYNTHETIC: GAMEMD 0x005B46E0
// ??_G?$List@PAVMixFileClass@@@@UAEPAXI@Z
