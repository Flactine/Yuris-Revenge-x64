// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

#include "../src/vox.cpp"

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
#error This fixture tests the native x64 speech queue.
#endif

static_assert(sizeof(void *) == 8);
static_assert(sizeof(ListNode) == 24);
static_assert(sizeof(VoxNode) == 48);
static_assert(alignof(VoxNode) >= alignof(void *));

struct AudioStreamer {
	bool Playing;
};

namespace {

void Check(bool condition, char const * message)
{
	if (!condition) {
		std::fprintf(stderr, "%s\n", message);
		std::abort();
	}
}

bool CheckNodeAllocation;
void * LiveNodes[16];
unsigned LiveNodeCount;
unsigned NodeAllocations;
unsigned NodeDeletions;

AudioStreamer Stream;
bool AudioEnabled;
TimeStamp Now;
unsigned PlayCount;
unsigned DestroyCount;
char const * ExpectedFile;

void DeleteAllocation(void * ptr, std::size_t size)
{
	for (unsigned i = 0; i < LiveNodeCount; ++i) {
		if (LiveNodes[i] == ptr) {
			Check(size == sizeof(VoxNode), "speech node deletion must use the full x64 size");
			LiveNodes[i] = LiveNodes[--LiveNodeCount];
			++NodeDeletions;
			break;
		}
	}
	std::free(ptr);
}

void Queue(VoxClass & voice, int type, int priority)
{
	Check(!AudioEnabled, "playback must be held while enqueuing");
	CheckNodeAllocation = true;
	VoxClass::PlayIndex(FUN_00753350(&voice), type, priority);
	CheckNodeAllocation = false;
}

void SetFile(VoxClass & voice, char const * name)
{
	Check(std::strlen(name) < sizeof(voice.Files[2]), "fixture filename is too long");
	std::strcpy(voice.Files[2], name);
}

void PlayNext(char const * file, int type, int priority)
{
	ExpectedFile = file;
	unsigned previous = PlayCount;
	AudioEnabled = true;
	Stream.Playing = false;
	Now += 1000;
	Speak_AI();
	Check(PlayCount == previous + 1, "expected one voice to play");
	Check(DAT_00B1D3B8 == type && DAT_00B1D3E0 == priority, "wrong current type or priority");
	ExpectedFile = nullptr;
	AudioEnabled = false;
}

void FinishPlaying()
{
	Check(LiveNodeCount == 0, "speech nodes remain after playback");
	AudioEnabled = true;
	Stream.Playing = false;
	Now += 1000;
	Check(!Is_Speaking(), "speech queue remains busy");
	AudioEnabled = false;
}

void CheckLayoutAndDuplicates()
{
	VoxClass repeat("Repeat");
	DAT_00B1D4C0 = 99;
	Queue(repeat, 1, 2);
	Check(!Speech_Find(&repeat) && LiveNodeCount == 0 && repeat.State == 2,
		"a voice without a filename should not be queued");
	SetFile(repeat, "REPEAT");
	Queue(repeat, 1, 2);
	VoxNode * node = Speech_Find(&repeat);
	ListHead * head = &DAT_00B1D450[2];
	Check(node && node->Vox == &repeat && node->Type == 1 && node->Priority == 2
		&& node->Id == 99 && repeat.State == 1, "node fields were not initialized");
	Check(reinterpret_cast<std::uintptr_t>(&node->Id) - reinterpret_cast<std::uintptr_t>(node) >= 0x20,
		"node id unexpectedly fits in the legacy allocation");
	Check(node->next == head && node->prev == head && head->next == node && head->prev == node,
		"node is not linked to its priority bucket");

	Queue(repeat, 1, 3);
	Check(LiveNodeCount == 1 && Speech_Find(&repeat) == node && node->Priority == 2,
		"repeating the same type should keep the original request");

	Queue(repeat, 3, 2);
	auto * interrupt = static_cast<VoxNode *>(ListFirstItem(&DAT_00B1D3C8));
	Check(LiveNodeCount == 2 && interrupt && interrupt->Vox == &repeat && interrupt->Id == 0,
		"different types should queue separately and the id should wrap");
	VoxClass::SilenceIndex(FUN_00753350(&repeat));
	Check(LiveNodeCount == 0 && Speech_Find(&repeat) == nullptr && repeat.State == 2,
		"silencing should free every queued node for the voice");
	Check(head->next == head && head->prev == head && Speech_Lists_Empty(),
		"silencing should restore both list sentinels");
}

void CheckPriorityAndFifo()
{
	VoxClass low("Low");
	VoxClass queuedFirst("QFirst");
	VoxClass queuedSecond("QSecond");
	VoxClass criticalFirst("CFirst");
	VoxClass criticalSecond("CSecond");
	VoxClass interruptFirst("IFirst");
	VoxClass interruptSecond("ISecond");
	SetFile(low, "LOW");
	SetFile(queuedFirst, "QUEUE1");
	SetFile(queuedSecond, "QUEUE2");
	SetFile(criticalFirst, "CRIT1");
	SetFile(criticalSecond, "CRIT2");
	SetFile(interruptFirst, "INTR1");
	SetFile(interruptSecond, "INTR2");

	Queue(low, 1, 0);
	Queue(queuedFirst, 1, 3);
	Queue(criticalFirst, 0, 3);
	Queue(interruptFirst, 3, 0);
	Queue(queuedSecond, 1, 3);
	Queue(criticalSecond, 0, 3);
	Queue(interruptSecond, 3, 0);
	Check(LiveNodeCount == 7 && Is_Speaking(), "the queued voices should keep speech busy");

	PlayNext("INTR1.WAV", 3, 0);
	PlayNext("INTR2.WAV", 3, 0);
	PlayNext("CRIT1.WAV", 0, 3);
	PlayNext("CRIT2.WAV", 0, 3);
	PlayNext("QUEUE1.WAV", 1, 3);
	PlayNext("QUEUE2.WAV", 1, 3);
	PlayNext("LOW.WAV", 1, 0);
	Check(low.State == 0, "the last voice should be playing");
	FinishPlaying();
	Check(low.State == 2, "playback completion should finish the voice");
}

void CheckOrdinarySlot()
{
	VoxClass pending("Pending");
	VoxClass rejected("Rejected");
	VoxClass replacement("Replace");
	VoxClass queued("Queued");
	SetFile(pending, "PENDING");
	SetFile(rejected, "REJECT");
	SetFile(replacement, "REPLACE");
	SetFile(queued, "QUEUED");

	Queue(pending, 0, 1);
	Check(DAT_00B1D4B8 && DAT_00B1D4B8->Vox == &pending && pending.State == 1, "ordinary request should become pending");
	Queue(rejected, 0, 1);
	Check(rejected.State == 2 && LiveNodeCount == 1 && Speech_Find(&pending),
		"equal priority should reject and free the new request");
	Queue(replacement, 0, 2);
	Check(LiveNodeCount == 1 && Speech_Find(&pending) == nullptr && pending.State == 1
		&& DAT_00B1D4B8 && DAT_00B1D4B8->Vox == &replacement && replacement.State == 1,
		"higher priority should replace and free the pending node");
	Queue(queued, 1, 3);

	PlayNext("REPLACE.WAV", 0, 2);
	PlayNext("QUEUED.WAV", 1, 3);
	FinishPlaying();
}

void CheckOrdinaryDiscard(int type, int priority)
{
	VoxClass pending("Pending");
	VoxClass preferred("Preferred");
	SetFile(pending, "PENDING");
	SetFile(preferred, "PREFER");
	Queue(pending, 0, 1);
	Queue(preferred, type, priority);
	Check(LiveNodeCount == 2, "both requests should be outstanding before playback");
	PlayNext("PREFER.WAV", type, priority);
	FinishPlaying();
	Check(!DAT_00B1D4B8 && pending.State == 1, "preferred playback should discard the ordinary node");
}

void CheckCleanup()
{
	VoxClass pending("Pending");
	VoxClass queued("Queued");
	VoxClass critical("Critical");
	VoxClass interrupt("Interrupt");
	SetFile(pending, "PENDING");
	SetFile(queued, "QUEUED");
	SetFile(critical, "CRITICAL");
	SetFile(interrupt, "INTR");

	Queue(pending, 0, 1);
	Queue(queued, 1, 2);
	Queue(critical, 0, 3);
	Queue(interrupt, 3, 0);
	Speech_Stop(false);
	Check(LiveNodeCount == 4 && Is_Speaking(), "stopping without clearing should preserve pending speech");
	Speech_Stop(true);
	Check(LiveNodeCount == 0 && !Is_Speaking(), "stopping with clearing should free pending speech");
	Check(pending.State == 2 && queued.State == 2 && critical.State == 2 && interrupt.State == 2,
		"clearing should finish queued voices");

	Queue(pending, 0, 1);
	Queue(queued, 1, 2);
	Speech_Shutdown();
	Speech_Shutdown();
	Check(LiveNodeCount == 0 && Speech_Lists_Empty() && DestroyCount == 1 && !DAT_00B1D4CC,
		"shutdown should clear queued speech and destroy the streamer once");
	Check(pending.State == 2 && queued.State == 2, "shutdown should finish queued voices");
}

} // namespace

