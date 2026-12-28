// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#include "always.h"
#include "audbag.h"
#include "ccfile.h"
#include <windows.h>
#include <string.h>
#include <stdlib.h>
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "audio_prefetch.h"
#include "voc.h"
#include "game/battle_assets.h"
#include "game/cpu_policy.h"
#include "audcache.h"
#if defined(YR_HAVE_AUDIO_OGG)
#include "audio/ogg_stream.h"
#endif
#include <algorithm>
#include <memory>
#include <map>
#include <string>
#include <vector>

// ID slots are allocated on sound registration and never reorder the sorted IDX.
struct LooseAudioTable {
	static constexpr int SampleLimit =
		AudioEventCacheBytes / (sizeof(AudioFrame) + AudioEventPageBytes) * AudioEventPageBytes;
	struct Sample {
		int id;
		AudioIDXEntry entry;
		bool ogg;
		AudioIDXEntry cachedInfo{};
		std::shared_ptr<unsigned char[]> resident;
	};
	struct Less {
		bool operator()(std::string const& a, std::string const& b) const {
			return _stricmp(a.c_str(), b.c_str()) < 0;
		}
	};
	using Table = std::map<std::string, Sample, Less>;
	Table names;
	std::vector<Table::value_type *> slots;
	struct Bank {
		std::unique_ptr<CCFileClass> file;
		AudioPrefetch::Source source;
		int length;
		std::shared_ptr<unsigned char[]> resident;
	};
	std::vector<Bank> bags;
	std::vector<unsigned char> sources;
	// A sample opened during a scenario transition may still be filling pages.
	std::shared_ptr<unsigned char[]> reading;
	const unsigned char* cursor = nullptr;
	bool prefetch = false;
	bool eventHints = false;
	// One bit per packed sample. Re-created with the bank, never serialized.
	std::vector<unsigned char> requested;
	unsigned movementBudget = 2 * 1024 * 1024;
	AudioPrefetch::Warmer warmer; // destroyed before bags

#if defined(YR_HAVE_AUDIO_OGG)
	// Only the current cache miss owns scratch PCM. Vorbis end trimming can
	// yield fewer frames than the granule duration, especially for short SFX.
	std::unique_ptr<unsigned char[]> pcm;
	int pcmBytes = 0;

	bool OpenOgg(std::string const& key, AudioIDXEntry& entry)
	{
		const std::string path = key + ".ogg";
		CCFileClass file(path.c_str());
		if (!file.Is_Available(0) || !file.Open(FileClass::READ)) return false;
		int rate, channels;
		long long frames;
		std::unique_ptr<AudioOggStream, decltype(&AudioOggClose)> stream(
			AudioOggOpen(&file, &rate, &channels, &frames), AudioOggClose);
		if (!stream) return false;
		const int stride = channels * 2;
		if (frames > SampleLimit / stride) return false;
		const int bytes = static_cast<int>(frames) * stride;
		std::unique_ptr<unsigned char[]> decoded(new (std::nothrow) unsigned char[bytes]);
		if (!decoded) return false;
		const int got = AudioOggRead(stream.get(), decoded.get(), bytes);
		if (got <= 0 || got % stride) return false;
		unsigned char tail;
		if (got < bytes && AudioOggRead(stream.get(), &tail, 1) != 0) return false;
		entry.Size = got;
		entry.SampleRate = rate;
		entry.Flags = 4 | (channels == 2 ? 1 : 0);
		entry.ChunkSize = 0;
		pcm = std::move(decoded);
		pcmBytes = bytes;
		cursor = pcm.get();
		return true;
	}
#endif

