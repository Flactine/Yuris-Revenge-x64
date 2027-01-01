// SPDX-License-Identifier: GPL-3.0-or-later
#include "vector_font.h"
#include "text_icon.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "debug_log.h"
#include <dwrite_2.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>
#include <map>
#include <fstream>
#include <array>
#include <compare>
#include "../unicode_text.h"
#include "bitfont.h"

namespace YR::Text {
namespace {
using Microsoft::WRL::ComPtr;
using Face = ComPtr<IDWriteFontFace>;

using String = std::wstring;
struct Less {
    bool operator()(const String& a, const String& b) const { return _wcsicmp(a.c_str(), b.c_str()) < 0; }
};
struct Style {
    int face = -1, size = 0, color = -1;
    bool bold = false, italic = false, shadow = false;
    int background = -1;
    bool underline = false, strike = false;
    int gradientEnd = -1;
    bool Decorated() const { return background >= 0 || underline || strike; }
    auto operator<=>(const Style&) const = default;
};
struct FaceSet {
    Face file, system;
    int size{};
};
struct Line {
    int first, last, width, height;
};
struct RunChar {
    int offset, width, height;
    unsigned style;
    int right{}, runEnd{}, gradient = -1, gradientInk = -1;
};
struct Layout {
    String text;
    LayoutRole role{};
    int wrap{}, tab{}, spacing{}, line{}, base{}, width{}, height{};
    std::vector<RunChar> chars;
    // Dynamic text must never consume permanent CSF style IDs.
    std::vector<Style> inlineStyles;
    std::vector<Line> lines;
    struct Gradient { unsigned length{}, next{}; };
    std::vector<Gradient> gradients;
};
struct Entry {
    uint64_t key{};
    wchar_t ch{};
    int width{}, height{};
    Glyph result{};
    std::vector<unsigned char> pixels;
};

struct GlyphCache {
    unsigned short index[65536]{};
    unsigned next{};
    Entry cache[2048];
};

struct Font {
    ComPtr<IDWriteFactory2> factory;
    FaceSet primary;
    std::vector<FaceSet> faces;
    std::map<String, int, Less> aliases;
    std::map<String, Style, Less> presets;
    std::map<String, String, Less> iconNames;
    std::map<String, unsigned, Less> iconIds;
    std::vector<Icon> icons;
    std::map<Style, unsigned> ids;
    std::vector<Style> styles;
    Style active;
    int fallback = -1, chinese = -1, latin = -1, digits = -1, punctuation = -1;
    bool sized{}, legacyWidths{};
    LegacyOptions legacy{};
    bool useLegacy{};
    Layout layouts[16];

    int Select(wchar_t ch) const
    {
        if (active.face >= 0) return active.face;
        int id = -1;
        if ((ch >= 0x3400 && ch <= 0x9fff) || (ch >= 0xf900 && ch <= 0xfaff)) id = chinese;
        else if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                 (ch >= 0xc0 && ch <= 0x24f)) id = latin;
        else if (ch >= '0' && ch <= '9') id = digits;
        else if (ch < 128 || (ch >= 0x2000 && ch <= 0x206f) || (ch >= 0x3000 && ch <= 0x303f) ||
                 (ch >= 0xff01 && ch <= 0xff65)) id = punctuation;
        return id < 0 ? fallback : id;
    }

    int Alias(const String& name) const
    {
        auto it = aliases.find(name);
        return it == aliases.end() ? -1 : it->second;
    }
    std::vector<unsigned char> scratch;
    // FIFO ownership, direct hash lookup. A colliding variant never
    // borrows another glyph's pixels, and eviction cannot remove newer hits.
    std::unique_ptr<GlyphCache> glyphs;

    bool LoadFile(const wchar_t* path, unsigned faceIndex, Face& file)
    {
        wchar_t full[MAX_PATH];
        const DWORD n = GetFullPathNameW(path, MAX_PATH, full, nullptr);
        ComPtr<IDWriteFontFile> source;
        if (!n || n >= MAX_PATH || FAILED(factory->CreateFontFileReference(full, nullptr, &source))) return false;
        BOOL supported;
        DWRITE_FONT_FILE_TYPE type;
        DWRITE_FONT_FACE_TYPE kind;
        UINT32 faces;
        if (FAILED(source->Analyze(&supported, &type, &kind, &faces)) || !supported || faceIndex >= faces) return false;
        auto* ref = source.Get();
        return SUCCEEDED(factory->CreateFontFace(kind, 1, &ref, faceIndex, DWRITE_FONT_SIMULATIONS_NONE, &file));
    }

    bool LoadFamily(const wchar_t* name, unsigned weight, Face& system)
    {
        ComPtr<IDWriteFontCollection> fonts;
        ComPtr<IDWriteFontFamily> family;
        ComPtr<IDWriteFont> match;
        UINT32 id;
        BOOL found;
        return SUCCEEDED(factory->GetSystemFontCollection(&fonts, FALSE)) &&
            SUCCEEDED(fonts->FindFamilyName(name, &id, &found)) && found &&
            SUCCEEDED(fonts->GetFontFamily(id, &family)) &&
            SUCCEEDED(family->GetFirstMatchingFont(static_cast<DWRITE_FONT_WEIGHT>(weight),
                DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &match)) &&
            SUCCEEDED(match->CreateFontFace(&system));
    }

