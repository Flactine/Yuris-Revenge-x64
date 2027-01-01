// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once

#include "csf.h"
#include <cstring>
#include <span>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace AresCSF {
unsigned TextRevision();
const wchar_t *OptionalText(const char *label, const wchar_t *fallback);
const wchar_t *CommandText(const char *label, const wchar_t *english, const wchar_t *chinese);

// The executable uses only the first value of each CSF label. Validate
// additional values and count them against the limit without retaining them.
struct Entry {
    std::wstring Text;
    std::string Extra;
    int Count = 0;
    bool prepared = false;
    unsigned char llfSource = 0; // Number + 1. Zero identifies a binary CSF entry.
    std::shared_ptr<const std::wstring> styled;
    std::shared_ptr<const std::wstring> styledOriginal;
    std::shared_ptr<const std::wstring> original;
    bool borrowed = false;

    const wchar_t* BorrowOriginal() noexcept {
        if (!original) return nullptr;
        borrowed = true;
        return original->c_str();
    }
};

// The legacy CSFLabel buffer is not part of the x64 table. Keep full
// labels on insertion and use a folded view for allocation-free lookups.
inline constexpr int MaxLabelBytes = 255;
struct Key {
    char data[MaxLabelBytes];
    std::string_view Fold(std::string_view label) noexcept {
        if (label.size() > sizeof(data)) return {};
        for (size_t i = 0; i < label.size(); ++i) {
            const char c = label[i];
            data[i] = c >= 'A' && c <= 'Z' ? char(c + ('a' - 'A')) : c;
        }
        return {data, label.size()};
    }
};
struct Hash : std::hash<std::string_view> {
    using is_transparent = void;
};

class Table {
    using Index = std::unordered_map<std::string, Entry, Hash, std::equal_to<>>;
    Index Entries;

    // Retain only previously handed-out strings, until table unload.
    std::vector<std::shared_ptr<const std::wstring>> retired;
    void Retire(const Entry& item) {
        if (item.borrowed) {
            retired.push_back(item.original);
            if (item.styledOriginal) retired.push_back(item.styledOriginal);
        }
    }

    static void Decode(Entry& item) {
        auto& text = item.Text;
        std::shared_ptr<std::wstring> original;
        // Preserve the original space normalization at line/tab boundaries.
        size_t used = 0;
        wchar_t previous = L'\n';
        for (wchar_t encoded : text) {
            const auto c = static_cast<wchar_t>(~encoded);
            if (!c) break;
            const bool skip = c == L' ' && (previous == L' ' || previous == L'\n' || previous == L'\t');
            const bool trim = (c == L'\n' || c == L'\t') && previous == L' ';
            // Up to the first changed character the decoded prefix is identical.
            if (!original && (skip || trim)) original = std::make_shared<std::wstring>(text.data(), used);
            if (original) original->push_back(c);
            if (skip) continue;
            if (trim) --used;
            text[used++] = c;
            previous = c;
        }
        if (previous == L' ') {
            if (!original) original = std::make_shared<std::wstring>(text.data(), used);
            --used;
        }
        item.original = std::move(original);
        text.resize(used);
    }

public:
    static constexpr int Limit = 20000;
    int Language = CSF_UNKNOWN;
    int Values = 0;
    int Longest = 0;
    bool HasReleaseNote = false;

    int Count() const { return int(Entries.size()); }
    Entry *Find(std::string_view label) {
        Key scratch;
        auto found = Entries.find(scratch.Fold(label));
        return found == Entries.end() ? nullptr : &found->second;
    }

    enum class OverlayResult { Applied, Duplicate, Full };

    // Called only after the complete UTF-8 record (including continuations)
    // has been validated. Discard stale STRW data and any compiled font runs.
    OverlayResult Overlay(std::string_view label, std::wstring text, int number) {
        Key scratch;
        const auto key = scratch.Fold(label);
        if (key.empty()) return OverlayResult::Full;
        auto existing = Entries.find(key);
        if (existing == Entries.end()) {
            if (Values >= Limit) return OverlayResult::Full;
            existing = Entries.try_emplace(std::string(key)).first;
        }
        auto& item = existing->second;
        const bool duplicate = item.llfSource == number + 1;
        Values += 1 - item.Count;
        if (int(label.size()) > Longest) Longest = int(label.size());
        Retire(item);
        item = Entry{std::move(text), {}, 1};
        item.llfSource = static_cast<unsigned char>(number + 1);
        if (key == std::string_view("txt_release_note")) HasReleaseNote = !item.Text.empty();
        return duplicate ? OverlayResult::Duplicate : OverlayResult::Applied;
    }

