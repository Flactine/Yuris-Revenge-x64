// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
#include <array>
#include <charconv>
#include <cmath>
#include <cstring>
#include <string_view>

namespace YRpp::Ini {
enum class Result { Missing, Invalid, Applied };

constexpr std::string_view Trim(std::string_view text) noexcept {
    constexpr std::string_view spaces = " \t\r\n\f\v";
    const auto start = text.find_first_not_of(spaces);
    return start == text.npos ? std::string_view{} :
        text.substr(start, text.find_last_not_of(spaces) - start + 1);
}

// Same integer syntax as Phobos rule views. Never publish a partial parse.
inline bool Integer(std::string_view token, int32_t& out) noexcept {
    token = Trim(token);
    if (token.empty()) return false;
    const bool negative = token.front() == '-';
    if (negative || token.front() == '+') token.remove_prefix(1);
    if (token.empty()) return false;
    int base = 10;
    if (token.front() == '$') {
        base = 16;
        token.remove_prefix(1);
    } else if (token.back() == 'h' || token.back() == 'H') {
        base = 16;
        token.remove_suffix(1);
    }
    if (token.empty()) return false;
    uint32_t value{};
    const auto end = token.data()+token.size();
    const auto parsed = std::from_chars(token.data(),end,value,base);
    if (parsed.ec != std::errc{} || parsed.ptr != end ||
        value > uint32_t(INT32_MAX)+uint32_t(negative)) return false;
    out = negative ? int32_t(-int64_t(value)) : int32_t(value);
    return true;
}

inline bool Decimal(std::string_view token,double& out) noexcept {
    token=Trim(token);
    if (!token.empty() && token.front()=='+') token.remove_prefix(1);
    if (token.empty()) return false;
    double staged{};
    const auto end=token.data()+token.size();
    const auto result=std::from_chars(token.data(),end,staged,std::chars_format::general);
    if (result.ec!=std::errc{} || result.ptr!=end || !std::isfinite(staged)) return false;
    out=staged;
    return true;
}

// Variable arity numbers and provider-resolved type IDs. Visit each supplied
// token once. Empty, oversized or partially invalid overrides change nothing.
template<class T,size_t N,class Parse>
bool List(std::string_view text,std::array<T,N>& out,uint32_t& count,Parse&& parse) {
    static_assert(N>0 && N<=1024);
    std::array<T,N> staged{};
    uint32_t n=0;
    for (;;) {
        const auto split=text.find(',');
        auto item=Trim(text.substr(0,split));
        if (item.empty() || n>=N || !parse(item,staged[n])) return false;
        ++n;
        if (split==text.npos) break;
        text.remove_prefix(split+1);
    }
    out=staged;
    count=n;
    return true;
}

inline bool Boolean(std::string_view token, uint32_t& out) noexcept {
    token = Trim(token);
    if (token.empty() || token.size()>5) return false;
    char lower[5]{};
    for (size_t i=0; i<token.size(); ++i) {
        const char c=token[i];
        lower[i] = c>='A' && c<='Z' ? char(c-'A'+'a') : c;
    }
    const std::string_view word(lower,token.size());
    if (word=="true" || word=="yes" || word=="on" || word=="1") out=1;
    else if (word=="false" || word=="no" || word=="off" || word=="0") out=0;
    else return false;
    return true;
}

// Strict fixed arity. A broken override cannot mix defaults and new elements.
template<size_t N>
bool Integers(std::string_view text, std::array<int32_t,N>& out) noexcept {
    static_assert(N>0 && N<=64);
    std::array<int32_t,N> staged{};
    for (size_t i=0; i<N; ++i) {
        const auto pos=text.find(',');
        if ((pos==text.npos) != (i+1==N) || !Integer(text.substr(0,pos),staged[i])) return false;
        if (pos!=text.npos) text.remove_prefix(pos+1);
    }
    out=staged;
    return true;
}

// Borrowed during configuration only. Parse must copy its result and leave
// the destination unchanged on false. Full buffers may have been truncated.
template<size_t Capacity=80, class Parse>
Result Read(const YR_SidebarConfigV2& cfg,const char* section,const char* key,
            uint32_t first,uint32_t last,Parse&& parse) {
    static_assert(Capacity>=3 && Capacity<=65536);
    if (!cfg.read || !section || !key) return Result::Invalid;
    const auto layer = [&](uint32_t source) {
        char buffer[Capacity]{};
        const auto n=cfg.read(cfg.context,source,section,key,buffer,uint32_t(Capacity));
        if (!n) return Result::Missing;
        if (n<0 || uint32_t(n)>=Capacity-1 || buffer[n] || std::memchr(buffer,0,n)) return Result::Invalid;
        return parse(Trim({buffer,size_t(n)})) ? Result::Applied : Result::Invalid;
    };
    const auto base=layer(first);
    if (first==last) return base;
    const auto overrideValue=layer(last);
    if (base==Result::Applied || overrideValue==Result::Applied) return Result::Applied;
    return overrideValue==Result::Missing ? base : overrideValue;
}

// Global rules, global map, type rules, type map. Let the provider choose
// sections and parsing. A missing or malformed layer preserves prior values.
struct Layers { Result global, type; };
// Keys can differ between the global section and the individual type.
// A repeated section is read twice only when the keys are distinct.
template<size_t Capacity=80,class Parse>
Layers TypeLayers(const YR_SidebarConfigV2& cfg,const char* global,const char* type,
                  const char* globalKey,const char* typeKey,Parse&& parse) {
    Layers result{Result::Missing,Result::Missing};
    if (!cfg.read || !type || !*type || !typeKey || !*typeKey ||
        (global && *global && (!globalKey || !*globalKey))) return {Result::Invalid,Result::Invalid};
    if (global && *global && (std::strcmp(global,type) || std::strcmp(globalKey,typeKey)))
        result.global=Read<Capacity>(cfg,global,globalKey,YR_INI_RULES,YR_INI_MAP,parse);
    result.type=Read<Capacity>(cfg,type,typeKey,YR_INI_RULES,YR_INI_MAP,parse);
    return result;
}
template<size_t Capacity=80,class Parse>
Layers TypeLayers(const YR_SidebarConfigV2& cfg,const char* global,const char* type,
                  const char* key,Parse&& parse) {
    return TypeLayers<Capacity>(cfg,global,type,key,key,parse);
}

// INIClass::Get_Bool and Telescope's control flags inspect the first byte
// without trimming. Keep the original 16-byte read even for long values.
inline bool FirstBool(const YR_SidebarConfigV2& cfg,uint32_t source,const char* section,
                      const char* key,bool fallback) {
    char text[16]{};
    if (!cfg.read || !section || !key || !cfg.read(cfg.context,source,section,key,text,sizeof(text)))
        return fallback;
    switch (text[0]) {
        case '1': case 'T': case 't': case 'Y': case 'y': return true;
        case '0': case 'F': case 'f': case 'N': case 'n': return false;
        default: return fallback;
    }
}

inline bool RulesFlag(const YR_SidebarConfigV2& cfg,const char* section,const char* key,bool fallback) {
    return FirstBool(cfg,YR_INI_MAP,section,key,FirstBool(cfg,YR_INI_RULES,section,key,fallback));
}
} // namespace YRpp::Ini