    bool Raster(Entry& entry, IDWriteFontFace* face)
    {
        const UINT32 code = entry.ch;
        UINT16 glyph;
        if (!face || FAILED(face->GetGlyphIndices(&code, 1, &glyph)) || !glyph) return false;
        DWRITE_FONT_METRICS metrics{};
        DWRITE_GLYPH_METRICS cell{};
        face->GetMetrics(&metrics);
        if (!metrics.designUnitsPerEm || !metrics.ascent ||
            FAILED(face->GetDesignGlyphMetrics(&glyph, 1, &cell)) || !cell.advanceWidth) return false;

        // Keep natural advances, with one pixel of spacing supplied by
        // BitFont. Only fixed-layout compatibility mode squeezes a wide face.
        constexpr int scale = 4;
        const int h = entry.height;
        const float em = float(h * scale);
        const float advance = em * cell.advanceWidth / metrics.designUnitsPerEm;
        const bool fixed = legacyWidths && entry.width;
        int w = fixed ? entry.width : std::clamp(int(std::ceil(advance / scale)) - 1, 1, h * 2);
        const int baseline = int(std::round(em * metrics.ascent / (metrics.ascent + metrics.descent)));
        DWRITE_MATRIX transform{fixed ? std::min(1.f, w * scale / advance) : 1.f, 0, 0, 1, 0, 0};
        if (active.italic) transform.m21 = -0.20f;
        DWRITE_GLYPH_RUN run{face, em, 1, &glyph, &advance, nullptr, FALSE, 0};
        ComPtr<IDWriteGlyphRunAnalysis> analysis;
        constexpr auto texture = DWRITE_TEXTURE_ALIASED_1x1;
        RECT ink{};
        const auto measure = [&] {
            return SUCCEEDED(factory->CreateGlyphRunAnalysis(&run, &transform, DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC,
                DWRITE_MEASURING_MODE_NATURAL, DWRITE_GRID_FIT_MODE_DISABLED, DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE,
                0, 0, analysis.ReleaseAndGetAddressOf())) &&
                SUCCEEDED(analysis->GetAlphaTextureBounds(texture, &ink));
        };
        if (!measure()) return false;
        const int iw = ink.right - ink.left, ih = ink.bottom - ink.top;
        if (iw <= 0 || ih <= 0) {
            if (code != 32 && code != 0x3000 && code != 0xa0) return false;
            entry.result = {static_cast<unsigned char>(w), nullptr};
            return true;
        }
        // Negative bearings and wide overhangs must not cut off strokes.
        if (!fixed) w = std::max(w, std::min(h * 2, (iw + scale - 1) / scale));
        const int pitch = w * scale, rows = h * scale;
        if (iw > pitch || ih > rows) {
            const float fit = std::min(float(pitch) / iw, float(rows) / ih);
            transform.m11 *= fit;
            transform.m21 *= fit;
            transform.m22 *= fit;
            if (!measure()) return false;
        }
        const int left = fixed ? ink.left - (pitch - int(ink.right - ink.left)) / 2 :
            std::clamp(0, std::min(int(ink.left), int(ink.right) - pitch), int(ink.left));
        const int top = std::clamp(-baseline, std::min(int(ink.top), int(ink.bottom) - rows), int(ink.top));
        const RECT box{left, top, left + pitch, top + rows};
        scratch.resize(pitch * rows);
        if (FAILED(analysis->CreateAlphaTexture(texture, &box, scratch.data(), pitch * rows))) return false;
        // Integrate coverage only on a cache miss. GPU uploads and CPU
        // replay use one byte per output pixel, not sixteen samples.
        entry.pixels.resize(w * h);
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                const auto* block = scratch.data() + scale * (y * pitch + x);
                unsigned sum = 0;
                for (int row = 0; row < scale; ++row) {
                    const auto* p = block + row * pitch;
                    sum += p[0] + p[1] + p[2] + p[3];
                }
                entry.pixels[y * w + x] = static_cast<unsigned char>((sum + 8) / 16);
            }
        }
        entry.result = {static_cast<unsigned char>(w), entry.pixels.data()};
        return true;
    }
};

thread_local std::unique_ptr<Font> font;
}

void Close() { font.reset(); }

// Compiled CSF strings keep their icon IDs across theater/side changes.
// Drop the owned pixels, negative lookups and dependent measurements.
void ResetIcons()
{
    if (!font || font->icons.empty()) return;
    for (auto& icon : font->icons) {
        icon.tried = false;
        icon.image.reset();
        icon.width = 0;
    }
    for (auto& layout : font->layouts) layout.text.clear();
}

bool Open(const wchar_t* family, const wchar_t* file, unsigned faceIndex, unsigned weight, bool legacyWidths)
{
    Close();
    auto fresh = std::unique_ptr<Font>(new (std::nothrow) Font);
    if (!fresh || FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory2),
            reinterpret_cast<IUnknown**>(fresh->factory.GetAddressOf())))) return false;
    fresh->legacyWidths = legacyWidths;
    if (file && *file && !fresh->LoadFile(file, faceIndex, fresh->primary.file)) {
        YR::DebugLog::Message(L"Vector font file unavailable. Trying the configured family.\n");
    }
    if (family && *family) fresh->LoadFamily(family, weight >= 1 && weight <= 999 ? weight : 400, fresh->primary.system);
    if (!fresh->primary.file && !fresh->primary.system) return false;
    fresh->glyphs.reset(new (std::nothrow) GlyphCache);
    if (!fresh->glyphs) return false;
    font = std::move(fresh);
    return true;
}

