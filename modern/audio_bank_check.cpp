// SPDX-License-Identifier: GPL-3.0-or-later
// Link against the native game objects without launching the game or opening a device.
#include "always.h"
#include "cd.h"
#include "ini.h"
#include "mixfile.h"
#include "pk.h"
#include "ramfile.h"
#include "audcache.h"
#include "audio_prefetch.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

extern const char Keys[];

namespace {
void Check(bool ok, const char* why)
{
    if (!ok) {
        std::fprintf(stderr, "FAIL %s\n", why);
        std::exit(1);
    }
}

AudioCache* NewCache(AudioIDXData* bank)
{
    auto* cache = AudioCacheCreate(bank, 16 * 1024 * 1024, 768, 8192);
    Check(cache, "event cache allocation");
    return cache;
}

void Compare(AudioIDXData* bank)
{
    auto* cache = NewCache(bank);
    std::vector<unsigned char> expected;
    long long bytes = 0, pages = 0;
    for (int id = 0; id < bank->SampleCount; ++id) {
        const int size = bank->GetSampleSize(id);
        Check(size > 0 && bank->OpenSample(id) && AudioPrefetch::DiskSample(*bank), "disk-backed bank");
        expected.resize(size);
        Check(bank->ReadSample(expected.data(), size) == size, "reference read");
        bank->ClearCurrentSample();
        if (AudioPrefetch::Enabled(bank)) AudioPrefetch::Request(*bank, id);
        auto* item = AudioCacheLoadItem(cache, id);
        Check(item && item->sample.Bytes == size && !bank->CurrentSampleFile, "load complete sample");
        int offset = 0;
        for (auto* frame = AudioSampleFirstFrame(&item->sample); frame;
             frame = reinterpret_cast<AudioFrame*>(ListNodeNext(&frame->nd))) {
            Check(frame->Bytes > 0 && frame->Bytes <= size - offset &&
                !std::memcmp(frame->Data, expected.data() + offset, frame->Bytes), "identical page contents");
            offset += frame->Bytes;
            ++pages;
        }
        Check(offset == size, "all pages present");
        bytes += size;
    }
    AudioCacheDestroy(cache);
    const auto counts = AudioPrefetch::Drain(bank);
    Check(counts.completed == counts.submitted && (!AudioPrefetch::Enabled(bank) || counts.submitted),
        "complete independent reads");
    std::printf("samples=%d bytes=%lld pages=%lld hints=%llu/%llu\n", bank->SampleCount, bytes, pages,
        counts.completed, counts.submitted);
}

void Measure(AudioIDXData* bank)
{
    using Clock = std::chrono::steady_clock;
    for (int round = 0; round < 6; ++round) {
        const auto start = Clock::now();
        auto* cache = NewCache(bank);
        for (int id = 0; id < bank->SampleCount; ++id) {
            Check(AudioCacheLoadItem(cache, id), "load on fresh cache");
        }
        AudioCacheDestroy(cache);
        const auto us = std::chrono::duration<double, std::micro>(Clock::now() - start).count();
        std::printf("warm file round=%d us/miss %.3f\n", round, us / bank->SampleCount);
    }
}
}

int main(int argc, char** argv)
{
    if (argc != 2 && (argc != 3 || std::strcmp(argv[2], "--bench"))) {
        std::fputs("usage: audio_bank_check ARCHIVE [--bench]\n", stderr);
        return 2;
    }
    CD::Override_Swap(true);
    RAMFileClass keys(const_cast<char*>(Keys), static_cast<int>(std::strlen(Keys)));
    INIClass ini;
    ini.Load(keys);
    const auto key = ini.Get_PKey(true);
    MixFileClass language(argv[1], &key);
    MixFileClass audio(MixFileClass::Offset("AUDIOMD.MIX") ? "AUDIOMD.MIX" : "AUDIO.MIX", &key);
    auto* bank = AudioIDXData::Create("audio", nullptr);
    Check(bank && bank->SampleCount > 0, "packed samples");
    Compare(bank);
    if (argc == 3) Measure(bank);
    if (AudioPrefetch::Enabled(bank)) AudioPrefetch::Request(*bank, 0);
    bank->Destroy();
    std::puts("Packed audio checks passed.");
}