	int Register(char const *name, int base)
	{
		if (!name[0] || strlen(name) >= MAX_PATH || strpbrk(name, "\\/:")) return -1;
		std::string key(name);
		if (key.size() >= 4 && !_stricmp(key.c_str() + key.size() - 4, ".ogg"))
			key.resize(key.size() - 4);
		if (key.empty() || key.size() > MAX_PATH - 5) return -1;
		auto found = names.find(key);
		if (found != names.end()) return found->second.id;
		if (slots.size() >= static_cast<size_t>(INT_MAX - base)) return -1;
		bool ogg = false;
#if defined(YR_HAVE_AUDIO_OGG)
		ogg = CCFileClass((key + ".ogg").c_str()).Is_Available(0);
#endif
		if (!ogg && !CCFileClass((key + ".wav").c_str()).Is_Available(0)) return -1;
		const int id = base + static_cast<int>(slots.size());
		auto pos = names.emplace(key, Sample{id, {}, ogg}).first;
		strncpy_s(pos->second.entry.Name, key.c_str(), _TRUNCATE);
		slots.push_back(&*pos);
		return id;
	}
};

bool AudioPrefetch::Enabled(const AudioIDXData* bank) noexcept
{
	return bank && bank->Loose && bank->Loose->prefetch && !bank->PathFound;
}

bool AudioPrefetch::EventHints(const AudioIDXData* bank) noexcept
{
	return Enabled(bank) && bank->Loose->eventHints;
}

bool AudioPrefetch::DiskSample(const AudioIDXData& bank) noexcept
{
	// A resident MIX entry already copies directly from memory into the page.
	return !bank.ExternalFile && bank.CurrentSampleFile &&
		bank.CurrentSampleFile->Get_File_Handle() != INVALID_HANDLE_VALUE;
}

AudioPrefetch::Counts AudioPrefetch::Drain(AudioIDXData* bank) noexcept
{
	return Enabled(bank) ? bank->Loose->warmer.Drain() : Counts{};
}

AudioPrefetch::Counts AudioPrefetch::Snapshot(AudioIDXData* bank) noexcept
{
	return Enabled(bank) ? bank->Loose->warmer.Snapshot() : Counts{};
}

static void HintPacked(AudioIDXData& bank, int id, bool movement) noexcept
{
	if (id < 0 || id >= bank.SampleCount) return;
	auto& table = *bank.Loose;
	auto& flags = table.requested[id / 8];
	const unsigned char bit = static_cast<unsigned char>(1u << (id % 8));
	if (flags & bit) return;
	const auto& bag = table.bags[table.sources[id]];
	if (bag.resident || bag.file->Is_Resident()) return;
	const auto& entry = bank.Samples[id];
	const unsigned cost = (std::min)(unsigned(entry.Size), unsigned(AudioPrefetch::ReadLimit));
	if (movement && cost > table.movementBudget) return;
	if (table.warmer.Hint(bag.source, bag.file->BiasStart, entry.Offset, entry.Size)) {
		flags |= bit;
		if (movement) table.movementBudget -= cost;
	}
}

void AudioPrefetch::PrimeMove(int voc) noexcept
{
	auto* bank = AudioIDXData::Instance;
	if (!Enabled(bank) || !bank->Loose->movementBudget || !DAT_008464AC ||
		voc < 0 || voc >= VocArray.Count() || !VocArray[voc]) return;
	const auto* sound = VocArray[voc]->Voc;
	if (!sound || !sound->SamplesOK) return;
	// Only on world entry. Include alternate start samples without consuming RNG.
	const int variants = (std::min)(sound->NumSamples, 8);
	for (int i = 0; i < variants; ++i) HintPacked(*bank, sound->SampleIndex[i], true);
}

void AudioPrefetch::Request(AudioIDXData& bank, int id) noexcept
{
	if (Enabled(&bank)) HintPacked(bank, id, false);
}