namespace {
String Trim(std::wstring_view v)
{
    auto first = v.find_first_not_of(L" \t\r\n");
    if (first == v.npos) return {};
    v = v.substr(first, v.find_last_not_of(L" \t\r\n") - first + 1);
    if (v.size() >= 2 && v.front() == L'"' && v.back() == L'"') v = v.substr(1, v.size()-2);
    return String(v);
}
int Number(const String& s, int low, int high, int def = 0)
{
    wchar_t* end;
    long n = wcstol(s.c_str(), &end, 10);
    return !s.empty() && !*end && n >= low && n <= high ? int(n) : def;
}
bool Yes(const String& s)
{
    return s == L"1" || !_wcsicmp(s.c_str(), L"yes") || !_wcsicmp(s.c_str(), L"true") || !_wcsicmp(s.c_str(), L"on");
}
int Color(const String& s)
{
    unsigned r, g, b;
    if (s.size() == 7 && s.front() == '#' && wcsspn(s.c_str()+1,L"0123456789ABCDEFabcdef") == 6) {
        auto rgb = wcstoul(s.c_str()+1, nullptr, 16);
        r = rgb >> 16;
        g = (rgb >> 8) & 255;
        b = rgb & 255;
    } else {
        wchar_t extra;
        if (swscanf_s(s.c_str(), L"%u ,%u ,%u %lc", &r,&g,&b,&extra,1u) != 3 || (r|g|b)>255) return -1;
    }
    return int(((r>>3)<<11) | ((g>>2)<<5) | (b>>3));
}
using Fields = std::map<String,String,Less>;
using Sections = std::map<String,Fields,Less>;
Sections Settings()
{
    std::ifstream file("YR-Font.ini", std::ios::binary | std::ios::ate);
    if (!file || file.tellg() <= 0 || file.tellg() > 256*1024) return {};
    std::string bytes(size_t(file.tellg()), '\0');
    if (!file.seekg(0).read(bytes.data(),bytes.size())) return {};
    const auto data = Unicode::DecodeIni(bytes);
    std::wstring_view input(data);
    Sections ini;
    Fields* section = nullptr;
    while (!input.empty()) {
        const auto n = input.find_first_of(L"\r\n");
        auto row = input.substr(0,n);
        input.remove_prefix(n == input.npos ? input.size() : n+1);
        const auto line = Trim(row.substr(0,row.find(';')));
        if (line.empty() || line[0] == '#') continue;
        if (line.front() == '[' && line.back() == ']') {
            section = &ini[Trim(std::wstring_view(line).substr(1,line.size()-2))];
        } else if (const auto pos = line.find('='); section && pos != line.npos) {
            (*section)[Trim(line.substr(0,pos))] = Trim(line.substr(pos+1));
        }
    }
    return ini;
}
}

void Configure(const LegacyOptions* fallback)
{
    Close();
    auto ini = Settings();
    auto& main = ini[L"Font"];
    // An explicit native setting (including Enabled=no) always wins.
    if (fallback && !main.contains(L"Enabled")) {
        if (Open(L"Microsoft YaHei UI",fallback->file.c_str(),0,400)) {
            font->primary.size = fallback->pixels ? std::clamp(fallback->pixels,4,40) : 0;
            font->sized = true;
            font->useLegacy = true;
            font->legacy = *fallback;
            font->legacy.digitTracking = std::clamp(fallback->digitTracking,-8,8);
        }
    } else if (Yes(main[L"Enabled"])) {
        main.try_emplace(L"Family", L"Microsoft YaHei UI");
        if (!Open(main[L"Family"].c_str(), main[L"File"].c_str(), Number(main[L"FaceIndex"],0,65535),
                  Number(main[L"Weight"],1,999,400), Yes(main[L"LegacyWidths"]))) {
            YR::DebugLog::Message(L"YR-Font.ini: no usable DirectWrite face, retaining GAME.FNT.\n");
        }
    }
    if (!font) {
        // Preserve the CSF compiler, icon registry and span layout on GAME.FNT.
        // Ordinary bitmaps need neither a DirectWrite factory nor a glyph cache.
        font.reset(new (std::nothrow) Font);
        if (!font) return;
    }
    Font& f = *font;
    if (Enabled() && !f.useLegacy) {
        f.primary.size = Number(main[L"Size"],4,64);
        f.sized = f.primary.size != 0;
    }
    for (const auto& [alias,value] : ini[L"Fonts"]) {
        if (!Enabled() || f.useLegacy) break;
        if (alias.empty() || value.empty() || f.faces.size() >= 128) continue;
        auto& config = ini[L"Font."+alias];
        FaceSet face;
        auto ext = value.size() >= 4 ? value.c_str()+value.size()-4 : L"";
        const bool path = !_wcsicmp(ext,L".ttf") || !_wcsicmp(ext,L".ttc") || !_wcsicmp(ext,L".otf");
        if (path) f.LoadFile(value.c_str(), Number(config[L"FaceIndex"],0,65535), face.file);
        const auto& family = path ? config[L"Family"] : value;
        if (!family.empty()) f.LoadFamily(family.c_str(), Number(config[L"Weight"],1,999,400),face.system);
        if (!face.file && !face.system) {
            YR::DebugLog::Message((L"YR-Font.ini: unavailable font " + value + L"\n").c_str());
            continue;
        }
        face.size = Number(config[L"Size"],4,64);
        f.sized |= face.size != 0;
        f.aliases[alias] = int(f.faces.size());
        f.faces.push_back(std::move(face));
    }
    f.iconNames = std::move(ini[L"Icons"]);
    auto& mapping = ini[L"FontMapping"];
    f.fallback = f.Alias(main[L"Default"]);
    f.chinese = f.Alias(mapping[L"Chinese"]);
    f.latin = f.Alias(mapping[L"Latin"]);
    f.digits = f.Alias(mapping[L"Digits"]);
    f.punctuation = f.Alias(mapping[L"Punctuation"]);
    for (auto& [name,fields] : ini) {
        if (name.size() <= 10 || _wcsnicmp(name.c_str(),L"TextStyle.",10)) continue;
        f.presets[name.substr(10)] = {f.Alias(fields[L"Font"]),Number(fields[L"Size"],4,64),
            Color(fields[L"Color"]),Yes(fields[L"Bold"]),Yes(fields[L"Italic"]),Yes(fields[L"Shadow"]),
            Color(fields[L"Background"]),Yes(fields[L"Underline"]),Yes(fields[L"Strike"]),
            Color(fields[L"GradientEnd"])};
    }
}

