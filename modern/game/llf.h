// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once

#include "ares_csf.h"
#include <windows.h>
#include <climits>

namespace YR::LLF {

// LLF is line-oriented. Only an initial two-space indent and the first
// colon-space are structural. No YAML folding or general backslash escapes.
template<class Report>
int Read(AresCSF::Table& table, std::string_view input, int number, Report report)
{
    using View = std::string_view;
    using Result = AresCSF::Table::OverlayResult;
    if (input.starts_with("\xef\xbb\xbf")) input.remove_prefix(3);

    int row = 0, first = 0, accepted = 0;
    View key;
    std::wstring value;
    bool hasLine = false, invalid = false;
    auto finish = [&] {
        if (key.empty() || invalid) return;
        const auto result = table.Overlay(key, std::move(value), number);
        if (result == Result::Full) {
            report(first, key, "string table full, new label skipped");
            return;
        }
        ++accepted;
        if (result == Result::Duplicate) report(first, key, "duplicate label, last valid value used");
    };
    while (!input.empty()) {
        ++row;
        const auto end = input.find_first_of("\r\n");
        auto line = input.substr(0, end);
        input.remove_prefix(line.size());
        if (!input.empty()) input.remove_prefix(input.starts_with("\r\n") ? 2 : 1);

        // Keep the separator in "Label: # comment", and ignore indented
        // comments without turning them into blank lines in the value.
        if (line.starts_with('#')) continue;
        const auto hash = line.find(" #");
        if (hash != View::npos) {
            line = line.substr(0, hash + 1);
            if (line.find_first_not_of(" \t") == View::npos) continue;
        }
        const bool continuation = line.starts_with("  ");
        if (continuation) {
            if (key.empty()) {
                report(row, {}, "continuation without a label");
                continue;
            }
            if (invalid) continue;
            line.remove_prefix(2);
        } else {
            if (line.find_first_not_of(" \t") == View::npos) continue;
            finish();
            key = {};
            value.clear();
            hasLine = invalid = false;
            first = row;
            const auto split = line.find(": ");
            if (split == View::npos) {
                report(row, {}, "expected a colon and space after the label");
                continue;
            }
            auto label = line.substr(0, split);
            if (label.empty() || label.size() > 31 || label.find_first_not_of(" \t") == View::npos ||
                label.find('\0') != View::npos ||
                !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, label.data(), int(label.size()), nullptr, 0)) {
                report(row, {}, "invalid label (expected 1-31 UTF-8 bytes)");
                continue;
            }
            key = label;
            line.remove_prefix(split + 2);
        }
        if (hash != View::npos) line = line.substr(0, line.find_last_not_of(" \t") + 1);
        if (!continuation && (line.empty() || (line.starts_with(">-") &&
            line.find_first_not_of(" \t", 2) == View::npos))) continue;

        if (hasLine) value.push_back(L'\n');
        hasLine = true;
        if (line.empty()) continue;
        const auto start = value.size();
        value.resize(start + line.size());
        const int count = line.size() <= INT_MAX && line.find('\0') == View::npos
            ? MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, line.data(), int(line.size()),
                value.data() + start, int(line.size())) : 0;
        if (!count) {
            invalid = true;
            report(row, key, "invalid UTF-8 or embedded NUL, whole label skipped");
            continue;
        }
        value.resize(start + count);
        // Escape a literal comment opener without interpreting paths or \n.
        if (line.find("\\#") != View::npos) {
            auto out = start;
            for (auto i = start; i < value.size(); ++i) {
                if ((i == start || value[i-1] == L' ') && value[i] == L'\\' &&
                    i + 1 < value.size() && value[i+1] == L'#') ++i;
                value[out++] = value[i];
            }
            value.resize(out);
        }
    }
    finish();
    return accepted;
}

} // namespace YR::LLF