    bool Merge(std::span<const unsigned char> bytes, bool base, bool missingOnly = false) {
        static_assert(sizeof(wchar_t) == 2 && sizeof(CSFHeader) == 24);
        auto read = [&](void *dest, size_t size) {
            if (size > bytes.size()) return false;
            if (dest && size) std::memcpy(dest, bytes.data(), size);
            bytes = bytes.subspan(size);
            return true;
        };
        CSFHeader header{};
        if (!read(&header, sizeof(header)) || header.Signature != CSF_SIGNATURE ||
            header.NumLabels < 1 || header.NumLabels > Limit ||
            header.NumValues < 1 || header.NumValues > Limit) return false;
        const int language = header.CSFVersion < 2 ? int(CSF_US) : int(header.Language);
        if (!base && (header.CSFVersion < 2 || (!missingOnly && language != -1 && language != Language))) return false;

        // Stage the current file so a bad last record cannot partially override
        // an earlier table. Each record participates once in parsing and once
        // in committing, with no resort or scan of previous files.
        Index pending;
        pending.reserve(header.NumLabels);
        int seen = 0, longest = base ? 0 : Longest, values = base ? 0 : Values;
        for (int i = 0; i < header.NumLabels; ++i) {
            int id, count, length;
            Key scratch;
            if (!read(&id, 4) || id != CSF_LABEL_SIGNATURE || !read(&count, 4) ||
                count < 0 || count > header.NumValues - seen || !read(&length, 4) ||
                length < 1 || length > MaxLabelBytes || size_t(length) > bytes.size() ||
                std::memchr(bytes.data(), 0, length)) return false;
            const auto key = scratch.Fold({reinterpret_cast<const char*>(bytes.data()), size_t(length)});
            bytes = bytes.subspan(length);
            if (!count) continue;
            if (length > longest) longest = length;
            Entry item;
            item.Count = count;
            seen += count;
            for (int j = 0; j < count; ++j) {
                if (!read(&id, 4) || (id != CSF_VALUE_SIGNATURE && id != CSF_EXVALUE_SIGNATURE) ||
                    !read(&length, 4) || length < 0 || size_t(length) > bytes.size() / 2) return false;
                if (!j) item.Text.resize(length);
                if (!read(j ? nullptr : item.Text.data(), size_t(length) * 2)) return false;
                if (!j) Decode(item);
                if (id == CSF_EXVALUE_SIGNATURE) {
                    if (!read(&length, 4) || length < 0 || size_t(length) > bytes.size()) return false;
                    if (!j) item.Extra.resize(length);
                    if (!read(j ? nullptr : item.Extra.data(), length)) return false;
                }
            }
            // A localized loose patch may cover only a few labels of the
            // client archive. Never replace even an intentionally empty label.
            if (missingOnly && Entries.contains(key)) continue;
            auto [slot, fresh] = pending.try_emplace(std::string(key));
            if (!fresh) values -= slot->second.Count;
            else if (!base) {
                auto old = Entries.find(key);
                if (old != Entries.end()) values -= old->second.Count;
            }
            values += count;
            slot->second = std::move(item);
        }
        if (seen != header.NumValues || values > Limit || !bytes.empty()) return false;
        if (base) {
            retired.clear();
            Entries = std::move(pending);
            HasReleaseNote = false;
            Language = language;
        } else {
            if (auto note = pending.find(std::string_view("txt_release_note")); note != pending.end())
                HasReleaseNote = !note->second.Text.empty();
            for (auto &pair : pending) {
                auto [slot, fresh] = Entries.try_emplace(pair.first);
                if (!fresh) Retire(slot->second);
                slot->second = std::move(pair.second);
            }
        }
        Values = values;
        Longest = longest;
        return true;
    }
};
}