bool Enabled() { return font && font->factory.Get(); }
bool RichTextEnabled() { return font != nullptr; }
const LegacyOptions* Legacy() { return font && font->useLegacy ? &font->legacy : nullptr; }
static thread_local LayoutRole currentRole{};
LayoutScope::LayoutScope(LayoutRole role) : previous(currentRole) { currentRole = Legacy() ? role : LayoutRole::Normal; }
LayoutScope::~LayoutScope() { currentRole = previous; }
int CounterY(int y)
{
    const auto* settings = Legacy();
    return settings && y >= 0 && y < 16 ?
        std::clamp(y + settings->creditOffset,0,std::max(0,16-settings->creditPixels)) : y;
}
bool HasPrivateFile() { return font && font->primary.file.Get(); }

// Only explicit resizing or italic needs a derived mask. Keep GAME.FNT's
// hard edges, including at non-integral scales. BitFont::Blit can submit
// this 0/255 mask through the same clipped CPU and retained GPU paths.
static bool BitmapGlyph(Entry& e, bool italic)
{
    auto* face = BitFont::Instance;
    if (!face || !face->InternalPTR) return false;
    const auto& data = *face->InternalPTR;
    const auto* bits = face->GetCharacterBitmap(e.ch);
    if (!bits || !e.width || *bits != e.width || data.Stride < (e.width+7)/8 ||
        data.FontHeight < 1 || data.FontHeight > 64) return false;
    ++bits;
    const int h = e.height, sourceH = data.FontHeight;
    const int w = std::clamp((e.width*h + sourceH/2)/sourceH,1,128);
    const int skew = italic && e.ch != L' ' ? h/4 : 0;
    const int pitch = w + skew;
    e.pixels.assign(pitch*h,0);
    for (int y = 0; y < h; ++y) {
        const auto* row = bits + ((2*y+1)*sourceH/(2*h))*data.Stride;
        auto* dst = e.pixels.data() + y*pitch + (h-1-y)*skew/(h-1);
        for (int x = 0; x < w; ++x) {
            const int sx = (2*x+1)*e.width/(2*w);
            dst[x] = row[sx/8] & (0x80 >> (sx%8)) ? 255 : 0;
        }
    }
    e.result = {static_cast<unsigned char>(pitch),e.pixels.data(),h};
    return true;
}

const Glyph* Lookup(wchar_t ch, int legacyWidth, int height)
{
    auto* f = font.get();
    if (!f || (!f->factory && !f->active.size && !f->active.italic)) return nullptr;
    if (ch < 32 || (ch >= 0xd800 && ch <= 0xdfff) || legacyWidth < 0 ||
        legacyWidth > 128 || height < 4 || height > 64) return nullptr;
    const int id = f->faces.empty() ? -1 : f->Select(ch);
    const FaceSet& face = id < 0 ? f->primary : f->faces[id];
    if (f->active.size) height = f->active.size;
    else if (face.size) height = face.size;
    else if (f->primary.size) height = f->primary.size;
    if (currentRole == LayoutRole::Counter) height = std::min(height,f->legacy.creditPixels);
    uint64_t key = ch | (uint64_t(height)<<16) | (uint64_t(id+1)<<24) |
        (uint64_t(f->active.italic)<<32) | (uint64_t(f->legacyWidths ? legacyWidth : 0)<<33);
    const auto bucket = [](uint64_t value) { return (value * 0x9e3779b97f4a7c15ULL) >> 48; };
    if (!f->glyphs) {
        f->glyphs.reset(new (std::nothrow) GlyphCache);
        if (!f->glyphs) return nullptr;
    }
    auto& glyphs = *f->glyphs;
    auto& slot = glyphs.index[bucket(key)];
    if (slot) {
        const auto& hit = glyphs.cache[slot-1];
        if (hit.key == key) return hit.result.width ? &hit.result : nullptr;
    }
    const auto idSlot = glyphs.next++ % std::size(glyphs.cache);
    auto& e = glyphs.cache[idSlot];
    auto& old = glyphs.index[bucket(e.key)];
    if (old == idSlot+1) old = 0;
    slot = static_cast<unsigned short>(idSlot+1);
    e.key = key;
    e.ch = ch;
    e.width = legacyWidth;
    e.height = height;
    e.result = {};
    try {
        if (!f->factory) return BitmapGlyph(e,f->active.italic) ? &e.result : nullptr;
        auto raster = [&](const FaceSet& slot) {
            return f->Raster(e,slot.file.Get()) || f->Raster(e,slot.system.Get());
        };
        if (raster(face) || (id >= 0 && id != f->fallback && f->fallback >= 0 && raster(f->faces[f->fallback])) ||
            (id >= 0 && raster(f->primary))) {
            e.result.height = height;
            return &e.result;
        }
    } catch (const std::bad_alloc&) {}
    return nullptr;
}

