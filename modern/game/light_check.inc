// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
static void LooseWaveChecks()
{
    char name[64], path[72];
    std::snprintf(name, sizeof(name), "yr-audio-check-%lu", GetCurrentProcessId());
    std::snprintf(path, sizeof(path), "%s.wav", name);
    const HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    Check(file != INVALID_HANDLE_VALUE, "create isolated loose sound fixture");
    if (file == INVALID_HANDLE_VALUE) return;
    // A one-byte, padded metadata chunk precedes mono PCM data.
    const unsigned char wave[] = {
        'R','I','F','F',50,0,0,0,'W','A','V','E','J','U','N','K',1,0,0,0,7,0,
        'f','m','t',' ',16,0,0,0,1,0,1,0,0x40,0x1f,0,0,0x40,0x1f,0,0,1,0,8,0,
        'd','a','t','a',4,0,0,0,1,2,3,4
    };
    DWORD written = 0;
    Check(WriteFile(file, wave, sizeof(wave), &written, nullptr) && written == sizeof(wave),
        "write loose wave metadata and PCM payload");
    CloseHandle(file);
    auto *bank = new AudioIDXData{};
    bank->SampleCount = 1;
    bank->Samples = new AudioIDXEntry[1]{};
    strcpy_s(bank->Samples[0].Name, "stock");
    const int id = bank->FindSampleIndex(name);
    Check(id == 1 && bank->FindSampleIndex(name) == id && bank->FindSampleIndex("STOCK") == 0 &&
        !strcmp(bank->GetSampleName(id), name), "loose WAV IDs stable alongside packed samples and long names");
    AudioFormat fmt{};
    unsigned char data[8]{};
    Check(bank->OpenSample(id) && bank->GetSampleInformation(id, &fmt) && fmt.Channels == 1 &&
        fmt.Rate == 8000 && fmt.SampleWidth == 1 && bank->GetSampleSize(id) == 4 &&
        bank->ReadSample(data, sizeof(data)) == 4 && data[0] == 1 && data[3] == 4,
        "loose samples skip RIFF padding and read only the payload");
    bank->ClearCurrentSample();
    // A single loose sample exercises invalidation while its old generation
    // is still referenced. Releasing it must not remove the replacement.
    auto *cache = AudioCacheCreate(bank, 4096, 2, 256);
    auto *first = AudioCacheLoadItem(cache, id);
    Check(first && AudioCacheLoadItem(cache, id) == first, "cached WAV ID hit");
    if (first) {
        AudioCacheItemLock(first);
        AudioCacheInvalidate(cache);
        Check(!AudioCacheGetItem(cache, id) && !AudioCacheFreeOldestItem(cache), "invalidated playing sample stays locked");
        auto *second = AudioCacheLoadItem(cache, id);
        AudioCacheItemUnlock(first);
        Check(second && first != second && AudioCacheFreeOldestItem(cache) &&
            AudioCacheGetItem(cache, id) == second, "old generation eviction preserves new ID");
    }
    Check(!AudioCacheLoadItem(cache, -1) && !AudioCacheLoadItem(cache, INT_MAX), "invalid IDs never enter the index");
    AudioChannelDriver driver{};
    driver.openChannel = driver.closeChannel = driver.lock = driver.unlock = [](AudioChannel *) { return 0; };
    AudioDevice device{};
    device.driver = &driver;
    ListInit(&device.channelList);
    for (int limit : {100, 32, 15}) {
        device.maxChannels = limit;
        Check(AudioCreateGameChannels(&device) == (limit >= 16) && device.channels == (limit > 64 ? 64 : limit),
            "channel creation honors requested capacity and partial driver capacity");
        AudioDeviceDestroyAllChannels(&device, AUDIO_CHANNEL_TYPE_ALL);
        Check(!device.channels, "channel release allows device reopen");
    }
    auto *savedBank = AudioIDXData::Instance;
    Check(AudioEventSetUp(&device, bank) != 0, "initialize event pool without live sound");
    auto *type = Audio_Event_Type_Find("TestAudioCapacity");
    int added = 0;
    while (added < 129 && type->Audio_Event_Type_Add_Sample(name)) ++added;
    Check(added == 128 && type->NumSamples == 128 && type->SampleIndex[127] == id, "128 samples and bounded overflow");
    int count = 0;
    while (count < 1025 && AudioEventCreate(type)) ++count;
    Check(count == 1024, "1024 pooled events and bounded overflow");
    AudioEventCloseDown();
    AudioIDXData::Instance = savedBank;
    Check(!bank->CurrentSampleFile && !bank->ExternalFile && DeleteFileA(path),
        "loose sample close releases the file");
    Check(AudioCacheLoadItem(cache, id) != nullptr, "warm cache avoids reopening a removed WAV");
    AudioCacheInvalidate(cache);
    Check(!AudioCacheLoadItem(cache, id) && !AudioCacheGetItem(cache, id), "failed reload leaves the slot empty");
    AudioCacheDestroy(cache);
    Check(!bank->OpenSample(id) && !bank->CurrentSampleFile && !bank->CurrentSampleSize &&
        !bank->OpenSample(-1) && !bank->OpenSample(2), "missing WAV and invalid sample IDs fail cleanly");
    bank->Destroy();
}

static void SensorDelayChecks()
{
    LooseWaveChecks();
    const int savedFrame = Frame;
    const int stealth = Rule->StealthSpeakFrames;
    const int underground = Rule->SubterraneanSpeakFrames;
    Frame = 100;
    HouseTypeClass country("VOICECOUNTRY");
    HouseClass player(&country);
    Rule->StealthSpeakFrames = Rule->SubterraneanSpeakFrames = 0;
    Check(player.Allow_Sensor_Announcement(true) && player.Allow_Sensor_Announcement(true),
        "zero sensor delay permits consecutive announcements");
    CCINIClass ini;
    ini.Put_String("AudioVisual", "StealthSpeakDelay", "0.01");
    ini.Put_String("AudioVisual", "SubterraneanSpeakDelay", "0.02");
    Rule->Read_Sensor_Delays(ini);
    Check(Rule->StealthSpeakFrames == 9 && Rule->SubterraneanSpeakFrames == 18,
        "sensor delays convert fractional minutes to game frames");
    Check(player.Allow_Sensor_Announcement(true) && !player.Allow_Sensor_Announcement(true) &&
        player.Allow_Sensor_Announcement(false) && !player.Allow_Sensor_Announcement(false),
        "sensor announcements use two independent listener timers");
    Frame += 8;
    Check(!player.Allow_Sensor_Announcement(true), "suppressed sensor contacts do not extend cooldown");
    ++Frame;
    Check(player.Allow_Sensor_Announcement(true) && !player.Allow_Sensor_Announcement(false),
        "only stealth announcement expires on frame nine");
    Frame += 9;
    Check(player.Allow_Sensor_Announcement(false), "underground announcement expires on frame eighteen");
    CCINIClass overlay;
    overlay.Put_String("AudioVisual", "StealthSpeakDelay", "-2");
    Rule->Read_Sensor_Delays(overlay);
    Check(Rule->StealthSpeakFrames == 0 && Rule->SubterraneanSpeakFrames == 18,
        "negative delay disabled and absent overlay key retained");
    Rule->StealthSpeakFrames = stealth;
    Rule->SubterraneanSpeakFrames = underground;
    Frame = savedFrame;
}
