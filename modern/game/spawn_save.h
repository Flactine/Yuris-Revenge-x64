// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "game/spawn.h"
#include <cstring>

namespace YR::Spawn {
// Missing components are allowed on first launch. Create them only on save.
bool CheckClientDirectory(const char* directory, bool create);
bool CheckSaveDirectory(const Config& config, bool create);
void RestoreClientSettings(int mission, int speed);

// Only the local client owns the rotation. Loading a game starts a new
// interval at its restored simulation frame, without rewinding the file ring.
struct AutoSaveRotation {
    std::uint64_t generation = 0;
    unsigned start = 0, slot = 0;
    bool initialized = false;

    unsigned Due(const Config& cfg, std::uint64_t current, unsigned frame)
    {
        if (!cfg.autoSaveInterval || !cfg.autoSaveCount || cfg.mode == Mode::Network ||
            (cfg.disableSaveLoad && cfg.mode != Mode::Load)) return 0;
        if (!initialized || generation != current) {
            if (!initialized) slot = cfg.nextAutoSaveNumber % cfg.autoSaveCount;
            initialized = true;
            generation = current;
            start = frame;
            return 0;
        }
        if (frame - start < cfg.autoSaveInterval) return 0;
        start = frame; // A failed write must not retry on every frame.
        return slot + 1;
    }

    void Saved(const Config& cfg)
    {
        if (++slot == cfg.autoSaveCount) slot = 0;
    }
};

// Coalesce synchronous SAVEGAME events. Never write from inside Queue_AI.
// A new scenario (including a restored game) starts a fresh interval.
struct NetworkSaveSchedule {
    int nextNumber = -1; // local filesystem state, never part of the simulation
    std::uint64_t generation = 0;
    unsigned start = 0;
    bool pending = false;

    void Begin(std::uint64_t current, unsigned frame)
    {
        nextNumber = -1;
        generation = current;
        start = frame;
        pending = false;
    }

    bool Due(const Config& cfg, std::uint64_t current, unsigned frame)
    {
        if (!cfg.LiveNetwork() || cfg.disableSaveLoad || generation != current) {
            pending = false;
            return false;
        }
        if (!pending && (!cfg.autoSaveInterval || frame - start < cfg.autoSaveInterval)) return false;
        pending = false;
        start = frame;
        return true;
    }
};
inline NetworkSaveSchedule networkSaves;

// CnCNet lists only top-level .SAV files and sends the basename in spawn.ini.
// A campaign's automatic save can derive from a scenario in a subdirectory.
inline std::string SavePath(const char* name, const Config* config = Current())
{
    if (!name) return {};
    const auto dot = strrchr(name, '.');
    if (!config || !dot) return name;
    if (_stricmp(dot, ".sav") && (!config->LiveNetwork() || _stricmp(dot, ".net"))) return name;
    std::string path(name);
    const auto slash = path.find_last_of("\\/");
    if (slash != std::string::npos) path.erase(0, slash + 1);
    return std::string(config->savedGameDir) + "\\" + path;
}
}