namespace {
constexpr wchar_t Marker = 0x1d;
constexpr unsigned Base = 0xe000;
constexpr unsigned MaxStyles = 4096;
constexpr unsigned IconBase = Base + MaxStyles;
constexpr unsigned MaxIcons = 512;

bool FileName(const String& file, const wchar_t* ext, std::string& path)
{
    if (file.size() <= 4 || _wcsicmp(file.c_str()+file.size()-4,ext) ||
        file.find_first_of(L"/\\:*?\"<>|\r\n\t%") != String::npos ||
        file.find(L"..") != String::npos) return false;
    path = Unicode::Utf8(file);
    return !path.empty() && path.size() < 128;
}

// [icon=alias], [pcx=file.pcx,height], [shp=file.shp,frame,palette.pal,height].
// Resolve names at compile time, pixels on first layout with active MIX files.
bool IconTag(Font& f, const String& key, String value, String& result)
{
    const bool generic = !_wcsicmp(key.c_str(),L"icon");
    if (generic) {
        if (auto it = f.iconNames.find(value); it != f.iconNames.end()) value = it->second;
    }
    const auto comma = value.find(',');
    const auto file = Trim(std::wstring_view(value).substr(0,comma));
    Icon icon;
    const bool pcx = FileName(file,L".pcx",icon.file);
    if (!pcx && !FileName(file,L".shp",icon.file)) return false;
    if (!generic && _wcsicmp(key.c_str(),pcx ? L"pcx" : L"shp")) return false;
    auto it = f.iconIds.find(value);
    if (it == f.iconIds.end()) {
        if (f.icons.size() >= MaxIcons) return false;
        auto args = std::wstring_view(value).substr(comma == value.npos ? value.size() : comma+1);
        auto take = [&] {
            auto split = args.find(',');
            auto arg = Trim(args.substr(0,split));
            args.remove_prefix(split == args.npos ? args.size() : split+1);
            return arg;
        };
        if (!pcx) {
            const auto index = take();
            if (!index.empty() && (icon.frame = Number(index,0,65534,-1)) < 0) return false;
            auto pal = take();
            if (pal.empty()) pal = L"cameo.pal";
            if (!FileName(pal,L".pal",icon.palette)) return false;
        }
        const auto size = take();
        if (!size.empty()) icon.height = Number(size,4,64);
        if (!icon.height || !args.empty()) return false;
        it = f.iconIds.emplace(value,unsigned(f.icons.size())).first;
        f.icons.push_back(std::move(icon));
    }
    result += Marker;
    result += wchar_t(IconBase+it->second);
    return true;
}

bool Apply(Font& f, const String& key, const String& value, Style& style)
{
    const bool preset = !value.empty() && !_wcsicmp(key.c_str(),L"style");
    if (value.empty() || preset) {
        if (!preset && !_wcsicmp(key.c_str(),L"b")) style.bold = true;
        else if (!_wcsicmp(key.c_str(),L"i")) style.italic = true;
        else if (!_wcsicmp(key.c_str(),L"shadow")) style.shadow = true;
        else if (auto it = f.presets.find(preset ? value : key); it != f.presets.end()) {
            const auto& p = it->second;
            if (p.face >= 0) style.face = p.face;
            if (p.color >= 0) {
                style.color = p.color;
                style.gradientEnd = p.gradientEnd;
            }
            if (p.size) style.size = p.size;
            style.bold |= p.bold;
            style.italic |= p.italic;
            style.shadow |= p.shadow;
            if (p.background >= 0) style.background = p.background;
            style.underline |= p.underline;
            style.strike |= p.strike;
        } else if (!_wcsicmp(key.c_str(),L"u")) style.underline = true;
        else if (!_wcsicmp(key.c_str(),L"s")) style.strike = true;
        else return false;
        return true;
    }
    if (!_wcsicmp(key.c_str(),L"font")) {
        // A bitmap font has only one face. Consume the scope without changing it.
        return !f.factory || (style.face = f.Alias(value)) >= 0;
    }
    if (!_wcsicmp(key.c_str(),L"size")) return (style.size = Number(value,4,64)) != 0;
    if (!_wcsicmp(key.c_str(),L"color")) {
        style.gradientEnd = -1;
        return (style.color = Color(value)) >= 0;
    }
    if (!_wcsicmp(key.c_str(),L"gradient")) {
        const auto split = value.find(',');
        if (split == value.npos) return false;
        style.color = Color(Trim(value.substr(0,split)));
        style.gradientEnd = Color(Trim(value.substr(split+1)));
        return style.color >= 0 && style.gradientEnd >= 0;
    }
    if (!_wcsicmp(key.c_str(),L"bg")) return (style.background = Color(value)) >= 0;
    return false;
}
}

