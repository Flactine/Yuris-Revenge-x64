// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the private DirectSound prefill path without a device or game files.
#include "drv_dsnd.cpp"
#include "audcache.h"
#include "voc.h"
#include "random.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>

HWND MainWindow;
AudioAttribs *Audio_Global_Levels, *AudioVoiceAttribs, *AudioScoreAttribs, *AudioSoundAttribs;
AudioAttribs *DAT_0087E74C, *AudioGroupAttribs2, *AudioFadeAttribs, *AudioGroupAttribs1;
AudioDevice* AudioGetDevice() { return nullptr; }
namespace fastmath {
double sqrt(double x) { return std::sqrt(x); }
double tan(double x) { return std::tan(x); }
double atan(double x) { return std::atan(x); }
}
Random2Class NonCriticalRandomNumber(382);
int Audio_Static_Sound_Count, Audio_Static_Sound_Maximum;
int AudioEventSetUp(AudioDevice*, AudioIDXData*);
void AudioEventCloseDown();
void AudioServiceAllEvents();
void AudioEventSetVolume(AudioEvent*, int);
extern int AudioEventsCount;

static AudioFormat testFormat;
static int sampleId;
int AudioIDXData::FindSampleIndex(const char*) { return -1; }
int AudioIDXData::OpenSample(int id)
{
    sampleId = id;
    CurrentSampleSize = testFormat.BlockSize;
    return 1;
}
int AudioIDXData::ReadSample(void* data, int bytes)
{
    std::memset(data, 0, bytes);
    *static_cast<unsigned char*>(data) = static_cast<unsigned char>(sampleId);
    return bytes;
}
AudioFormat* AudioIDXData::GetSampleInformation(int, AudioFormat* format)
{
    *format = testFormat;
    return format;
}
void AudioIDXData::ClearCurrentSample() { CurrentSampleSize = 0; }

namespace FrameCost {
static long long now = 1;
static unsigned frame;
long long Now() { return ++now; }
long long Record(Stage, long long) { return Now(); }
void RecordAudioMiss(int, long long) {}
SceneSample CaptureScene() { return {2, frame, 0}; }
}

namespace {
void Require(bool ok, const char* reason)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", reason);
        std::exit(1);
    }
}

struct Buffer final : IDirectSoundBuffer {
    unsigned char pcm[512]{};
    char trace[64]{};
    unsigned count{};
    bool failPlay{};
    HRESULT lockResult = DS_OK;
    int failures = 0;
    long long delay{};