namespace {
struct PackedSample {
	AudioIDXEntry entry;
	int ordinal;
	unsigned char source;
};

// The sorted name table and its byte-sized source index are frozen before
// soundmd.ini registers any samples. A failed patch never hides an older name.
AudioIDXData *Open_Audio_Banks(char const *filename, char const *path)
{
	if (!filename || !*filename || strlen(filename) > MAX_PATH - 7) return nullptr;
	std::string base(filename);
	auto dot = base.rfind('.');
	if (dot != std::string::npos && base.find_first_of("/\\", dot) == std::string::npos)
		base.resize(dot);
	auto banks = std::make_unique<LooseAudioTable>();
	wchar_t opt[2]{};
	const auto optLength = GetEnvironmentVariableW(L"YR_X64_AUDIO_PREFETCH", opt, 2);
	banks->eventHints = optLength == 1 && opt[0] == L'1';
	banks->prefetch = !path && (!optLength || banks->eventHints) && YR::Cpu::MultipleProcessors();
	std::vector<PackedSample> records;
	std::vector<unsigned char> buffer;
	static_assert(sizeof(AudioIDXEntry) == 36);

	// CCFileClass also searches MIX contents, so directory enumeration alone
	// would miss archives. Missing numbers do not terminate the search.
	for (int number = 0; number <= 99; ++number) {
		char stem[MAX_PATH];
		if (number) sprintf_s(stem, "%s%02d", base.c_str(), number);
		else strcpy_s(stem, base.c_str());
		char file[MAX_PATH];
		sprintf_s(file, "%s.idx", stem);
		CCFileClass index(file);
		if (!index.Is_Available(0) || !index.Open(FileClass::READ)) continue;
		struct Header { unsigned magic, version; int count; } header;
		const int length = index.Size();
		if (length < 12 || index.Read(&header, 12) != 12 || header.count <= 0) continue;
		const int stride = header.version == 1 ? 32 : sizeof(AudioIDXEntry);
		if (header.count > (length - 12) / stride ||
			size_t(header.count) > size_t(INT_MAX / sizeof(AudioIDXEntry)) - records.size()) continue;
		sprintf_s(file, "%s.bag", stem);
		auto bag = std::make_unique<CCFileClass>(file);
		if (!bag->Is_Available(0) || !bag->Open(FileClass::READ)) continue;
		const int size = bag->Size();
		if (size <= 0) continue;
		const int bytes = stride * header.count;
		buffer.resize(bytes);
		if (index.Read(buffer.data(), bytes) != bytes) continue;
		const auto before = records.size();
		const auto source = static_cast<unsigned char>(banks->bags.size());
		for (int i = 0; i < header.count; ++i) {
			AudioIDXEntry entry{};
			memcpy(&entry, buffer.data() + i * stride, stride);
			if (!entry.Name[0] || !memchr(entry.Name, 0, sizeof(entry.Name)) ||
				entry.Offset < 0 || entry.Size <= 0 || entry.Offset > size - entry.Size) continue;
			records.push_back({entry, i, source});
		}
		if (records.size() != before) {
			AudioPrefetch::Source hint(bag->Get_File_Handle(), banks->prefetch && !bag->Is_Resident());
			banks->bags.push_back({std::move(bag), std::move(hint), size, {}});
		}
	}

	std::sort(records.begin(), records.end(), [](PackedSample const &a, PackedSample const &b) {
		const int order = _stricmp(a.entry.Name, b.entry.Name);
		if (order) return order < 0;
		return a.source != b.source ? a.source > b.source : a.ordinal > b.ordinal;
	});
	auto idx = std::make_unique<AudioIDXData>();
	if (!records.empty()) {
		auto entries = std::make_unique<AudioIDXEntry[]>(records.size());
		banks->sources.reserve(records.size());
		for (const auto &item : records) {
			if (idx->SampleCount && !_stricmp(entries[idx->SampleCount - 1].Name, item.entry.Name)) continue;
			entries[idx->SampleCount++] = item.entry;
			banks->sources.push_back(item.source);
		}
		idx->Samples = entries.release();
		if (banks->prefetch) banks->requested.resize((size_t(idx->SampleCount) + 7) / 8);
	}
	if (path && *path && strlen(path) <= MAX_PATH - 22) {
		const auto flags = GetFileAttributesA(path);
		if (flags != INVALID_FILE_ATTRIBUTES && (flags & FILE_ATTRIBUTE_DIRECTORY)) {
			strcpy_s(idx->Path, path);
			if (path[strlen(path) - 1] != '\\') strcat_s(idx->Path, "\\");
			idx->PathFound = 1;
		}
	}
	idx->Loose = banks.release();
	return idx.release();
}
}

