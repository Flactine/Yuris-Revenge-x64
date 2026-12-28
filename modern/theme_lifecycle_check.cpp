// SPDX-License-Identifier: GPL-3.0-or-later
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "audio/music_catalog.h"
#include "game/instance_state.h"

#include "always.h"
#include "geometry.h"
#include "auddev.h"
#include "audplay.h"
#include "ccini.h"
#include "cd.h"
#include "goptions.h"
#include "mixfile.h"
#include "session.h"
#include "theme.h"
#include "wstring.h"

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
#error This fixture requires native x64 WPAudio.
#endif

namespace {
constexpr char firstName[] = "av03_a";
constexpr char secondName[] = "av03_b";
constexpr unsigned char firstPCM = 0x24;
constexpr unsigned char secondPCM = 0x58;
constexpr auto secondTheme = static_cast<ThemeType>(THEME_FIRST + 1);
std::atomic<TimeStamp> now{0x100000000ULL};
AudioDevice device{};
AudioChannel channel{};
AudioChannelDriver driver{};
AudioAttribs standard{}, score{}, fade{};
CRITICAL_SECTION driverLock;
unsigned starts, stops;
bool rejectStart;
unsigned refused;
std::atomic<unsigned> opens;
unsigned char pcm;
int catalogueSize = 2;
bool finishOnCallback;

void Require(bool condition, const char* error)
{
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", error);
        std::exit(1);
    }
}

int __fastcall DriverLock(AudioChannel*)
{
    EnterCriticalSection(&driverLock);
    return 0;
}

int __fastcall DriverUnlock(AudioChannel*)
{
    LeaveCriticalSection(&driverLock);
    return 0;
}

int __fastcall DriverStart(AudioChannel* current)
{
    Require(current == &channel && current->sample && current->bytesInFrame > 0,
        "start the reserved WAV channel with decoded sample data");
    if (rejectStart) { ++refused; return 1; }
    pcm = static_cast<unsigned char>(*current->frameData);
    ++starts;
    return 0;
}

int __fastcall DriverStop(AudioChannel* current)
{
    ++stops;
    return current->drvCBSampleDone(current);
}

void Advance(TimeStamp milliseconds)
{
    now += milliseconds;
    DriverLock(&channel);
    AudioAttribsUpdate(&channel.ChannelAttribs);
    DriverUnlock(&channel);
}

void FinishTrack()
{
    DriverLock(&channel);
    Require(channel.Control.Status & mAUDIO_CTRL_PLAYING, "complete a playing WAV");
    channel.drvCBSampleDone(&channel);
    DriverUnlock(&channel);
}

void SetUp()
{
    InitializeCriticalSection(&driverLock);
    driver.lock = DriverLock;
    driver.unlock = DriverUnlock;
    driver.start = DriverStart;
    driver.stop = DriverStop;
    AudioAttribsInit(&standard);
    AudioAttribsInit(&score);
    AudioAttribsInit(&fade);
    AudioAttribsInit(&device.Attribs);
    audioStdChannelAttribs = &standard;
    ListInit(&device.channelList);
    audioChannelMakeStandard(&channel);
    channel.Device = &device;
    channel.driver = &driver;
    channel.frameTime = 264;
    channel.bufferTime = 1056;
    ListNodeInsert(&device.channelList, &channel.nd);
    device.channels = device.maxChannels = 1;
    Require(AudioStreamerInit() != 0, "start the production streamer thread");
}

void MakeWave(const char* path, unsigned char sample, unsigned bytes = 1024)
{
    // Stereo PCM, 44.1 kHz, 16 bits per channel.
    unsigned char header[] = {
        'R','I','F','F', 0x24,0x04,0,0, 'W','A','V','E',
        'f','m','t',' ', 16,0,0,0, 1,0, 2,0, 0x44,0xac,0,0,
        0x10,0xb1,2,0, 4,0, 16,0, 'd','a','t','a', 0,4,0,0
    };
    const auto riff = bytes + 36;
    std::memcpy(header + 4, &riff, sizeof(riff));
    std::memcpy(header + 40, &bytes, sizeof(bytes));
    std::vector<unsigned char> data(bytes, sample);
    auto* file = std::fopen(path, "wb");
    Require(file && std::fwrite(header, 1, sizeof(header), file) == sizeof(header)
        && std::fwrite(data.data(), 1, data.size(), file) == data.size()
        && std::fclose(file) == 0, "create the short synthetic WAV");
}

