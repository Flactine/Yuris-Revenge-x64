// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extensions/brief.h"
#include <cwchar>
#include <string>
#include <string_view>
#include <vector>

namespace YR::Text {
// A callback may pump another paint. The nested paint must not alter the
// panel whose vectors and raster are still borrowed by the outer paint.
class BriefPaintScope {
    bool& active;
    bool entered;
public:
    explicit BriefPaintScope(bool& busy) noexcept : active(busy), entered(!busy) { if (entered) active=true; }
    ~BriefPaintScope() { if (entered) active=false; }
    BriefPaintScope(const BriefPaintScope&)=delete;
    BriefPaintScope& operator=(const BriefPaintScope&)=delete;
    explicit operator bool() const noexcept { return entered; }
};

// A local vector substitute: scramble ASCII letters/digits, retaining other
// scripts and whitespace without requiring IHCore's private glyph tables.
inline bool AnimateBrief(std::wstring& text, unsigned tick, unsigned row)
{
    bool active = false, animated = false;
    size_t write = 0;
    // Animated panels refresh every four logic frames; scan only their text.
    // Separate glyph lists would duplicate rendered variable/style state.
    for (size_t i = 0; i < text.size();) {
        if (text[i] == L'#' && i+1 < text.size() && text[i+1] == L'{') {
            const auto end = text.find(L'}',i+2);
            const size_t stop = end == text.npos ? text.size() : end+1;
            while (i < stop) text[write++] = text[i++];
            continue;
        }
        if (text[i] == L'[') {
            if (i+1 < text.size() && text[i+1] == L'[') {
                text[write++] = text[i++];
                text[write++] = text[i++];
                continue;
            }
            const auto end = text.find(L']',i+1);
            if (end != text.npos) {
                const std::wstring_view tag(text.data()+i,end-i+1);
                if (tag == L"[jump]") {
                    active = true;
                    i = end+1;
                    continue;
                }
                if (tag == L"[reset]") active = false;
                while (i <= end) text[write++] = text[i++];
                continue;
            }
        }
        auto c = text[i];
        if (active) {
            const wchar_t base = c >= L'a' && c <= L'z' ? L'a' :
                c >= L'A' && c <= L'Z' ? L'A' : c >= L'0' && c <= L'9' ? L'0' : 0;
            if (base) {
                animated = true;
                const unsigned count = base == L'0' ? 10u : 26u;
                const unsigned shift = 1u + (tick + row*7u + unsigned(i)*3u) % (count-1u);
                c = wchar_t(base + (unsigned(c-base)+shift)%count);
            }
        }
        text[write++] = c;
        ++i;
    }
    text.resize(write);
    return animated;
}

// Query a borrowed provider only during this call; a failed read publishes nothing.
// Native keys are explicit fallbacks and never replace a successful provider.
template<class Native, class Current>
bool ReadBriefVariable(const YR_BriefVariablesV1* provider, const std::wstring& key,
    int& value, Native native, Current current)
{
    int32_t next{};
    const bool accepted = provider && provider->struct_size >= sizeof(*provider) && provider->read &&
        provider->read(reinterpret_cast<const uint16_t*>(key.c_str()), &next) == 1;
    if (!current()) return false;
    if (accepted) {
        value = next;
        return true;
    }
    if (key != YR_BRIEF_NATIVE_FRAME && key != YR_BRIEF_NATIVE_CREDITS) return false;
    if (!native(key == YR_BRIEF_NATIVE_CREDITS, next)) return false;
    value = next;
    return true;
}

template<class Native>
bool ReadBriefVariable(const YR_BriefVariablesV1* provider, const std::wstring& key,
    int& value, Native native)
{
    return ReadBriefVariable(provider,key,value,native,[] { return true; });
}

// Store offsets, never a view into a DLL, a live scenario flag or a color table.
// Bind only when the panel changes. Static panels do no per-frame string work.
struct BriefFormat {
    struct Slot {
        unsigned row;
        size_t styled, plain, length;
        int index = -1;
        bool scheme{}, global{}, available{};
        int value{};
        bool mission{};
        std::wstring external;
    };
    std::vector<Slot> slots;

    // Check immediately after the callback, before touching its borrowed
    // slot again. Owners exclude re-entry while this operation is active.
    template<class Read, class Current>
    bool Refresh(Read read, Current current, bool& changed)
    {
        changed = false;
        for (auto& slot : slots) {
            int next{};
            const bool ok = (slot.index >= 0 || !slot.external.empty()) && read(slot,next);
            if (!current()) return false;
            changed |= ok != slot.available || (ok && slot.value != next);
            slot.available = ok;
            slot.value = next;
        }
        return current();
    }

    template<class Bind>
    void Add(unsigned row, std::wstring_view markup, Bind bind)
    {
        size_t plain = 0;
        for (size_t i = 0; i < markup.size();) {
            if (markup[i] != '[') { ++i; ++plain; continue; }
            if (markup.substr(i,2) == L"[[") { i += 2; ++plain; continue; }
            const auto end = markup.find(']', i+1);
            if (end == markup.npos) break;
            const auto tag = markup.substr(i+1,end-i-1);
            Slot slot{row,i,plain,end-i+1};
            if (tag.starts_with(L"var=") && tag.size() > 4) {
                bind(tag.substr(4),slot);
                slots.push_back(slot);
                plain += tag.size()-1; // [var=key] corresponds to #{key}.
            } else if (tag.size() == 9 && tag.starts_with(L"scheme=") &&
                tag[7] >= '0' && tag[7] <= '9' && tag[8] >= '0' && tag[8] <= '9') {
                slot.index = (tag[7]-'0')*10 + tag[8]-'0';
                slot.scheme = true;
                slots.push_back(slot);
            }
            i = end+1;
        }
    }

    template<class Read>
    bool Refresh(Read read)
    {
        // Poll only bound display slots per panel update: providers expose no
        // change notification. No object collection or scenario names are scanned.
        bool changed = false;
        for (auto& slot : slots) {
            int next{};
            const bool ok = (slot.index >= 0 || !slot.external.empty()) && read(slot,next);
            changed |= ok != slot.available || (ok && slot.value != next);
            slot.available = ok;
            slot.value = next;
        }
        return changed;
    }

    void Render(unsigned row, std::wstring& line, std::wstring_view source, bool styled, size_t& cursor) const
    {
        line.clear();
        size_t start = 0;
        while (cursor < slots.size() && slots[cursor].row == row) {
            const auto& s = slots[cursor++];
            if (!styled && (s.scheme || !s.available)) continue;
            const size_t pos = styled ? s.styled : s.plain;
            const size_t size = styled ? s.length : s.length-3;
            if (pos < start || pos > source.size() || size > source.size()-pos) continue;
            line.append(source.substr(start,pos-start));
            if (s.scheme) {
                if (s.available) {
                    wchar_t tag[24]{};
                    swprintf_s(tag,L"[color=#%06X]",unsigned(s.value));
                    line += tag;
                } else line += L"[reset]";
            } else if (s.available) line += std::to_wstring(s.value);
            else {
                line += L"#{";
                line.append(source.substr(pos+5,size-6));
                line += L'}';
            }
            start = pos+size;
        }
        line.append(source.substr(start));
    }
};
}