void * operator new(std::size_t size)
{
	if (CheckNodeAllocation) {
		Check(size == sizeof(VoxNode), "speech node allocation must use the full x64 size");
		Check(LiveNodeCount < sizeof(LiveNodes) / sizeof(LiveNodes[0]), "too many live nodes in fixture");
	}
	void * ptr = std::malloc(size ? size : 1);
	if (!ptr) {
		throw std::bad_alloc();
	}
	if (CheckNodeAllocation) {
		LiveNodes[LiveNodeCount++] = ptr;
		++NodeAllocations;
	}
	return ptr;
}

void operator delete(void * ptr) noexcept
{
	DeleteAllocation(ptr, sizeof(VoxNode));
}

void operator delete(void * ptr, std::size_t size) noexcept
{
	DeleteAllocation(ptr, size);
}

bool DAT_00A8ED64;
AudioAttribs * AudioVoiceAttribs;
AudioAttribs * AudioGroupAttribs2;

int FUN_00407000()
{
	return AudioEnabled;
}

AudioDevice * AudioGetDevice()
{
	return nullptr;
}

unsigned __int64 __fastcall AudioGetTime()
{
	return Now;
}

AudioStreamer * __fastcall AudioStreamerCreate(AudioDevice *, TimeStamp)
{
	return &Stream;
}