// Only StringTable invokes the parser. A pair of nonzero units survives the
// game's formatted-string copies and is shorter than even the shortest tag.
void CompileCsf(String& text)
{
    if (!font || text.find('[') == String::npos) return;
    Font& f = *font;
    if (f.styles.empty()) {
        f.styles.emplace_back();
        f.ids.emplace(Style{},0);
    }
    struct OpenTag { String name; unsigned previous; };
    std::array<OpenTag,16> stack;
    int depth = 0;
    unsigned current = 0;
    String result;
    result.reserve(text.size());
    for (size_t pos = 0; pos < text.size();) {
        if (text[pos] != '[') {
            result += text[pos++];
            continue;
        }
        if (text[pos+1] == '[') {
            result += L'[';
            pos += 2;
            continue;
        }
        auto token = std::wstring_view(text).substr(pos,128);
        auto end = token.find(']');
        if (end == token.npos || end < 2) {
            result += text[pos++];
            continue;
        }
        token = token.substr(1,end-1);
        auto eq = token.find('=');
        String key(token.substr(0,eq));
        if (eq != token.npos && (!_wcsicmp(key.c_str(),L"icon") || !_wcsicmp(key.c_str(),L"pcx") ||
                !_wcsicmp(key.c_str(),L"shp")) && IconTag(f,key,Trim(token.substr(eq+1)),result)) {
            pos += end+1;
            continue;
        }
        if (eq == token.npos && (!_wcsicmp(key.c_str(),L"br") || !_wcsicmp(key.c_str(),L"tab")) &&
            !f.presets.contains(key)) {
            result += key.size() == 2 ? L'\n' : L'\t';
            pos += end+1;
            continue;
        }
        if (!_wcsicmp(key.c_str(),L"reset") && eq == token.npos) {
            current = 0;
            depth = 0;
        } else if (!key.empty() && key[0] == '/') {
            if (!depth || eq != token.npos || _wcsicmp(key.c_str()+1,stack[depth-1].name.c_str())) return;
            current = stack[--depth].previous;
        } else {
            auto style = f.styles[current];
            if (depth == int(stack.size()) || key.empty() || eq+1 == token.size() ||
                !Apply(f,key,eq == token.npos ? String() : String(token.substr(eq+1)),style)) {
                result += text[pos++];
                continue;
            }
            auto it = f.ids.find(style);
            if (it == f.ids.end()) {
                if (f.styles.size() >= MaxStyles) return;
                it = f.ids.emplace(style,unsigned(f.styles.size())).first;
                f.styles.push_back(style);
            }
            stack[depth++] = {key,current};
            current = it->second;
        }
        result += Marker;
        result += wchar_t(Base+current);
        pos += end+1;
    }
    if (!depth && result.size() < text.size()) text.swap(result);
}

