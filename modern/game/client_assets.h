// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extensions/bootstrap.h"

class BitFont;
class MixFileClass;

namespace YR::Spawn {
// Caller owns the returned objects. Destroying a MIX unregisters it.
MixFileClass* OpenClientMix(bool spawned);
BitFont* OpenBitmapFont(bool spawned);

// Expansion INIs and local media that follow the client's RA2xx.ini suffix.
// Explicit startup mappings may override individual slots in either mode.
// Arbitrary CCFileClass requests and split INI include paths stay untouched.
struct ClientAssets {
    char ui[64] = "UIMD.INI";
    char rules[64] = "RULESMD.INI";
    char art[64] = "ARTMD.INI";
    char ai[64] = "AIMD.INI";
    char battle[64] = "BATTLEMD.INI";
    char mission[64] = "MISSIONMD.INI";
    char sound[64] = "SOUNDMD.INI";
    char eva[64] = "EVAMD.INI";
    char theme[64] = "THEMEMD.INI";
    char maps[64] = "MAPSMD03.MIX";
    char mapsPattern[64] = "MAPSMD*.MIX";
    char movies[64] = "MOVMD03.MIX";
    char moviesPattern[64]{};
    char multi[64] = "MULTIMD.MIX";
    char music[64] = "THEMEMD.MIX";
};

const ClientAssets& Assets();
bool ParseAssetSuffix(const char* settings, char (&suffix)[3]);
bool ReadAssetSuffix(char (&suffix)[3]);
void ResolveClientAssets(const char (&suffix)[3]);
void ResolveStartupAssets(bool media);
const char* ReadName(YR_NameSlot slot);
const char* KeyboardSource();
void ResolveTheaterIni(char (&name)[64], const char* root);
}
