// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

class BitFont;
class MixFileClass;

namespace YR::Spawn {
// Caller owns the returned objects. Destroying a MIX unregisters it.
MixFileClass* OpenClientMix(bool spawned);
BitFont* OpenBitmapFont(bool spawned);

// Expansion INIs and local media that follow the client's RA2xx.ini suffix.
// UI, game modes, base archives and arbitrary CCFileClass requests stay untouched.
struct ClientAssets {
    char rules[16] = "RULESMD.INI";
    char art[16] = "ARTMD.INI";
    char ai[16] = "AIMD.INI";
    char battle[16] = "BATTLEMD.INI";
    char mission[16] = "MISSIONMD.INI";
    char sound[16] = "SOUNDMD.INI";
    char eva[16] = "EVAMD.INI";
    char theme[16] = "THEMEMD.INI";
    char maps[16] = "MAPSMD03.MIX";
    char mapsPattern[16] = "MAPSMD*.MIX";
    char movies[16] = "MOVMD03.MIX";
    char moviesPattern[16]{};
    char multi[16] = "MULTIMD.MIX";
    char music[16] = "THEMEMD.MIX";
};

const ClientAssets& Assets();
bool ParseAssetSuffix(const char* settings, char (&suffix)[3]);
bool ReadAssetSuffix(char (&suffix)[3]);
void ResolveClientAssets(const char (&suffix)[3]);
void ResolveTheaterIni(char (&name)[16], const char* root);
}