void __fastcall AudioStreamerSetName(AudioStreamer *, char const *) {}
void __fastcall AudioStreamerSetAttribs(AudioStreamer *, AudioAttribs *) {}
void __fastcall AudioStreamerSetFadeAttribs(AudioStreamer *, AudioAttribs *) {}
void __fastcall AudioStreamerPause(AudioStreamer *) { std::abort(); }
void __fastcall AudioStreamerResume(AudioStreamer *) { std::abort(); }

void __fastcall AudioStreamerStop(AudioStreamer * streamer)
{
	streamer->Playing = false;
}

void __fastcall AudioStreamerDestroy(AudioStreamer * streamer)
{
	Check(streamer == &Stream && !streamer->Playing, "destroyed a live or unknown streamer");
	++DestroyCount;
}

int __fastcall AudioStreamerIsPlaying(AudioStreamer * streamer)
{
	return streamer->Playing;
}

TimeStamp __fastcall AudioStreamerEndTimeStamp(AudioStreamer *)
{
	return 0;
}

int __fastcall AudioStreamerPlayWAV(AudioStreamer * streamer, char const * filename, int flag)
{
	Check(ExpectedFile && std::strcmp(filename, ExpectedFile) == 0 && flag == 1,
		"streamer received an unexpected speech request");
	++PlayCount;
	streamer->Playing = true;
	return 1;
}

// Geometry headers initialize constants before main.
double fastmath::sqrt(double x) { return std::sqrt(x); }
double fastmath::tan(double x) { return std::tan(x); }
double fastmath::atan(double x) { return std::atan(x); }

// Play_Taunt shares vox.cpp with the queue. Speech must never request a taunt.
AresUI::Country const & AresUI::ForCountry(int) { std::abort(); }
bool AresUI::Country::Taunt(int, Name &) const { std::abort(); }

// Voices are constructed directly, so INI loading should never be called.
char DAT_00889F64[] = "";
void INIClass::Reset() { std::abort(); }
int INIClass::Entry_Count(char const *) const { std::abort(); }
char const * INIClass::Get_Entry(char const *, int) const { std::abort(); }
double INIClass::Get_Float(char const *, char const *, double) const { std::abort(); }
int INIClass::Get_String(char const *, char const *, char const *, char *, int) const { std::abort(); }
INIClass::INISection * INIClass::Find_Section(char const *) const { std::abort(); }
INIClass::INIEntry * INIClass::Find_Entry(char const *, char const *) const { std::abort(); }

int main()
{
	Check(Speech_Init() == 1, "speech initialization failed");
	CheckLayoutAndDuplicates();
	CheckPriorityAndFifo();
	CheckOrdinarySlot();
	CheckOrdinaryDiscard(3, 0);
	CheckOrdinaryDiscard(0, 3);
	CheckCleanup();
	Check(NodeAllocations == 23 && NodeAllocations == NodeDeletions, "speech allocation/deletion counts differ");
	std::puts("x64 speech queue layout, order, duplicates and cleanup passed");
}
