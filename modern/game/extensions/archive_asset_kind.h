// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string_view>
namespace YR::ArchiveAssets {
enum class Kind { NativeOnly, Art, Data };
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
    // Passive native data only; configuration, scripts and containers stay native.
    if (Extension(ext,".csf") || Extension(ext,".fnt") || Extension(ext,".wav") ||
        Extension(ext,".ogg") || Extension(ext,".aud") || Extension(ext,".vqa") || Extension(ext,".bik")) return Kind::Data;
    return Kind::NativeOnly;
}
}
