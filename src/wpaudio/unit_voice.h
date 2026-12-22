// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "voc.h"

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace BattleAudio {
    inline bool compressEffects = true;
}

// A MOD may reuse one sound for a response and a weapon. Mark the specific
// new event before the next audio service, never the shared VocClass.
class UnitVoice {
    static constexpr int VoiceFlag = 0x100; // Above the legacy AudioEvent flags.
public:
    static void Mark(void* result, bool response)
    {
        auto* event = static_cast<AudioEvent*>(result);
        if (!event || event->state != AUDIO_EVENT_NEW) return;
        event->flags |= VoiceFlag;
        // INI priorities stop at Critical (4). Reserve the top bucket for
        // player orders so even a pending response survives a busy mix.
        if (response) event->adjustPriority = NUM_BUCKETS_PRI - 1 - event->eclass->Priority;
    }

    static bool Protected(const AudioEvent& event) { return (event.flags & VoiceFlag) != 0; }

    static void PlayGlobal(int sound, float volume, int pan, AudioController* controller)
    {
        Mark(VocClass::PlayGlobal(sound, volume, pan, controller), true);
    }

    static void PlayAt(int sound, const Coord& pos, AudioController* controller = nullptr)
    {
        Mark(VocClass::PlayAt(sound, pos, controller), false);
    }
};
#else
typedef VocClass UnitVoice;
#endif