namespace {
struct Scope {
    Font& f;
    Style saved;
    explicit Scope(Font& font) : f(font), saved(font.active) {}
    ~Scope() { f.active = saved; }
};

// Returns the number of hidden UTF-16 units. Keep malformed codes and
// unresolved variables visible. Caller already checked the introducer.
int InlineCode(std::wstring_view s, Style& style)
{
    if (s.size() < 2) return 0;
    const auto hex = [](wchar_t c) {
        if (c >= '0' && c <= '9') return int(c-'0');
        const int lower = c | 32;
        return lower >= 'a' && lower <= 'f' ? lower-'a'+10 : -1;
    };
    const bool section = s[0] == L'\xa7';
    if (section) {
        constexpr int palette[] = {
            0x0000,0x0015,0x0540,0x0555,0xA800,0xA815,0xFD40,0xAD55,
            0x52AA,0x52BF,0x57EA,0x57FF,0xFAAA,0xFABF,0xFFEA,0xFFFF};
        if (const int color = hex(s[1]); color >= 0) {
            style = {};
            style.color = palette[color];
            return 2;
        }
        switch (s[1] | 32) {
        case 'r': style = {}; return 2;
        case 'l': style.bold = true; return 2;
        case 'm': style.strike = true; return 2;
        case 'n': style.underline = true; return 2;
        case 'k': return 2;
        case 'y':
            if (s.size() < 4 || unsigned(s[2]-'0') > 9 || unsigned(s[3]-'0') > 9) return 0;
            style = {}; // Outside the map panel VecText restores the caller's ink.
            return 4;
        case 'x': break;
        default: return 0;
        }
    }
    const int end = section ? 6 : 7;
    if (s.size() < size_t(end)) return 0;
    int rgb = 0;
    for (int i = section ? 2 : 1; i < end; ++i) {
        const int digit = hex(s[i]);
        if (digit < 0) return 0;
        rgb = (rgb << 4) | digit;
    }
    style = {};
    style.color = section ? rgb : ((rgb>>8)&0xf800) | ((rgb>>5)&0x7e0) | ((rgb>>3)&31);
    return end;
}

Layout* Prepare(BitFont& face, const wchar_t* text, int wrap)
{
    if (!font || &face != BitFont::Instance || !face.InternalPTR || !text || !*text) return nullptr;
    auto& f = *font;
    if (!f.sized && (f.styles.empty() || !wcschr(text,Marker))) return nullptr;
    const std::wstring_view value(text);
    const auto hash = std::hash<std::wstring_view>{}(value) ^ unsigned(wrap);
    auto& out = f.layouts[hash % std::size(f.layouts)];
    const int base = face.InternalPTR->FontHeight;
    const int spacing = face.State_2C;
    const bool brief = currentRole == LayoutRole::Brief;
    const int line = brief ? std::max(face.field_1C,(base*f.legacy.briefLine+50)/100) : face.field_1C;
    const int tab = std::max(1,face.Unknown_28);
    if (out.role == currentRole && out.wrap == wrap && out.base == base && out.line == line && out.tab == tab &&
        out.spacing == spacing && out.text == value) return &out;
    Scope restore(f);
    out.text = value;
    out.role = currentRole;
    out.wrap = wrap;
    out.line = line;
    out.spacing = spacing;
    out.tab = tab;
    out.base = base;
    out.width = out.height = 0;
    out.lines.clear();
    out.chars.clear();
    out.inlineStyles.clear();
    out.gradients.clear();
    int gradient = -1;
    f.active = {};
    unsigned style = 0;
    const bool legacyCodes = f.useLegacy && currentRole != LayoutRole::FormattedPanel;
    for (int i = 0; text[i]; ++i) {
        wchar_t ch = text[i];
        if (legacyCodes && (ch == L'\xa7' || ch == '#')) {
            if (text[i+1] == ch) ++i;
            else {
                auto next = f.active;
                if (const int n = InlineCode(value.substr(i),next)) {
                    i += n-1;
                    if (next != f.active && out.inlineStyles.size() < 64) {
                        if (next.gradientEnd < 0) gradient = -1;
                        style = MaxStyles + unsigned(out.inlineStyles.size());
                        out.inlineStyles.push_back(next);
                        f.active = next;
                    }
                    continue;
                }
            }
        }
        if (ch == Marker && unsigned(text[i+1]-Base) < f.styles.size()) {
            style = text[++i]-Base;
            const auto& next = f.styles[style];
            if (next.gradientEnd < 0) gradient = -1;
            else if (gradient < 0 || next.gradientEnd != f.active.gradientEnd || next.color != f.active.color) {
                gradient = int(out.gradients.size());
                out.gradients.emplace_back();
            }
            f.active = next;
            continue;
        }
        if (ch == Marker && unsigned(text[i+1]-IconBase) < f.icons.size()) {
            auto& icon = f.icons[text[i+1]-IconBase];
            if (!icon.tried) LoadTextIcon(icon);
            if (icon.image) out.chars.push_back({i,icon.width+spacing,icon.height,style});
            ++i;
            continue;
        }
        int width = 0, height = base;
        if (ch >= 32) {
            auto* data = face.GetCharacterBitmap(ch);
            if (auto* glyph = Lookup(ch,data ? *data : 0,base)) {
                width = glyph->width;
                height = glyph->height;
            } else if (data) width = *data;
            else if (face.Pointer_8) width = *static_cast<unsigned char*>(face.Pointer_8);
            if (width) width += spacing + int(f.active.bold);
            if (width && brief)
                width = (f.legacy.proportional ? width : height) + f.legacy.briefTrack;
            else if (width && ch >= '0' && ch <= '9' && f.legacy.digitTracking)
                width = std::max(1,width+f.legacy.digitTracking);
        }
        if (gradient >= 0 && ch > 32) {
            ++out.gradients[gradient].length;
            out.chars.push_back({i,width,height,style,0,0,gradient});
        } else out.chars.push_back({i,width,height,style});
    }
    const int total = int(out.chars.size());
    int first = 0, x = 0, h = line, space = -1, wordWidth = 0, wordHeight = 0, run = 0;
    auto finish = [&](int last, int width, int height) {
        out.lines.push_back({first,last,width,height});
        out.width = std::max(out.width,width);
        out.height += height;
        space = -1;
        x = 0;
        h = line;
    };
    for (int i = 0; i < total; ++i) {
        const auto& item = out.chars[i];
        wchar_t ch = text[item.offset];
        if (ch == '\r' || ch == '\n') {
            finish(i,x,h);
            if (ch == '\r' && i+1 < total && text[out.chars[i+1].offset] == '\n') ++i;
            first = i+1;
            continue;
        }
        if (ch == ' ') {
            space = i;
            wordWidth = x;
            wordHeight = h;
        }
        int next = ch == '\t' ? x + tab - x%tab : x+item.width;
        if (wrap > 0 && next > wrap && i > first) {
            if (space > first) {
                i = space;
                finish(i,wordWidth,wordHeight);
                first = i+1;
            } else {
                finish(i,x,h);
                first = i;
                --i;
            }
            continue;
        }
        // Cache the end of each same-style span while wrapping. A space
        // break can rewind part of a span, so Paint clamps it to this line.
        if (i == first || item.style != out.chars[i-1].style) run = i;
        out.chars[run].runEnd = i+1;
        // Wrapping may rewind a word. Assign each glyph its color just once.
        if (item.gradient >= 0 && item.gradientInk < 0) {
            const auto& s = item.style >= MaxStyles ? out.inlineStyles[item.style-MaxStyles] : f.styles[item.style];
            auto& span = out.gradients[item.gradient];
            out.chars[i].gradientInk = span.length <= 1 ? s.color :
                Blend565(s.color,s.gradientEnd,255u * span.next++ / (span.length-1));
        }
        out.chars[i].right = next;
        x = next;
        h = std::max(h,brief ? std::max(item.height,(item.height*f.legacy.briefLine+50)/100) : line+item.height-base);
    }
    finish(total,x,h);
    return &out;
}
}