void Open(ThemeClass& theme)
{
    CCINIClass catalogue;
    theme.Init_Themes(catalogue);
    theme.Scan();
    Require(theme.Max_Themes() == catalogueSize && AudioChannelTaken(&channel)
        && theme.Is_Allowed(THEME_FIRST), "load the theme catalogue and reserve its music channel");
}

void Play(ThemeClass& theme, ThemeType track, unsigned char expected)
{
    Require(theme.Play_Song(track) == track && theme.Still_Playing() && pcm == expected,
        "play the requested music through the real WAV stream");
}

void Close(ThemeClass& theme)
{
    theme.Free_Themes();
    Require(theme.Max_Themes() == 0 && !theme.Still_Playing()
        && !AudioChannelTaken(&channel) && !channel.Data && !channel.sample
        && !channel.CB_Stop && !channel.CB_NextFrame, "free the music channel, callback and sample");
}

void WaitForStart(ThemeClass& theme, unsigned expected)
{
    const auto deadline = GetTickCount64() + 3000;
    while (starts < expected && GetTickCount64() < deadline) {
        theme.AI();
        if (starts < expected) Sleep(1);
    }
    Require(starts == expected, "publish exactly one queued song");
}

void CheckSwitch(ThemeClass& theme)
{
    Open(theme);
    Play(theme, THEME_FIRST, firstPCM);
    theme.Queue_Song(secondTheme);
    Advance(400);
    theme.AI();
    Require(starts == 1 && pcm == firstPCM && theme.Still_Playing(), "allow the first track to fade");
    Advance(700);
    WaitForStart(theme, 2);
    Require(starts == 2 && stops == 1 && pcm == secondPCM && theme.What_Is_Playing() == secondTheme,
        "start the queued track after the fade completes");
    theme.Set_Repeat(true);
    FinishTrack();
    WaitForStart(theme, 3);
    Require(starts == 3 && pcm == secondPCM, "repeat the current track after completion");
    theme.Set_Repeat(false);
    FinishTrack();
    WaitForStart(theme, 4);
    Require(starts == 4 && pcm == firstPCM, "advance to the next allowed track after completion");
    theme.Stop(false);
    Require(!theme.Still_Playing() && theme.What_Is_Playing() == THEME_NONE,
        "stop the current track immediately");
    Play(theme, secondTheme, secondPCM);
    Close(theme);
}

void CheckRestartFading(ThemeClass& theme)
{
    Open(theme);
    Play(theme, THEME_FIRST, firstPCM);
    theme.Fade_Out();
    Advance(400);
    const auto before = channel.ChannelAttribs.VolumeLevel.level;
    Require(before > 0 && before < AUDIO_VOLUME_MAX << AUDIO_LEVEL_SCALE, "begin fading the current theme");
    Play(theme, THEME_FIRST, firstPCM);
    Advance(1100);
    theme.AI();
    Require(starts == 1 && stops == 0 && theme.Still_Playing()
        && channel.ChannelAttribs.VolumeLevel.level == AUDIO_VOLUME_MAX << AUDIO_LEVEL_SCALE,
        "an explicit play of the fading theme restores volume without reopening the WAV");
    Close(theme);
}

void CheckStopFading(ThemeClass& theme)
{
    Open(theme);
    Play(theme, THEME_FIRST, firstPCM);
    theme.Stop(true);
    Require(theme.Still_Playing() && stops == 0, "fade stop leaves the track playing during its fade");
    theme.Stop(false);
    Require(!theme.Still_Playing() && stops == 1 && !(channel.Control.Status & mAUDIO_CTRL_PLAYING),
        "an immediate stop still reaches the streaming channel after a fade stop");
    Play(theme, secondTheme, secondPCM);
    Close(theme);
}

void CheckMissingThemeWhileFading(ThemeClass& theme)
{
    Open(theme);
    const auto missing = theme.From_Name("missing_av03_theme");
    Require(missing == THEME_NONE, "look up a missing theme by name");
    for (bool repeat : {true, false}) {
        theme.Set_Repeat(repeat);
        Play(theme, THEME_FIRST, firstPCM);
        theme.Stop(true);
        Advance(400);
        Require(theme.Still_Playing(), "the old track is still fading");

        const auto startsBefore = starts;
        const auto stopsBefore = stops;
        const auto none = repeat ? missing : THEME_NONE;
        Require(theme.Play_Song(none) == THEME_NONE
            && channel.ChannelAttribs.VolumeLevel.newLevel == 0 && starts == startsBefore,
            "a missing theme or THEME_NONE must not reverse the old fade");
        Advance(700);
        theme.AI();
        Require(!theme.Still_Playing() && theme.What_Is_Playing() == THEME_NONE
            && starts == startsBefore && stops == stopsBefore + 1,
            "the old track stops without starting another track");
    }
    Play(theme, secondTheme, secondPCM);
    Close(theme);
}