    HRESULT Step(char op)
    {
        Require(count + 1 < sizeof(trace), "bounded DS trace");
        trace[count++] = op;
        trace[count] = 0;
        return DS_OK;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override { return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
    ULONG STDMETHODCALLTYPE Release() override { return 0; }
    HRESULT STDMETHODCALLTYPE GetCaps(LPDSBCAPS) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetFormat(LPWAVEFORMATEX, DWORD, DWORD*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetVolume(LONG*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetPan(LONG*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetFrequency(DWORD*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetStatus(DWORD*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Initialize(LPDIRECTSOUND, LPCDSBUFFERDESC) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetFormat(LPCWAVEFORMATEX) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Restore() override { return Step('R'); }
    HRESULT STDMETHODCALLTYPE SetCurrentPosition(DWORD) override { return Step('S'); }
    HRESULT STDMETHODCALLTYPE GetCurrentPosition(DWORD* play, DWORD* write) override
    {
        *play = *write = 0;
        return Step('G');
    }
    HRESULT STDMETHODCALLTYPE Lock(DWORD pos, DWORD size, void** p, DWORD* bytes, void** q, DWORD* rest, DWORD) override
    {
        if (failures > 0) {
            --failures;
            Step('L');
            return lockResult;
        }
        Require(!pos && size == sizeof(pcm), "whole buffer prefill");
        *p = pcm;
        *bytes = size;
        *q = nullptr;
        *rest = 0;
        return Step('L');
    }
    HRESULT STDMETHODCALLTYPE Unlock(void*, DWORD, void*, DWORD) override { return Step('U'); }
    HRESULT STDMETHODCALLTYPE SetVolume(LONG) override { return Step('V'); }
    HRESULT STDMETHODCALLTYPE SetPan(LONG) override { return Step('A'); }
    HRESULT STDMETHODCALLTYPE SetFrequency(DWORD) override { return Step('F'); }
    HRESULT STDMETHODCALLTYPE Play(DWORD, DWORD, DWORD) override
    {
        FrameCost::now += delay;
        Step('P');
        return failPlay ? E_FAIL : DS_OK;
    }
    HRESULT STDMETHODCALLTYPE Stop() override { return Step('T'); }
};

void CheckLockRecovery()
{
    Buffer buffer;
    AUD_DRV_CHAN channel{};
    channel.dsbuf = &buffer;
    channel.buf_size = sizeof(buffer.pcm);
    channel.src_left = 73;
    auto attempt = [&](HRESULT result, int failures, unsigned bytes, bool success, const char* expected) {
        buffer.lockResult = result;
        buffer.failures = failures;
        buffer.count = 0;
        unsigned char *one = nullptr, *two = nullptr;
        DWORD first = 0, second = 0;
        const bool ok = AUD_lock_buffer(&channel, 0, bytes, &one, &first, &two, &second) != FALSE;
        Require(ok == success && !std::strcmp(buffer.trace, expected) && channel.src_left == 73,
            "retry only lost full buffers and preserve source position");
        if (ok) buffer.Unlock(one, first, two, second);
    };
    attempt(E_FAIL, 1, 512, false, "L");
    attempt(DSERR_BUFFERLOST, 1, 512, true, "LRSL");
    attempt(DSERR_BUFFERLOST, 1, 128, false, "LR");
    attempt(DSERR_BUFFERLOST, 4, 512, false, "LRSLRSLRSL");
}

void CheckEvents(bool capture, const wchar_t* file)
{
    SetEnvironmentVariableW(L"YR_X64_AUDIO_COST", capture ? file : nullptr);
    FrameCost::active = true;
    FrameCost::frame = 100;
    NonCriticalRandomNumber = Random2Class(382);
    Random2Class expected(382);
    AudioDevice device{};
    AudioIDXData bank{};
    bank.SampleCount = 4;
    device.driver = AudioSystemDSD->driver;
    device.maxChannels = 1;
    ListInit(&device.channelList);
    AudioAttribsInit(&device.Attribs);
    testFormat = {mAUDIO_FORMAT_PCM, AUDIO_COMPRESS_IMA_ADPCM, 22050, 1, 2, 0, 256};
    device.DefaultFormat = testFormat;
    InitializeCriticalSection(&thread_access);
    auto* channel = AudioDeviceCreateChannel(&device);
    Require(channel && AudioEventSetUp(&device, &bank), "audio open");
    Buffer buffer;
    LARGE_INTEGER hz;
    QueryPerformanceFrequency(&hz);
    buffer.delay = hz.QuadPart / 250; // Advance the test clock 4 ms only inside Play.
    channel->drvData->dsbuf = &buffer;
    channel->drvData->format = testFormat;
    channel->drvData->frame_bytes = sizeof(buffer.pcm) / 4;
    channel->drvData->buf_size = sizeof(buffer.pcm);
    VocClass type{};
    type.SamplesOK = 1;
    type.Control = AUDIO_EVENT_CTRL_ALL | AUDIO_EVENT_CTRL_RANDOM;
    type.NumSamples = 3;
    type.SampleIndex[0] = 1;
    type.SampleIndex[1] = 2;
    type.SampleIndex[2] = 3;
    type.Priority = 2;
    type.MinFDelta = -2;
    type.MaxFDelta = 2;
    type.VShift = 10;
    AudioLevelInit(&type.Volume, AUDIO_LEVEL_MAX);
    auto request = [&](int adjustment, const char* trace) {
        buffer.count = 0;
        buffer.trace[0] = 0;
        auto* event = AudioEventCreate(&type);
        Require(event, "create event");
        event->adjustPriority = adjustment;
        AudioEventSetVolume(event, AUDIO_LEVEL_MAX);
        AudioServiceAllEvents();
        Require(!AudioEventCost::current && !std::strcmp(buffer.trace, trace), "DS call order and capture lifetime");
        if (*trace) {
            expected(-2, 2);
            expected(0, 10);
            expected(0, 2); // availability probe consumes a draw too
            Require(buffer.pcm[0] == 1 + expected(0, 2), "selected sample reaches prefill");
        }
        Require(expected.Diagnostic_State_Hash() == NonCriticalRandomNumber.Diagnostic_State_Hash(),
            "priority rejection and starts preserve RNG order");
        ++FrameCost::frame;
    };
    request(0, "SGGLUVAFP");
    Require(type.maxVol == NUM_BUCKETS_VOL - 1, "full volume stays in the final bucket");
    request(-1, "");
    Require(AudioEventsCount == 1, "lower priority rejected");
    buffer.failPlay = true;
    request(0, "TSGGLUVAFP");
    Require(!AudioEventsCount && !channel->Data && !(channel->Control.Status & mAUDIO_CTRL_BUSY),
        "equal priority preemption and failed Play release the channel");
    FrameCost::active = false;
    buffer.failPlay = false;
    request(0, "SGGLUVAFP");
    if (capture) {
        AudioEventCost::Flush();
        AudioEventCost::Flush();
        FrameCost::active = true;
        for (unsigned i = 0; i < 130; ++i) request(0, "TSGGLUVAFP");
        FrameCost::active = false;
    }
    AudioEventCloseDown();
    Require(!AudioEventsCount && !channel->Data, "shutdown after retry");
    AudioDeviceDestroyAllChannels(&device, AUDIO_CHANNEL_TYPE_ALL);
    DeleteCriticalSection(&thread_access);
    AudioIDXData::Instance = nullptr;
}

void CheckReport()
{
    wchar_t file[MAX_PATH];
    Require(GetTempFileNameW(L".", L"wpa", 0, file), "reserve test report");
    CheckEvents(false, file);
    CheckEvents(true, file);
    FILE* report = _wfopen(file, L"r");
    char row[512];
    Require(report && std::fgets(row, sizeof(row), report) && std::strstr(row, "play_us"), "report header");
    for (unsigned rowIndex = 0; rowIndex < 130; ++rowIndex) {
        // Two explicit flush rows followed by the last 128 of 130 services.
        const unsigned frame = rowIndex < 2 ? 100 + rowIndex * 2 : 104 + rowIndex;
        Require(std::fgets(row, sizeof(row), report), "slow service row");
        unsigned fields[20]{};
        char* field = row;
        for (auto& value : fields) {
            char* end;
            value = std::strtoul(field, &end, 10);
            Require(end != field, "numeric report field");
            field = end + 1;
        }
        Require(fields[1] == 3 && fields[2] == frame && fields[3] == 1 && fields[4] >= 4
            && fields[5] == 1 && !fields[6] && fields[7] == 1 && fields[8] == 512
            && fields[9] >= fields[19] && fields[19] >= 3999, "measured Play delay and channel counters");
    }
    Require(!std::fgets(row, sizeof(row), report), "disabled and fast calls excluded");
    std::fclose(report);
    Require(DeleteFileW(file), "release fixture report");
}

// Independent scalar oracle: truncate each term before summing, then saturate.
short Reference(int code, IMA_DATA& state)
{
    constexpr int changes[] = {-1, -1, -1, -1, 2, 4, 6, 8};
    int step = imaStepSizeTable[state.index];
    int delta = step / 8;
    if (code & 1) delta += step / 4;
    if (code & 2) delta += step / 2;
    if (code & 4) delta += step;
    int sample = state.previousValue + (code >= 8 ? -delta : delta);
    state.previousValue = sample > 32767 ? 32767 : sample < -32768 ? -32768 : sample;
    int index = state.index + changes[code % 8];
    state.index = index > 88 ? 88 : index < 0 ? 0 : index;
    return static_cast<short>(state.previousValue);
}

void CheckCodes()
{
    constexpr int starts[] = {-32768, -32767, -12345, -1, 0, 1, 12345, 32766, 32767};
    for (int index = 0; index < 89; ++index) {
        for (unsigned char code = 0; code < 16; ++code) {
            for (int start : starts) {
                IMA_DATA actual{start, index}, expected = actual;
                Require(ImaAdpcmDecode(code, &actual) == Reference(code, expected)
                        && actual.previousValue == expected.previousValue && actual.index == expected.index,
                    "nibble, predictor and next index");
            }
        }
    }
}

struct Block {
    AUD_DRV_CHAN driver{};
    unsigned char input[512]{};
    short output[1024]{};

    explicit Block(int channels)
    {
        auto& transfer = driver.transfer_data;
        transfer.in = input;
        transfer.in_bytes = 256 * channels;
        transfer.out = reinterpret_cast<unsigned char*>(output);
        transfer.channels = channels;
        input[0] = 0x01;
        input[1] = 0x80;
        input[2] = 88;
        if (channels == 2) {
            input[4] = 0xff;
            input[5] = 0x7f;
        }
        unsigned seed = 382;
        for (int i = 4 * channels; i < transfer.in_bytes; ++i) {
            seed = 1664525 * seed + 1013904223;
            input[i] = static_cast<unsigned char>(seed >> 24);
        }
    }

    void Check()
    {
        auto& transfer = driver.transfer_data;
        const int channels = transfer.channels;
        --transfer.in_bytes;
        Require(!IMA_decode_block(&driver), "incomplete final group");
        ++transfer.in_bytes;
        input[2] = 89;
        Require(!IMA_decode_block(&driver), "bad step index");
        input[2] = 88;
        input[3] = 1;
        Require(!IMA_decode_block(&driver), "reserved field");
        input[3] = 0;
        Require(IMA_decode_block(&driver) && transfer.out_bytes == 505 * channels * 2, "block reset and size");
        IMA_DATA states[] = {{-32767, 88}, {32767, 0}};
        for (int ch = 0; ch < channels; ++ch) {
            Require(output[ch] == states[ch].previousValue, "initial predictor");
            for (int sample = 0; sample < 504; ++sample) {
                const int offset = 4 * channels * (1 + sample / 8) + 4 * ch + sample % 8 / 2;
                const int code = (input[offset] >> (4 * (sample % 2))) & 15;
                Require(output[(sample + 1) * channels + ch] == Reference(code, states[ch]),
                    "interleaved PCM output");
            }
            Require(transfer.ima[ch].index == states[ch].index
                    && transfer.ima[ch].previousValue == states[ch].previousValue, "end of block state");
        }
    }
};

// A warm start resets the transfer cursor, but reuses both scratch buffers.
// Feed 48 different blocks and stop partway through the last decoded block.
void CheckPrefill(int channels, bool measure)
{
    Block block(channels);
    AudioFormat format{};
    format.Channels = channels;
    format.Compression = AUDIO_COMPRESS_IMA_ADPCM;
    format.BlockSize = block.driver.transfer_data.in_bytes;
    AudioSample sample{};
    AudioChannel channel{};
    sample.Format = &format;
    channel.sample = &sample;
    auto& driver = block.driver;
    driver.chan = &channel;
    auto& data = driver.transfer_data;
    data.in_size = sizeof(block.input);
    unsigned char scratch[(512 + 32) * 4]{};
    data.out = scratch;
    data.out_size = sizeof(scratch);
    unsigned char source[48 * 512], pcm[48 * 2020];
    const int srcSize = 48 * format.BlockSize;
    const int outputSize = 48 * 1010 * channels;
    for (int i = 0; i < srcSize; ++i) {
        const int offset = i % format.BlockSize;
        source[i] = block.input[offset];
        if (offset >= 4 * channels) source[i] ^= static_cast<unsigned char>(i / format.BlockSize * 37);
    }
    const int prefillBytes = channels == 1 ? 45056 : 86016;
    auto run = [&] {
        AUD_new_buffer_src(&driver);
        int read = srcSize, written = prefillBytes;
        Require(driver.transfer(&driver, pcm, &written, source, &read) && written == prefillBytes
            && data.pending && data.out_bytes_left > 0, "partial block held across prefill");
        return read;
    };
    const int consumed = run();
    int read = srcSize - consumed, written = outputSize - prefillBytes;
    Require(driver.transfer(&driver, pcm + prefillBytes, &written, source + consumed, &read)
            && read + consumed == srcSize && written + prefillBytes == outputSize, "resume after prefill");
    for (int i = 0; i < 48; ++i) {
        Block expected(channels);
        std::memcpy(expected.input, source + i * format.BlockSize, format.BlockSize);
        expected.Check();
        Require(!std::memcmp(expected.output, pcm + i * 1010 * channels, 1010 * channels),
            "continued PCM matches scalar oracle");
    }
    if (!measure) return;
    LARGE_INTEGER frequency, start, end;
    QueryPerformanceFrequency(&frequency);
    constexpr int iterations = 256;
    QueryPerformanceCounter(&start);
    for (int i = 0; i < iterations; ++i) run();
    QueryPerformanceCounter(&end);
    std::printf("%d channels, %d bytes, %.3f us/prefill\n", channels, prefillBytes,
        (end.QuadPart - start.QuadPart) * 1e6 / frequency.QuadPart / iterations);
}
}

int main(int argc, char** argv)
{
    CheckLockRecovery();
    CheckReport();
    CheckCodes();
    Block(1).Check();
    Block(2).Check();
    const bool measure = argc == 2 && !std::strcmp(argv[1], "--bench");
    CheckPrefill(1, measure);
    CheckPrefill(2, measure);
    std::puts("Audio event, driver timing and decoder checks passed.");
}