namespace YR::BattleAssets {
namespace {
void WarmBank(LooseAudioTable::Bank& bag, Budget& budget, Counts& count)
{
	if (bag.resident || bag.file->Is_Resident()) { ++count.resident; return; }
	if (!budget.Fits(bag.length)) { ++count.skipped; return; }
	// Reopen the resolved archive with an independent file position. Neither
	// current playback nor the background hint worker shares this handle.
	AudioPrefetch::Source source(bag.file->Get_File_Handle(), true);
	LARGE_INTEGER start{};
	start.QuadPart = bag.file->BiasStart;
	if (source.Get() == INVALID_HANDLE_VALUE || !SetFilePointerEx(source.Get(), start, nullptr, FILE_BEGIN)) {
		++count.failed;
		return;
	}
	std::shared_ptr<unsigned char[]> bytes(new unsigned char[bag.length]);
	DWORD got{};
	if (!ReadFile(source.Get(), bytes.get(), bag.length, &got, nullptr) || got != DWORD(bag.length)) {
		++count.failed;
		return;
	}
	bag.resident = std::move(bytes);
	budget.Charge(got, count);
}

void WarmLoose(AudioIDXData& bank, LooseAudioTable::Sample& sample, Budget& budget, Counts& count)
{
	if (sample.resident) { ++count.resident; return; }
	if (!budget.remaining) { ++count.skipped; return; }
	// Reuse the WAV/OGG decoder and precedence rules. Keep the registered
	// metadata untouched until the first real OpenSample, even on failure.
	struct Restore {
		AudioIDXData& bank;
		AudioIDXEntry& entry;
		AudioIDXEntry saved;
		~Restore() { bank.ClearCurrentSample(); entry = saved; }
	} restore{bank, sample.entry, sample.entry};
	if (!bank.OpenSample(sample.id)) { ++count.failed; return; }
	const auto size = bank.CurrentSampleSize;
	if (size <= 0) { ++count.failed; return; }
	// Do not reserve more than the event cache can ever play. Keep the
	// decoder's allocation (including trimmed tail bytes) for Vorbis.
	if (size > LooseAudioTable::SampleLimit) { ++count.skipped; return; }
	int charged = size;
	std::shared_ptr<unsigned char[]> bytes;
#if defined(YR_HAVE_AUDIO_OGG)
	if (bank.Loose->pcm) {
		charged = bank.Loose->pcmBytes;
		if (!budget.Fits(charged)) { ++count.skipped; return; }
		bytes = std::move(bank.Loose->pcm);
	} else
#endif
	{
		if (!budget.Fits(size)) { ++count.skipped; return; }
		bytes.reset(new unsigned char[size]);
		if (bank.ReadSample(bytes.get(), size) != size) { ++count.failed; return; }
	}
	sample.cachedInfo = sample.entry;
	sample.resident = std::move(bytes);
	budget.Charge(charged, count);
}
}

void WarmSounds(AudioIDXData& bank, Budget& budget, Counts& packed, Counts& loose) noexcept
{
	auto* table = bank.Loose;
	if (!table) return;
	// Newer patches win in the IDX. Warm them first when memory is tight.
	for (auto it = table->bags.rbegin(); it != table->bags.rend(); ++it) {
		if (bank.PathFound) { ++packed.skipped; continue; }
		try {
			WarmBank(*it, budget, packed);
		} catch (const std::bad_alloc&) {
			++packed.failed;
			budget.remaining = 0;
		}
	}
	if (bank.CurrentSampleFile || table->cursor) {
		loose.skipped += unsigned(table->slots.size());
		return;
	}
	for (auto* slot : table->slots) {
		try {
			WarmLoose(bank, slot->second, budget, loose);
		} catch (const std::bad_alloc&) {
			++loose.failed;
			budget.remaining = 0;
		}
	}
}

void ReleaseSounds(AudioIDXData& bank) noexcept
{
	if (!bank.Loose) return;
	for (auto& bag : bank.Loose->bags) bag.resident.reset();
	for (auto* slot : bank.Loose->slots) slot->second.resident.reset();
}
}
#endif