void CheckCache(ThemeClass& theme)
{
    using namespace YR::Music;
    CreateDirectoryW(L"Cache", nullptr);
    const char* cache = "Cache\\music-duration-v1.bin";
    auto corrupt = [&] {
        auto* file = std::fopen(cache, "wb");
        Require(file && std::fwrite("bad", 1, 3, file) == 3 && !std::fclose(file), "write incomplete cache");
    };
    corrupt();
    Open(theme);
    Require(lastScan.hits == 0 && lastScan.recorded == 2 && lastScan.wrote, "replace incomplete cache");
    Close(theme);
    Open(theme);
    Require(lastScan.hits == 2 && !lastScan.wrote, "reuse persisted metadata without rewriting");
    MakeWave("av03_b.WAV", secondPCM, 176400);
    theme.Scan();
    Require(lastScan.hits == 1 && lastScan.wrote && theme.Track_Length(secondTheme) == 1,
        "invalidate only the changed song");
    corrupt();
    YR::Spawn::secondaryInstance = true;
    theme.Scan();
    Require(!lastScan.hits && !lastScan.wrote && theme.Track_Length(secondTheme) == 1,
        "secondary instance ignores a broken cache without writing it");
    YR::Spawn::secondaryInstance = false;
    Close(theme);
}

HANDLE entered, releaseRead;
DWORD mainThread;
void HoldRead()
{
    Require(GetCurrentThreadId() != mainThread, "no disk open on game thread");
    SetEvent(entered);
    Require(WaitForSingleObject(releaseRead, 3000) == WAIT_OBJECT_0, "game thread never joins on a music tick");
}

void CheckCancel(ThemeClass& theme)
{
    Open(theme);
    mainThread = GetCurrentThreadId();
    entered = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    releaseRead = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    YR::Music::beforeOpen = HoldRead;
    theme.Queue_Song(THEME_FIRST);
    theme.AI();
    Require(WaitForSingleObject(entered, 3000) == WAIT_OBJECT_0, "read pending on worker");
    theme.AI();
    theme.Queue_Song(secondTheme);
    theme.AI();
    Require(!starts && theme.What_Is_Playing() == secondTheme, "last request wins during a blocked read");
    SetEvent(releaseRead);
    WaitForStart(theme, 1);
    Require(pcm == secondPCM, "never publish stale audio");
    FinishTrack();
    ResetEvent(entered);
    ResetEvent(releaseRead);
    theme.AI();
    Require(WaitForSingleObject(entered, 3000) == WAIT_OBJECT_0, "automatic advance pending");
    theme.Stop(true);
    SetEvent(releaseRead);
    theme.AI();
    Require(starts == 1 && theme.What_Is_Playing() == THEME_NONE, "cancel preparation on stop");
    Close(theme);
    YR::Music::beforeOpen = nullptr;
    CloseHandle(entered);
    CloseHandle(releaseRead);
}

void CheckUnreadable(ThemeClass& theme)
{
    Open(theme);
    for (auto name : {"av03_a.WAV", "av03_b.WAV"}) {
        auto file = std::fopen(name, "wb");
        Require(file && std::fwrite("bad!", 1, 4, file) == 4 && !std::fclose(file), "replace damaged track");
    }
    theme.Scan();
    Require(!theme.Is_Allowed(THEME_FIRST) && !theme.Is_Allowed(secondTheme)
        && !YR::Music::lastScan.recorded, "unparseable headers do not enter the playlist or cache");
    theme.Queue_Song(THEME_PICK_ANOTHER);
    theme.AI();
    Require(!starts && !theme.Still_Playing(), "keep an automatic selection pending across an empty scan");
    MakeWave("av03_b.WAV", secondPCM);
    theme.Scan();
    WaitForStart(theme, 1);
    Require(pcm == secondPCM, "resume after the only readable track is restored");
    Close(theme);
}

