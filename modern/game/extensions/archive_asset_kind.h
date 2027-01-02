// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string_view>
namespace YR::ArchiveAssets {
enum class Kind { NativeOnly, Art, Data, Config };
constexpr bool Extension(std::string_view a,std::string_view b) noexcept
{
    if (a.size()!=b.size()) return false;
    // At file lookup, compare at most four extension bytes; no archive scan.
    for (std::size_t i=0;i<a.size();++i) {
        const char c=a[i]>='A' && a[i]<='Z' ? char(a[i]+'a'-'A') : a[i];
        if (c!=b[i]) return false;
    }
    return true;
}
constexpr Kind Classify(std::string_view path) noexcept
{
    const auto dot=path.rfind('.');
    if (dot==path.npos) return Kind::NativeOnly;
    const auto ext=path.substr(dot);
    if (Extension(ext,".shp") || Extension(ext,".pal") || Extension(ext,".pcx") ||
        Extension(ext,".vxl") || Extension(ext,".hva") || Extension(ext,".tem") ||
        Extension(ext,".sno") || Extension(ext,".urb") || Extension(ext,".des") ||
        Extension(ext,".ubn") || Extension(ext,".lun")) return Kind::Art;
    if (Extension(ext,".ini")) {
        // User and launcher settings must never come from an expansion.
        const auto leaf=path.substr(path.find_last_of("/\\")+1);
        if (Extension(leaf,"ra2.ini") || Extension(leaf,"ra2md.ini") ||
            Extension(leaf,"keyboard.ini") || Extension(leaf,"keyboardmd.ini") ||
            Extension(leaf,"spawn.ini") || Extension(leaf,"spawnmap.ini") ||
            Extension(leaf,"ddraw.ini") || Extension(leaf,"debug.ini")) return Kind::NativeOnly;
        return Kind::Config;
    }
    // Scripts and containers stay native.
    if (Extension(ext,".csf") || Extension(ext,".fnt") || Extension(ext,".wav") ||
        Extension(ext,".ogg") || Extension(ext,".aud") || Extension(ext,".vqa") || Extension(ext,".bik")) return Kind::Data;
    return Kind::NativeOnly;
}
}