// FUNCTION: GAMEMD 0x004011B0
AudioIDXEntry * __fastcall AudioIDXData::GetEntry(int index)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (index < 0) return nullptr;
	if (index >= SampleCount) {
		const auto slot = static_cast<size_t>(index - SampleCount);
		return Loose && slot < Loose->slots.size() ? &Loose->slots[slot]->second.entry : nullptr;
	}
#endif
	return &Samples[index];
}

// FUNCTION: GAMEMD 0x004011C0
AudioIDXData * __fastcall AudioIDXData::Create(char const * filename, char const * path)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Open_Audio_Banks(filename, path);
#else
	AudioIDXData * idx;
	char name[260];
	char * ext;
	struct {
		unsigned Magic;
		unsigned Version;
		int Count;
	} header;

	idx = new AudioIDXData;
	memset(idx, 0, sizeof(AudioIDXData));
	strcpy(name, filename);

	if ((ext = strrchr(name, '.'))) {
		*ext = 0;
	}
	strcat(name, ".idx");

	CCFileClass idxFile(name);

	if (!idxFile.Is_Available(0)) {
		goto fail;
	}

	if ((ext = strrchr(name, '.'))) {
		*ext = 0;
	}
	strcat(name, ".bag");

	idx->BagFile = new CCFileClass(name);

	if (!idx->BagFile->Is_Available(0)) {
		goto fail;
	}

	idxFile.Open(FileClass::READ);
	idx->BagFile->Open(FileClass::READ);

	if (idxFile.Read(&header, 12) != 12) {
		goto fail;
	}

	idx->SampleCount = header.Count;

	if (idx->SampleCount > 0) {
		idx->Samples = new AudioIDXEntry[idx->SampleCount];
		memset(idx->Samples, 0, idx->SampleCount * sizeof(AudioIDXEntry));

		if (header.Version == 1) {
			int i;
			for (i = 0; i < idx->SampleCount; i++) {
				if (idxFile.Read(&idx->Samples[i], 0x20) != 0x20) {
					goto fail;
				}
				idx->Samples[i].ChunkSize = 0;
			}
		} else if (idxFile.Read(idx->Samples, idx->SampleCount * sizeof(AudioIDXEntry)) != idx->SampleCount * (int)sizeof(AudioIDXEntry)) {
			goto fail;
		}
	}

	qsort(idx->Samples, idx->SampleCount, sizeof(AudioIDXEntry), (int (__cdecl *)(void const *, void const *))stricmp);

	idx->PathFound = 0;

	if (path) {
		WIN32_FIND_DATA find;
		HANDLE handle;

		strcpy(idx->Path, path);
		if (idx->Path[strlen(idx->Path)] == '\\') {
			idx->Path[strlen(idx->Path)] = 0;
		}

		handle = FindFirstFile(idx->Path, &find);

		if (handle != INVALID_HANDLE_VALUE) {
			do {
				if (find.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
					idx->PathFound = 1;
					break;
				}
			} while (FindNextFile(handle, &find));
			FindClose(handle);
		}

		if (idx->Path[strlen(idx->Path)] != '\\') {
			strcat(idx->Path, "\\");
		}
	}

	return idx;

fail:
	if (idx) {
		idx->Destroy();
	}
	return 0;
#endif
}

// FUNCTION: GAMEMD 0x00401580
void AudioIDXData::Destroy(void)
{
	if (BagFile) {
		delete BagFile;
	}
	if (ExternalFile) {
		delete ExternalFile;
	}
	if (Samples) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		delete[] Samples;
#else
		delete Samples;
#endif
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	delete Loose;
#endif
	delete this;
}

// FUNCTION: GAMEMD 0x004015C0
int __fastcall AudioIDXData::FindSampleIndex(char const * name)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!name) return -1;
	auto *found = SampleCount ? static_cast<AudioIDXEntry *>(bsearch(name, Samples, SampleCount, sizeof(AudioIDXEntry),
		[](void const *key, void const *entry) {
			return _stricmp(static_cast<char const *>(key), static_cast<AudioIDXEntry const *>(entry)->Name);
		})) : nullptr;
	if (!found) {
		if (!Loose) Loose = new LooseAudioTable;
		return Loose->Register(name, SampleCount);
	}