void CheckChannel(ThemeClass& theme)
{
    Open(theme);
    YR::Music::beforeOpen = [] { ++opens; };
    const auto reject = [&](ThemeType track, unsigned attempt) {
        rejectStart = true;
        theme.Queue_Song(track);
        const auto deadline = GetTickCount64() + 3000;
        while (refused < attempt && GetTickCount64() < deadline) {
            theme.AI();
            if (refused < attempt) Sleep(1);
        }
        Require(refused == attempt && theme.Is_Allowed(track) && !theme.Still_Playing(),
            "driver failure leaves a valid prepared song pending");
        rejectStart = false;
    };
    reject(THEME_FIRST, 1);
    Advance(999);
    theme.AI();
    Require(!starts && opens == 1, "do not hammer the driver or re-open the file");
    Advance(1);
    WaitForStart(theme, 1);
    Require(pcm == firstPCM && opens == 1, "start a previously primed track from the first sample");
    FinishTrack();
    reject(secondTheme, 2);
    theme.Queue_Song(THEME_FIRST);
    WaitForStart(theme, 2);
    Require(pcm == firstPCM && opens == 3, "new selection cancels an outstanding retry");
    Close(theme);
    YR::Music::beforeOpen = nullptr;
}

void CheckPause(ThemeClass& theme)
{
    Open(theme);
    theme.Queue_Song(THEME_FIRST);
    theme.AI();
    AudioStreamerPauseAllStreams();
    theme.AI();
    Require(!starts, "do not publish music while the driver is paused");
    AudioStreamerResumeAllStreams();
    WaitForStart(theme, 1);
    Require(pcm == firstPCM, "resume the original request");
    FinishTrack();
    MakeWave("av03_b.WAV", 0x76, 2048);
    theme.Queue_Song(secondTheme);
    WaitForStart(theme, 2);
    Require(pcm == 0x76, "resolve a replaced member using the game filesystem");
    Close(theme);
}

#if defined(YR_HAVE_AUDIO_OGG)
void CheckOgg(ThemeClass& theme, const char* fixture)
{
    Require(CopyFileA(fixture, "av03_a.ogg", FALSE), "install the Vorbis override fixture");
    Open(theme);
    Require(theme.Track_Length(THEME_FIRST) == 1, "valid OGG overrides the short WAV");
    theme.Scan();
    Require(YR::Music::lastScan.hits == 2 && theme.Track_Length(THEME_FIRST) == 1,
        "warm OGG and WAV duration lookup");
    theme.Queue_Song(THEME_FIRST);
    WaitForStart(theme, 1);
    Require(channel.sample->Format->Rate == 22050 && channel.sample->Format->Channels == 1,
        "publish the decoded OGG, not the underlying stereo WAV");
    Close(theme);
    MakeWave("av03_a.ogg", 0x77);
    Open(theme);
    Require(!theme.Track_Length(THEME_FIRST), "invalid OGG falls back to the stereo WAV");
    theme.Queue_Song(THEME_FIRST);
    WaitForStart(theme, 2);
    Require(pcm == firstPCM && channel.sample->Format->Rate == 44100, "WAV fallback survives async open");
    Close(theme);
    Require(std::remove("av03_a.ogg") == 0, "close the OGG stream and fixture");
}
#endif

void CheckReopen(ThemeClass& theme)
{
    DWORD before;
    Require(GetProcessHandleCount(GetCurrentProcess(), &before), "record initial handles");
    for (int i = 0; i < 8; ++i) {
        Open(theme);
        Play(theme, secondTheme, secondPCM);
        theme.Queue_Song(THEME_PICK_ANOTHER);
        finishOnCallback = true;
        Close(theme);
        Require(!finishOnCallback, "service a natural track completion during teardown");
        Require(theme.What_Is_Playing() == THEME_NONE, "clear current and queued music when freeing the catalogue");
        theme.Free_Themes();
        catalogueSize = 1;
        Open(theme);
        theme.AI();
        Require(!theme.Still_Playing(), "a new catalogue starts without an old queued track");
        Play(theme, THEME_FIRST, firstPCM);
        Close(theme);
        catalogueSize = 2;
    }
    DWORD after;
    Require(GetProcessHandleCount(GetCurrentProcess(), &after) && after == before,
        "repeated music reopen leaves no WAV handles");
}
}

// Keep the game-facing Theme, WPAudio and loose-file implementations in the
// executable. Supply the surrounding catalogue, game state and CD/MIX seams.
ThemeClass Theme;
namespace GameExtensions::Battle { void ForgetMusic() noexcept {} }
SessionClass Session;
GameOptionsClass Options;
Random2Class NonCriticalRandomNumber;
HouseClass* PlayerPtr;
ScenarioClass* Scen;
bool ScoresPresent = true;
bool DAT_00A8ED64;
char DAT_00889F64[] = "";
int ScenarioInit;
AudioAttribs* AudioScoreAttribs = &score;
AudioAttribs* AudioFadeAttribs = &fade;