bool Measure(BitFont& face, const wchar_t* text, int* width, int* height, int wrap)
{
    auto* layout = Prepare(face,text,wrap);
    if (!layout) return false;
    if (width) *width = layout->width;
    if (height) *height = layout->height;
    return true;
}

int Fit(BitFont& face, const wchar_t* text, int width, int limit, bool wrap)
{
    auto* layout = Prepare(face,text,0);
    if (!layout) return -1;
    int used = 0, space = 0;
    for (const auto& item : layout->chars) {
        const int i = item.offset;
        if (limit > 0 && i >= limit) return limit > 0 && text[limit-1] == Marker ? limit-1 : limit;
        const auto ch = text[i];
        if (wrap && (ch == '\r' || ch == '\n')) return i+1;
        used += ch == '\t' ? layout->tab - used%layout->tab : item.width;
        if (used > width) return wrap && space && (ch > 32 || ch == Marker) ? space : i;
        if (ch <= 32 && ch != Marker) space = i;
    }
    int n = int(layout->text.size());
    if (limit > 0 && limit < n) n = limit - (text[limit-1] == Marker);
    return n;
}

thread_local bool shadowPass{};

int Paint(BitFont& face, const wchar_t* text, int x, int y, int width, int height,
          int align, int count, int fade, bool single)
{
    auto* layout = Prepare(face,text,single ? 0 : width);
    if (!layout) return INT_MIN;
    auto& f = *font;
    Scope restore(f);
    int drawn = 0, end = x, top = y;
    for (const auto& line : layout->lines) {
        if (!single && height > 0 && y-top >= height) break;
        int pad = single ? 0 : std::max(0,width-line.width);
        const int origin = x + (align & 1 ? pad/2 : align & 2 ? pad : 0);
        // Scrolled labels retain the full styled layout. Skip glyph lookups
        // above the clip, allowing for a tight line advance and shadow pixel.
        if (!single && face.field_41 && y + line.height + std::max(0,layout->base-layout->line) < face.Bounds.Top) {
            drawn += line.last - line.first;
            end = origin + line.width;
            y += line.height;
            continue;
        }
        int pos = origin;
        int runEnd = -1, runStart = 0;
        for (int i = line.first; i < line.last; ++i) {
            const auto& item = layout->chars[i];
            if (single && width > 0 && item.offset + (text[item.offset] == Marker) >= width) return pos;
            if (count < 0 || (count > 0 && drawn >= count)) return origin+line.width;
            const auto ch = text[item.offset];
            if (i == line.first || item.runEnd) {
                f.active = item.style >= MaxStyles ? layout->inlineStyles[item.style-MaxStyles] :
                    item.style ? f.styles[item.style] : Style{};
                if (!shadowPass && f.active.Decorated()) {
                    runStart = pos;
                    runEnd = std::min(item.runEnd,line.last);
                    if (count > 0) runEnd = i + std::min(runEnd-i,count-drawn);
                    // Single-line callers can limit input by UTF-16 offset.
                    // Markers occupy two units but are not visible glyphs.
                    if (single && width > 0 && layout->chars[runEnd-1].offset >= width-1) {
                        const auto begin = layout->chars.begin();
                        runEnd = int(std::lower_bound(begin+i,begin+runEnd,width,
                            [text](const RunChar& c, int limit) { return c.offset + (text[c.offset] == Marker) < limit; }) - begin);
                    }
                    if (f.active.background >= 0)
                        FillTextRect(face, pos, y, origin + layout->chars[runEnd-1].right - pos,
                            line.height, f.active.background);
                }
            }
            ++drawn;
            const int row = y + std::max(0,line.height - (layout->line-layout->base) - item.height);
            int color = shadowPass || f.active.color < 0 ? face.Color : f.active.color;
            if (!shadowPass && item.gradientInk >= 0) color = item.gradientInk;
            if (count > 0 && fade > 0 && count-drawn < fade)
                color = Blend565(color,0xffff,255*(fade-count+drawn)/fade);
            if (ch == Marker && !shadowPass && unsigned(text[item.offset+1]-IconBase) < f.icons.size()) {
                PaintIcon(face,f.icons[text[item.offset+1]-IconBase],pos,row);
            } else if (ch >= 32) {
                if (!shadowPass && f.active.shadow) face.Blit(ch,pos+1,row+1,0);
                if (f.active.bold) face.Blit(ch,pos+1,row,color);
                face.Blit(ch,pos,row,color);
            }
            pos = origin + item.right;
            if (i+1 == runEnd) {
                const int thickness = std::max(1,item.height/16);
                if (f.active.underline)
                    FillTextRect(face,runStart,y+line.height-thickness,pos-runStart,thickness,color);
                if (f.active.strike)
                    FillTextRect(face,runStart,row+item.height/2,pos-runStart,thickness,color);
            }
        }
        end = pos;
        y += line.height;
    }
    return end;
}
} // namespace YR::Text