#else
	AudioIDXEntry * found = (AudioIDXEntry *)bsearch(name, Samples, SampleCount, sizeof(AudioIDXEntry), (int (__cdecl *)(void const *, void const *))stricmp);
#endif

	if (found) {
		return (unsigned)((char *)found - (char *)Samples) / sizeof(AudioIDXEntry);
	}
	return -1;
}

// FUNCTION: GAMEMD 0x00401600
char const * __fastcall AudioIDXData::GetSampleName(int index)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (index >= SampleCount && GetEntry(index)) return Loose->slots[index - SampleCount]->first.c_str();
#endif
	if (index < 0 || index >= SampleCount) {
		return "Invalid";
	}
	return Samples[index].Name;
}

// FUNCTION: GAMEMD 0x00401620
int __fastcall AudioIDXData::GetSampleSize(int index)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (index >= SampleCount) {
		const auto *entry = GetEntry(index);
		return entry ? entry->Size : 0;
	}
#endif
	if (index < 0 || index >= SampleCount) {
		return 0;
	}
	return Samples[index].Size;
}

// FUNCTION: GAMEMD 0x00401640
AudioFormat * __fastcall AudioIDXData::GetSampleInformation(int index, AudioFormat * format)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto *entry = GetEntry(index);
	if (!entry) { return nullptr; }
#else
	AudioIDXEntry * entry = &Samples[index];
#endif

	format->Flags = mAUDIO_FORMAT_PCM;
	format->Rate = entry->SampleRate;
	format->Channels = (entry->Flags & 1) ? 2 : 1;
	format->BlockSize = entry->ChunkSize;

	if (entry->Flags & 8) {
		format->Compression = AUDIO_COMPRESS_IMA_ADPCM;
		format->SampleWidth = 2;
	} else {
		format->Compression = AUDIO_COMPRESS_NONE;
		format->SampleWidth = (entry->Flags & 4) ? 2 : 1;
	}
	return format;
}

// FUNCTION: GAMEMD 0x004016B0
void __fastcall AudioIDXData::SetSampleInformation(int index, AudioFormat * format)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto *entry = GetEntry(index);
	if (!entry) { return; }
#else
	AudioIDXEntry * entry = &Samples[index];
#endif

	entry->SampleRate = format->Rate;
	entry->Flags = 0;

	if (format->Channels == 2) {
		entry->Flags = 1;
	}
	if (format->SampleWidth == 2) {
		entry->Flags |= 4;
	}
}

// FUNCTION: GAMEMD 0x004016F0
int __fastcall AudioIDXData::OpenSample(int index)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto *entry = GetEntry(index);
	if (!entry) { ClearCurrentSample(); return 0; }
#else
	AudioIDXEntry * entry = &Samples[index];