TimeStamp AudioGetTime() { return now; }
AudioDevice* AudioGetDevice() { return &device; }
int FUN_00407000() { return 1; }
void __cdecl FUN_004068E0(const char*, ...) {}
void Call_Back()
{
    Advance(100);
    if (finishOnCallback) {
        finishOnCallback = false;
        FinishTrack();
    }
    Theme.AI();
}
int SystemTimerClass::operator()() const { return 0; }

namespace fastmath {
    double sqrt(double value) { return std::sqrt(value); }
    double tan(double value) { return std::tan(value); }
    double atan(double value) { return std::atan(value); }
}

SessionClass::SessionClass() : Type(GAME_SKIRMISH) {}
SessionClass::~SessionClass() = default;
OptionsClass::OptionsClass() = default;
SessionOptionsClass::SessionOptionsClass() = default;
MessageListClass::MessageListClass() = default;
MessageListClass::~MessageListClass() = default;
IPXAddressClass::IPXAddressClass() = default;
Wstring::~Wstring() = default;
char* Wstring::text() const { std::abort(); }

bool CD::_OverrideSwap = true;
DiskID CD::RequiredCD = DISK_GDI;
DiskID CD::Get_Current_Disk(int) { return DISK_GDI; }
bool CD::Force_Available(DiskID) { return false; }
bool CD::Request_Disk(DiskID) { return false; }
bool CD::Swap(DiskID) { return false; }
bool DiskSwap::Force_Available(DiskID) { return false; }
bool DiskSwap::Request_Disk(DiskID) { return false; }
bool DiskSwap::Swap(DiskID) { return false; }
DiskID DiskSwap::Get_Disk_ID(int, int) { return DISK_ANY; }
bool MixFileClass::Offset(const char*, void**, MixFileClass**, int*, int*) { return false; }

INIClass::~INIClass() = default;
INIClass::INISection::~INISection() = default;
void INIClass::Reset() {}
int INIClass::Entry_Count(const char*) const { return catalogueSize; }
const char* INIClass::Get_Entry(const char*, int index) const { return index == 0 ? firstName : secondName; }
int INIClass::Get_Int(const char*, const char*, int fallback) const { return fallback; }
bool INIClass::Get_Bool(const char*, const char*, bool fallback) const { return fallback; }
int INIClass::ReadStringtableEntry(const char*, const char*, wchar_t*, int) const { return 0; }
INIClass::INISection* INIClass::Find_Section(const char*) const
{
    static char name[] = "Themes";
    static INISection present(name);
    return &present;
}
INIClass::INIEntry* INIClass::Find_Entry(const char*, const char*) const { return nullptr; }
int INIClass::Get_String(const char* section, const char* key, const char*, char* buffer, int size) const
{
    return std::snprintf(buffer, size, "%s", std::strcmp(section, "Themes") == 0 ? key : section);
}
SideType CCINIClass::Get_Side(const char*, const char*, SideType fallback) const { return fallback; }

int main(int argc, char** argv)
{
    Require(argc == 2 || argc == 3, "select a lifecycle scenario");
    MakeWave("av03_a.WAV", firstPCM);
    MakeWave("av03_b.WAV", secondPCM);
    SetUp();
    if (std::strcmp(argv[1], "switch") == 0) CheckSwitch(Theme);
    else if (std::strcmp(argv[1], "restart-fading") == 0) CheckRestartFading(Theme);
    else if (std::strcmp(argv[1], "stop-fading") == 0) CheckStopFading(Theme);
    else if (std::strcmp(argv[1], "missing-during-fade") == 0) CheckMissingThemeWhileFading(Theme);
    else if (std::strcmp(argv[1], "reopen") == 0) CheckReopen(Theme);
    else if (std::strcmp(argv[1], "cache") == 0) CheckCache(Theme);
    else if (std::strcmp(argv[1], "cancel") == 0) CheckCancel(Theme);
    else if (std::strcmp(argv[1], "pause") == 0) CheckPause(Theme);
    else if (std::strcmp(argv[1], "channel") == 0) CheckChannel(Theme);
    else if (std::strcmp(argv[1], "unreadable") == 0) CheckUnreadable(Theme);
#if defined(YR_HAVE_AUDIO_OGG)
    else if (argc == 3 && std::strcmp(argv[1], "ogg") == 0) CheckOgg(Theme, argv[2]);
#endif
    else Require(false, "unknown lifecycle scenario");
    AudioStreamerDeinit();
    DeleteCriticalSection(&driverLock);
    Require(std::remove("av03_a.WAV") == 0 && std::remove("av03_b.WAV") == 0,
        "release both WAV files before shutdown");
    std::printf("PASS: Theme %s\n", argv[1]);
}
