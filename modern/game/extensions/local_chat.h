// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>
namespace GameExtensions::Client {
// The editor belongs to the engine. Only a locally opened draft may be
// discarded here. Never call the replacement provider to finish an old edit.
struct LocalDraft {
    uint64_t epoch{}, generation{};
    bool open{};
    template<class Messages>
    bool CancelIfExpired(Messages& messages, bool allowed, uint64_t current, uint64_t scene) {
        if (!open) return false;
        if (!messages.Is_Edit()) { open=false; return false; }
        if (allowed && epoch==current && generation==scene) return false;
        open=false;
        messages.Remove_Edit();
        messages.Clear_Overflow_Buf();
        messages.EnableOverflow=false;
        return true;
    }
};
}