#endif
	int ok = 1;
	AudioFormat format;
	int size;

	ClearCurrentSample();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (index >= SampleCount) {
		const auto& slot = *Loose->slots[index - SampleCount];
		if (slot.second.resident) {
			*entry = slot.second.cachedInfo;
			Loose->reading = slot.second.resident;
			Loose->cursor = Loose->reading.get();
			CurrentSampleSize = entry->Size;
			return 1;
		}
#if defined(YR_HAVE_AUDIO_OGG)
		if (slot.second.ogg && Loose->OpenOgg(slot.first, *entry)) {
			CurrentSampleSize = entry->Size;
			return 1;
		}
#endif
		const std::string path = slot.first + ".wav";
		auto *wave = new CCFileClass(path.c_str());
		AudioFormatInit(&format);
		if (!wave->Is_Available(0) || !wave->Open(FileClass::READ) ||
			!AudioFormatReadWaveFile(wave, &format, &size) || size <= 0) {
			delete wave;
			return 0;
		}
		entry->Size = size;
		entry->SampleRate = format.Rate;
		entry->Flags = (format.Channels == 2 ? 1 : 0) | (format.SampleWidth == 2 ? 4 : 0) |
			(format.Compression == AUDIO_COMPRESS_IMA_ADPCM ? 8 : 0);
		entry->ChunkSize = format.BlockSize;
		CurrentSampleFile = ExternalFile = wave;
		CurrentSampleSize = size;
		return 1;
	}
	if (Loose && size_t(index) < Loose->sources.size()) {
		const auto& bag = Loose->bags[Loose->sources[index]];
		if (!PathFound && bag.resident) {
			if (entry->Offset < 0 || entry->Size <= 0 || entry->Offset > bag.length - entry->Size) return 0;
			Loose->reading = bag.resident;
			Loose->cursor = Loose->reading.get() + entry->Offset;
			CurrentSampleSize = entry->Size;
			return 1;
		}
		CurrentSampleFile = bag.file.get();
	} else {
		CurrentSampleFile = BagFile;
	}
	if (!CurrentSampleFile) return 0;
#else
	CurrentSampleFile = (RawFileClass *)BagFile;
#endif
	CurrentSampleSize = entry->Size;

	if (CurrentSampleFile->Seek(entry->Offset, 0) != entry->Offset) {
		ok = 0;
	}
	if (entry->Size == 0) {
		ok = 0;
	}

	if (PathFound) {
		char file[260];

		strcpy(file, Path);
		strcat(file, entry->Name);
		strcat(file, ".wav");

		RawFileClass * external = new RawFileClass(file);
		ExternalFile = external;

		if (external->Is_Available(0) && external->Open(FileClass::READ)) {
			AudioFormatInit(&format);

			if (AudioFormatReadWaveFile(external, &format, &size)) {
				entry->Flags = 2;
				if (format.SampleWidth == 2) {
					entry->Flags |= 4;
				}
				if (format.Channels == 2) {
					entry->Flags |= 1;
				}
				entry->SampleRate = format.Rate;
				CurrentSampleSize = size;
				CurrentSampleFile = ExternalFile;
				return 1;
			}
		}
		if (ExternalFile) {
			delete ExternalFile;
			ExternalFile = 0;
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!ok) ClearCurrentSample();
#endif
	return ok;
}

// FUNCTION: GAMEMD 0x004018C0
int __fastcall AudioIDXData::ReadSample(void * buffer, int bytes)
{
	int done;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Loose && Loose->cursor) {
		if (!buffer || bytes <= 0 || CurrentSampleSize <= 0) return 0;
		done = (std::min)(bytes, CurrentSampleSize);
		memcpy(buffer, Loose->cursor, done);
		Loose->cursor += done;
		CurrentSampleSize -= done;
		return done;
	}
#endif
	if (!CurrentSampleFile) {
		return 0;
	}
	if (bytes > CurrentSampleSize) {
		bytes = CurrentSampleSize;
	}
	done = bytes > 0 ? CurrentSampleFile->Read(buffer, bytes) : 0;
	if (done < 0) {
		done = 0;
	}
	CurrentSampleSize -= done;
	return done;
}

// FUNCTION: GAMEMD 0x00401910
void AudioIDXData::ClearCurrentSample(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Loose) {
		Loose->cursor = nullptr;
		Loose->reading.reset();
#if defined(YR_HAVE_AUDIO_OGG)
		Loose->pcm.reset();
		Loose->pcmBytes = 0;
#endif
	}
	CurrentSampleSize = 0;
#endif
	CurrentSampleFile = 0;
	if (ExternalFile) {
		delete ExternalFile;
		ExternalFile = 0;
	}
}

// FUNCTION: GAMEMD 0x00401940
// RawFileClass::File_Name

// SYNTHETIC: GAMEMD 0x00401950
// ??_GCDFileClass@@UAEPAXI@Z

// FUNCTION: GAMEMD 0x00401980
// CCFileClass::Open

// SYNTHETIC: GAMEMD 0x004019A0
// ??_GCCFileClass@@UAEPAXI@Z
