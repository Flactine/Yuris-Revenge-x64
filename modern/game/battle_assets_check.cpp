// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "audbag.h"
#include "ccini.h"
#include "cd.h"
#include "crc.h"
#include "mixfile.h"
#include "msanim.h"
#include "game/battle_assets.h"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <stdexcept>

extern CCINIClass RA2MDINI;

namespace {
namespace fs = std::filesystem;
using namespace YR::BattleAssets;
static_assert(Allowance(512 * MiB, 0) == 0);
static_assert(Allowance(600 * MiB, 0) == 88 * MiB);
static_assert(Allowance(8192 * MiB, 0) == 4096 * MiB);
static_assert(Allowance(8192 * MiB, 256) == 256 * MiB);
static_assert(Allowance(8192 * MiB, INT_MAX) == 4096 * MiB);
int failures{};

void Check(bool ok, const char* what)
{
    std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++failures;
}

void Put(const char* name, const void* bytes, size_t size)
{
    FILE* file = std::fopen(name, "wb");
    if (!file) throw std::runtime_error(name);
    const auto written = std::fwrite(bytes, 1, size, file);
    if (std::fclose(file) || written != size) throw std::runtime_error(name);
}

void Shapes()
{
    // One uncompressed frame. Use a theater extension as well as a .shp.
    unsigned char shape[sizeof(SHPStruct) + sizeof(SHPFrame) + 1]{};
    shape[2] = shape[4] = shape[6] = shape[12] = shape[14] = 1;
    shape[sizeof(SHPStruct) + offsetof(SHPFrame, Offset)] = sizeof(shape) - 1;
    shape[sizeof(shape) - 1] = 35;
    Put("piece.tem", shape, sizeof(shape));
    Put("short.shp", shape, sizeof(SHPStruct));
    SHPReference piece("piece.tem"), invalid("short.shp");
    RA2MDINI.Put_Bool("Options", "PreloadBattleAssets", false);
    Prepare();
    Check(!piece.Loaded, "disabled preloading leaves references alone");
    Budget tight{sizeof(shape)-1};
    Counts partial;
    WarmShapes(tight, partial);
    Check(!piece.Loaded && !invalid.Loaded && !partial.bytes && partial.skipped == 1 &&
        partial.failed == 1, "small budget and short file publish no partial shape");
    Budget enough{sizeof(shape)};
    Counts warm;
    WarmShapes(enough, warm);
    Check(piece.Loaded && !invalid.Loaded && warm.loaded == 1 && !enough.remaining &&
        warm.bytes == sizeof(shape), "fully read shape charged exactly once");
    auto* first = piece.Data;
    fs::remove("piece.tem");
    WarmShapes(enough, warm);
    auto* pixel = piece.GetPixels(0);
    Check(piece.GetData() == first && pixel && *pixel == 35 && warm.resident == 1,
        "future draws use the original reference without the source");
    SHPUnloadAll();
    shape[sizeof(shape)-1] = 72;
    Put("piece.tem", shape, sizeof(shape));
    Check(!piece.Loaded && !piece.Data, "scenario teardown releases shape");
    piece.Load();
    pixel = piece.GetPixels(0);
    Check(pixel && *pixel == 72, "demand reload sees changed theater art");
    fs::remove("piece.tem");
    fs::remove("short.shp");
}

void Sounds(const char* ogg)
{
    struct Index { unsigned magic, version; int count; AudioIDXEntry entry; };
    Index index{0, 2, 1, {"voice", 2, 4, 22050, 4, 0}};
    const unsigned char wave[] = {
        'R','I','F','F',40,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,
        1,0,1,0,0x40,0x1f,0,0,0x40,0x1f,0,0,1,0,8,0,'d','a','t','a',4,0,0,0,1,2,3,4
    };
    Put("audio.idx", &index, sizeof(index));
    Put("audio01.idx", &index, sizeof(index));
    Put("audio.bag", "xxbase", 6);
    // One MIX member behind a prefix. The BAG and the selected sample both
    // have nonzero offsets. Reading at the start of either file must fail.
    unsigned char archive[6 + 12 + 10]{1, 0, 10};
    CRCEngine crc;
    const int record[]{crc("AUDIO01.BAG", 11), 4, 6};
    std::memcpy(archive + 6, record, sizeof(record));
    std::memcpy(archive + 18, "skipxxnext", 10);
    Put("voice.mix", archive, sizeof(archive));
    const bool previous = CD::Is_Override_Swap();
    CD::Override_Swap(true);
    MixFileClass mix("voice.mix", nullptr);
    CD::Override_Swap(previous);
    Put("unit.wav", wave, sizeof(wave));
    if (ogg) {
        fs::copy_file(ogg, "weapon.ogg");
        Put("weapon.wav", wave, sizeof(wave));
    }
    auto* bank = AudioIDXData::Create("audio", nullptr);
    if (!bank) { Check(false, "bank open"); return; }
    const int voice = bank->FindSampleIndex("voice");
    const int unit = bank->FindSampleIndex("unit");
    const int weapon = ogg ? bank->FindSampleIndex("weapon") : -1;
    Budget tight{3};
    Counts packed, loose;
    WarmSounds(*bank, tight, packed, loose);
    unsigned char bytes[8]{};
    Check(!packed.loaded && !loose.loaded && tight.remaining == 3 && bank->OpenSample(voice) &&
        bank->CurrentSampleFile && bank->ReadSample(bytes, 8) == 4 && !std::memcmp(bytes, "next", 4),
        "budget fallback preserves latest numbered patch, offset and extent");
    bank->ClearCurrentSample();
    Budget full{MiB};
    WarmSounds(*bank, full, packed, loose);
    Check(packed.bytes == 12 && loose.bytes == (ogg ? 44104 : 4) &&
        !bank->CurrentSampleFile && !bank->ExternalFile && !bank->GetSampleSize(unit),
        "packed and loose payloads fit without changing unplayed metadata");
    WarmSounds(*bank, full, packed, loose);
    Check(packed.resident == 2 && loose.resident == (ogg ? 2u : 1u) &&
        full.remaining == MiB - packed.bytes - loose.bytes, "repeat warm reuses loaded bytes");
    fs::remove("unit.wav");
    Check(bank->OpenSample(unit) && !bank->CurrentSampleFile && bank->ReadSample(bytes, 8) == 4 &&
        bytes[0] == 1 && bytes[3] == 4, "registered WAV plays without file or RIFF header");
    if (ogg) {
        fs::remove("weapon.ogg");
        Check(bank->OpenSample(weapon) && !bank->CurrentSampleFile && bank->GetSampleSize(weapon) == 44100 &&
            bank->ReadSample(bytes, 8) == 8, "pre-decoded OGG wins over WAV after source removal");
    }
    Check(bank->OpenSample(voice) && !bank->CurrentSampleFile && bank->ReadSample(bytes, 1) == 1 &&
        bytes[0] == 'n', "patched packed sample starts in memory");
    ReleaseSounds(*bank);
    Check(bank->ReadSample(bytes, 8) == 3 && !std::memcmp(bytes, "ext", 3) && !bank->ReadSample(bytes, 1),
        "open read survives release and stops at sample boundary");
    Check(!bank->OpenSample(unit) && bank->OpenSample(voice) && bank->CurrentSampleFile,
        "release restores demand loading without stale data");
    if (ogg) Check(bank->OpenSample(weapon) && bank->GetSampleSize(weapon) == 4,
        "WAV fallback works after OGG teardown");
    bank->ClearCurrentSample();
    bank->Destroy();
    for (auto name : {"audio.idx", "audio01.idx", "audio.bag", "voice.mix", "weapon.wav"}) fs::remove(name);
}
}

int main(int argc, char** argv)
{
    // Do not resolve test assets through any installed game or overwrite files.
    const auto initial = fs::current_path();
    const auto scratch = fs::temp_directory_path() / ("yr-battle-assets-" + std::to_string(GetCurrentProcessId()));
    if (!fs::create_directory(scratch)) return 2;
    fs::current_path(scratch);
    Shapes();
    Sounds(argc == 3 && !std::strcmp(argv[1], "--ogg-fixture") ? argv[2] : nullptr);
    fs::current_path(initial);
    Check(fs::remove(scratch), "isolated assets cleaned up");
    return failures ? 1 : 0;
}
