// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace YR::Spawn {
// Only the expansion INIs that can follow the client's RA2xx.ini suffix.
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
};

const ClientAssets& Assets();
bool ParseAssetSuffix(const char* settings, char (&suffix)[3]);
bool ReadAssetSuffix(char (&suffix)[3]);
void ResolveClientAssets(const char (&suffix)[3]);
void ResolveTheaterIni(char (&name)[16], const char* root);
}
