// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors

#include "always.h"
#include "geometry.h"
#include "ares_ui.h"
#include "pcx_picture_owner.h"
#include "ares_slot_colors.h"
#include "hsv.h"
#include "rgb.h"
#include "text_icon.h"
#include "display/game_menu.h"
#include "globals.h"
#include "side.h"
#include "houstype.h"
#include "scenario.h"
#include "ccini.h"
#include "ccfile.h"
#include "theme.h"
#include "_surface.h"
#include "_palette.h"
#include "palette.h"
#include "_theater.h"
#include "convert.h"
#include "scheme.h"
#include "dsurface.h"
#include "pcx.h"
#include <vector>
#include <algorithm>
#include "filesystem.h"
#include "msanim.h"
#include <map>
#include <memory>
#include <string>

namespace AresUI {
void ConfigurePlayerColors(const CCINIClass& ui, const CCINIClass* rules)
{
    LobbyColors = {};
    auto& colors = PlayerColors;
    const auto* section = rules ? rules->Find_Section("Colors") : nullptr;
    const auto* flag = rules ? rules->Find_Entry("General","SkirmishUnlimitedColors") : nullptr;
    const char* value = flag ? flag->Value : nullptr;
    if (!section || !value || (_stricmp(value,"yes") && _stricmp(value,"true") &&
                              _stricmp(value,"on") && std::strcmp(value,"1"))) {
        colors.Read(ui);
        return;
    }

    // Build once per lobby from the effective registry, before assigning any
    // house. UIMD may expose a subset or name additional aliases. Do not
    // allocate a huge vector from a stray Count without backing definitions.
    colors = SlotColors{};
    const int registered = section->EntryIndex.Count();
    const int requested = ui.Get_Int("Colors", "Count", registered);
    int capacity = (std::max)(SlotColors::LegacyLimit, registered);
    while (capacity < requested) {
        char key[48];
        sprintf_s(key, "Slot%d.ColorScheme", capacity+1);
        if (!ui.Is_Present("Colors",key)) break;
        ++capacity;
    }
    colors.Count = std::clamp(requested, 8, capacity);
    colors.Slots.resize(colors.Count, colors.Observer);
    auto* item = section->EntryList.First();
    for (int i=0; i<colors.Count; ++i) {
        auto& entry = colors.Slots[i];
        char key[48];
        sprintf_s(key, "Slot%d.ColorScheme", i+1);
        char name[sizeof(entry.Scheme)+1]{};
        const int length = ui.Get_String("Colors",key,"",name,sizeof(name));
        const char* scheme = length>0 && size_t(length)<sizeof(entry.Scheme) ? name :
            item && item->Is_Valid() ? item->Entry : nullptr;
        if (item && item->Is_Valid()) item=item->Next();
        if (!scheme || !*scheme || std::strlen(scheme)>=sizeof(entry.Scheme)) continue;
        strcpy_s(entry.Scheme, scheme);
        _snprintf_s(entry.Tooltip, _TRUNCATE, "NOSTR:%s", scheme);
        if (rules->Is_Present("Colors",scheme)) {
            const RGBClass rgb = rules->Get_HSVClass("Colors",scheme,HSVClass(0,0,0));
            entry.Display = MenuRGB(rgb.Get_Red(),rgb.Get_Green(),rgb.Get_Blue());
        }
    }
    colors.ReadOverrides(ui);
}

namespace {
struct Reader {
	const CCINIClass& ini;
	const char* section;
	void operator()(const char* key, Name& value) const {
		if (ini.Is_Present(section, key))
			ini.Get_String(section, key, "", value, sizeof value);
	}
	void Switch(const char* key, int& state) const {
		if (ini.Is_Present(section, key))
			state = ini.Get_Bool(section, key, state > 0) ? 1 : -1;
	}
};
}

void Side::Read(const CCINIClass& ini, const char* section)
{
	Reader get{ini, section};
	int value = ini.Get_Int(section, "Sidebar.MixFileIndex", mix);
	if (value >= 1 && value <= 99) mix = value;
	get.Switch("Sidebar.YuriFileNames", yuri);
	get.Switch("Sidebar.GDIPositions", gdi);
	if (ini.Is_Present(section, "ToolTipColor")) {
		Name text{};
		get("ToolTipColor", text);
		int r, g, b;
		char extra;
		if (sscanf(text, " %d , %d , %d %c", &r, &g, &b, &extra) == 3 &&
			unsigned(r) <= 255 && unsigned(g) <= 255 && unsigned(b) <= 255) {
			red = static_cast<unsigned char>(r);
			green = static_cast<unsigned char>(g);
			blue = static_cast<unsigned char>(b);
			hasColor = true;
		}
	}
	get("MessageTextColor", message);
	get("LoadingTheme", loading);
	get("DialogBackground.Image", dialog);
	get("DialogBackground.Palette", dialogPal);
	get("GraphicalText.Image", banner);
	get("GraphicalText.Palette", bannerPal);
	get("CampaignScore.Background", campaign);
	get("CampaignScore.Transition", transition);
	get("CampaignScore.Animation", animation);
	get("CampaignScore.Palette", campaignPal);
	get("CampaignScore.UnderParTheme", under);
	get("CampaignScore.OverParTheme", over);
	get("MultiplayerScore.Background", multiplayer);
	get("MultiplayerScore.Palette", multiplayerPal);
	get("MultiplayerScore.Bars", bars);
	get("MultiplayerScore.WinTheme", win);
	get("MultiplayerScore.LoseTheme", lose);
}

bool Side::Bar(int index, Name& output) const
{
	if (!bars[0] || index < 0 || index >= 10) return false;
	strcpy_s(output, bars);
	if (char* digits = strstr(output, "~~")) {
		digits[0] = char('0' + (index + 1) / 10);
		digits[1] = char('0' + (index + 1) % 10);
	}
	return true;
}

void Country::Read(const CCINIClass& ini, const char* section)
{
	Reader get{ini, section};
	get("LoadingTheme", loading);
	get("File.Taunt", taunt);
	get("File.LoadScreen", screen);
	get("File.LoadScreenPAL", palette);
	get("LoadScreenText.Name", title);
	get("LoadScreenText.SpecialName", special);
	get("LoadScreenText.Brief", brief);
	get("LoadScreenText.Color", color);
	get("File.ObserverBackground", observer);
	get("File.ObserverFlag", flag);
	altFlag = ini.Get_Bool(section, "File.ObserverFlagAltPalette", altFlag);
}

bool Country::Taunt(int number, Name& filename) const
{
	if (number < 1 || number > 8 || _strnicmp(taunt, "Taunts\\", 7) || strstr(taunt, "..")) return false;
	const char* ext = strrchr(taunt, '.');
	const char* token = strstr(taunt, "~~");
	if (!ext || _stricmp(ext, ".wav") || !token || token >= ext) return false;
	strcpy_s(filename, taunt);
	filename[token - taunt] = '0';
	filename[token - taunt + 1] = char('0' + number);
	return true;
}

const char* const MenuSettings::Keys[] = {
	"SinglePlayerButton", "WWOnlineButton", "NetworkButton", "MoviesAndCreditsButton",
	"CampaignButton", "SkirmishButton", "SneakPeeksButton", "PlayMoviesButton", "ViewCreditsButton"
};

void MenuSettings::Read(const CCINIClass& ini)
{
	quickExit = ini.Get_Bool("UISettings", "QuickExit", false);
	// Each of the nine independent keys is read once upon entering the front end.
	for (int i = 0; i < Count; ++i) {
		Name value{};
		ini.Get_String("UISettings", Keys[i], "", value, sizeof value);
		actions[i] = !_stricmp(value, "disable") ? MenuAction::Disable :
			!_stricmp(value, "hide") ? MenuAction::Hide :
			!_stricmp(value, "message") ? MenuAction::Message :
			!_stricmp(value, "credits") ? MenuAction::Credits :
			!_stricmp(value, "sneakpeek") ? MenuAction::SneakPeek : MenuAction::Default;
	}
}

void Cameo::Read(const CCINIClass& ini, const char* section, bool special)
{
	Reader get{ini, section};
	get(special ? "SidebarPalette" : "CameoPalette", palette);
	get(special ? "SidebarPCX" : "CameoPCX", pcx);
	if (!special) get("AltCameoPCX", veteran);
}

Surface* Cameo::Image(bool alternate) const
{
	auto valid = [](Surface* image) {
		return image && image->Get_Width() == 60 && image->Get_Height() == 48;
	};
	if (alternate) {
		auto* image = Picture(veteran);
		if (valid(image)) return image;
	}
	auto* image = Picture(pcx);
	return valid(image) ? image : nullptr;
}

const Side& ForSide(int id)
{
	static const Side empty{};
	return id >= 0 && id < Sides.Count() && Sides[id] ? Sides[id]->UI : empty;
}

const Country& ForCountry(int id)
{
	static const Country empty{};
	return id >= 0 && id < HouseTypes.Count() && HouseTypes[id] ? HouseTypes[id]->UI : empty;
}

const Side& Current() { return ForSide(Scen ? Scen->PlayerSideIndex : -1); }

bool Yuri(int id)
{
	int setting = ForSide(id).yuri;
	return setting ? setting > 0 : id == 2;
}

int Style(int id)
{
	int gdi = ForSide(id).gdi;
	return (gdi ? gdi > 0 : id == 0) ? 0 : Yuri(id) ? 2 : 1;
}

const char* Asset(const char* custom, const char* fallback, bool palette)
{
	if (!custom || !*custom) return fallback;
	const char* ext = strrchr(custom, '.');
	if (!ext || _stricmp(ext, palette ? ".pal" : ".shp")) return fallback;
	CCFileClass file(custom);
	return file.Is_Available() && file.Size() >= (palette ? 768 : 8) ? custom : fallback;
}

ThemeType LoadingTheme(const ThemeClass& music, const char* preferred, const char* side)
{
	// Resolve only as far as needed. From_Name searches the playlist.
	if (preferred && *preferred) {
		if (!_stricmp(preferred, "none")) return THEME_NONE;
		const auto theme = music.From_Name(preferred);
		if (theme != THEME_NONE) return theme;
	}
	if (side && *side) {
		if (!_stricmp(side, "none")) return THEME_NONE;
		const auto theme = music.From_Name(side);
		if (theme != THEME_NONE) return theme;
	}
	return music.From_Name("LOADING");
}

const char* Song(const char* custom, const char* fallback)
{
	return custom && *custom && Theme.From_Name(custom) != THEME_NONE ? custom : fallback;
}

// Lifetimes match the current theater. Cache failed lookups as well so missing
// mod assets never cause file probes in subsequent frames.
namespace {
template<class T> using Cache = std::map<std::string, T, std::less<>>;
struct Colors {
	PaletteClass colors;
	std::unique_ptr<ConvertClass> drawer;
};
Cache<Colors> palettes;
Cache<std::map<int,Colors>> remappedPalettes;
unsigned remapCount;
Cache<std::unique_ptr<Surface>> pictures, countryFlags;
Cache<const void*> shapes;
std::unique_ptr<SHPStruct> banner;
ConvertClass* bannerColors = nullptr;
int preparedSide = -1;
}

static unsigned long long assetRevision;
unsigned long long AssetRevision() noexcept {return assetRevision;}

static void ResetPalettes()
{
	++assetRevision;
	bannerColors = nullptr;
	remappedPalettes.clear();
	remapCount=0;
	palettes.clear();
}

// A restore prepares the side before switching theater archives. Discard
// early hits and misses together, without retiring shapes or icons.
void RebindTheaterPalettes()
{
	ResetPalettes();
	bannerColors = Palette(ForSide(preparedSide).bannerPal, nullptr);
}

void ResetAssets()
{
	preparedSide = -1;
	ResetPalettes();
#if defined(YR_X64_DX11)
	YR::Text::ResetIcons();
#endif
	banner.reset();
	pictures.clear();
	countryFlags.clear();
	shapes.clear();
}

// Bootstrap only has the stock banner. Side archives and overrides become
// available later, both when entering a match and when restoring a save.
void PrepareSide(int id)
{
	ResetAssets();
	preparedSide = id;
	const auto& ui = ForSide(id);
	if (auto name = Asset(ui.banner, nullptr)) {
		CCFileClass file(name);
		banner.reset(Load_Endgame_Shape(file));
	}
	bannerColors = Palette(ui.bannerPal, nullptr);
}

SHPStruct* Banner() { return banner ? banner.get() : FileSystem::GRFXTXT_SHP; }
ConvertClass* BannerColors() { return bannerColors ? bannerColors : FileSystem::GRFXTXT_Convert; }

ConvertClass* Palette(const char* name, ConvertClass* fallback)
{
	if (!name || !*name) return fallback;
	auto it = palettes.find(name);
	if (it == palettes.end()) {
		if (!VisibleSurface) return fallback;
		const auto opening = AssetRevision();
		Name path{};
		strcpy_s(path, name);
		if (auto token = strstr(path, "~~~")) {
			if (!Scen || Scen->Theater < 0 || Scen->Theater >= THEATER_COUNT) return fallback;
			memcpy(token, Theaters[Scen->Theater].Suffix, 3);
		}
		// Reserve first so a same-name lookup from the file resolver
		// falls back. A resource reset invalidates the reservation.
		auto& entry = palettes.try_emplace(name).first->second;
		if (!Asset(path, nullptr, true) || opening!=AssetRevision()) return fallback;
		CCFileClass file(path);
		unsigned char rgb[768];
		if (!file.Is_Available() || file.Read(rgb, sizeof rgb) != sizeof rgb ||
			opening!=AssetRevision() || !VisibleSurface) return fallback;
		for (int i = 0; i < 256; ++i)
			entry.colors[i] = RGBClass(rgb[3*i] << 2, rgb[3*i+1] << 2, rgb[3*i+2] << 2);
		auto drawer = std::make_unique<ConvertClass>(entry.colors,GamePalette,*VisibleSurface,0x35,false);
		if (opening!=AssetRevision()) return fallback;
		entry.drawer=std::move(drawer);
		return entry.drawer.get();
	}
	return it->second.drawer ? it->second.drawer.get() : fallback;
}

// Remapped pairs share the theater lifetime of the base palette.
// Scheme entries already contain the native HSV conversion.
ConvertClass* RemappedPalette(const char* name,int scheme,ConvertClass* fallback)
{
	if (unsigned(scheme)>=unsigned(ColorSchemes.Count()) || !ColorSchemes[scheme] ||
		!VisibleSurface || !Palette(name,nullptr)) return fallback;
	auto& schemes=remappedPalettes[name];
	auto i=schemes.find(scheme);
	if (i==schemes.end()) {
		if (remapCount>=256) return fallback;
		i=schemes.try_emplace(scheme).first;
		++remapCount;
		auto& entry=i->second;
		entry.colors=palettes.find(name)->second.colors;
		// Only the 16 independently specified remap colors change.
		for (int j=16;j<32;++j) entry.colors[j]=ColorSchemes[scheme]->Palette[j];
		entry.drawer=std::make_unique<ConvertClass>(entry.colors,GamePalette,*VisibleSurface,0x35,false);
	}
	return i->second.drawer ? i->second.drawer.get() : fallback;
}

#include "yrpp_b2_pcx.inc"

// UI images own their pixels independently of the replaceable menu cache.
// Decode scanline boundaries including odd-width PCX padding.
enum class PictureKey { Opaque, TextIcon, CountryFlag };
static std::unique_ptr<Surface> ReadPicture(const char* name, PictureKey key = PictureKey::Opaque, bool page = false)
{
	if (!name || !*name) return {};
	const char* ext = strrchr(name, '.');
	if (!ext || _stricmp(ext, ".pcx")) return {};
	CCFileClass file(name);
	if (!file.Is_Available() || !file.Open(FileClass::READ)) return {};
	const int size = file.Size();
	PCX_HEADER hdr{};
	constexpr int trailer = 1 + 256 * 3;
	if (size <= int(sizeof hdr) || size > (page ? 129 : 2) * 1024 * 1024 ||
		file.Read(&hdr, sizeof hdr) != sizeof hdr || hdr.id != 10 || hdr.version != 5 ||
		hdr.encoding != 1 || hdr.pixelsize != 8) return {};
	if (hdr.color_planes == 3)
		return ReadPlanarPicture(file, hdr, size - int(sizeof hdr), key != PictureKey::Opaque, page);
	if (hdr.color_planes != 1 || size <= int(sizeof hdr) + trailer) return {};
	const int width = hdr.width - hdr.x + 1, height = hdr.height - hdr.y + 1;
	// Bound transient pages separately from the theater cache. Individual
	// HUD consumers check their own artwork dimensions before drawing.
	const int edge = page ? 8192 : 512;
	if (width < 1 || width > edge || height < 1 || height > edge ||
		hdr.byte_per_line < width || hdr.byte_per_line > (page ? 8192 : 1024)) return {};
	const int stride = hdr.byte_per_line;
	const int lineBytes = stride * hdr.color_planes;
	const int payload = size - int(sizeof hdr) - trailer;
	if (payload < height * ((lineBytes + 62) / 63) || payload > height * lineBytes * 2) return {};
	std::vector<unsigned char> bytes(size - sizeof hdr);
	if (file.Read(bytes.data(), int(bytes.size())) != int(bytes.size())) return {};
	const auto end = bytes.size() - trailer;
	unsigned short colors[256];
    YR::Display::BGRA8 original[256];
	if (bytes[end] != 12) return {};
	const auto magenta = DSurface::Build_Hicolor_Pixel(255, 0, 255);
	for (int i = 0; i < 256; ++i) {
		const auto rgb = bytes.data() + end + 1 + 3*i;
		colors[i] = static_cast<unsigned short>(DSurface::Build_Hicolor_Pixel(rgb[0], rgb[1], rgb[2]));
        if (YR::Display::requestRgb888) original[i] = YR::Display::BGRA8::Pack({rgb[0],rgb[1],rgb[2]});
		// Country flags match the loading screen's magenta key at any
		// palette index. Reserve zero for both software blits and HudImage.
		if (key != PictureKey::Opaque) {
			const bool clear = key == PictureKey::TextIcon ? i == 0 : colors[i] == magenta;
			colors[i] = clear ? 0 : (colors[i] ? colors[i] : 1);
		}
	}
    PcxDetail::Snapshot* snapshot = nullptr;
    auto image = PcxDetail::Create(width, height, snapshot, page);
	size_t pos = 0;
	for (int y = 0; y < height; ++y) {
		auto row = static_cast<unsigned short*>(image->Lock(Point2D(0, y)));
		if (!row) return {};
		int x = 0;
		while (x < lineBytes && pos < end) {
			unsigned char pixel = bytes[pos++];
			int count = 1;
			if ((pixel & 0xc0) == 0xc0) {
				count = pixel & 63;
				if (!count || count > lineBytes - x || pos == end) break;
				pixel = bytes[pos++];
			}
            if (x < width) {
                const int visible = (std::min)(count,width-x);
                std::fill_n(row+x,visible,colors[pixel]);
                if (snapshot) {
                    const auto at = std::size_t(y)*width+x;
                    std::fill_n(snapshot->native.data()+at,visible,colors[pixel]);
                    std::fill_n(snapshot->colors.data()+at,visible,original[pixel]);
                }
            }
			x += count;
		}
		image->Unlock();
		if (x != lineBytes) return {};
	}
    if (snapshot) snapshot->sealed = true;
	return image;
}

// Loading pages can exceed the regular cameo dimensions. Page_Bitmap supports
// up to 8192x8192. Do not share their lifetime with theater-scoped text icons.
Surface* LoadPagePicture(const char* name)
{
	return ReadPicture(name, PictureKey::Opaque, true).release();
}

bool HasPictureColors(const Surface& owner)
{
    const auto source = PcxDetail::Find(owner);
    return source && source->sealed;
}

PictureColorsView BorrowPictureColors(const Surface& owner, const Rect& source, const void* current,
    std::size_t pitchBytes)
{
    return PcxDetail::Borrow(owner, source, current, pitchBytes);
}

Surface* Picture(const char* name)
{
	if (!name || !*name) return nullptr;
	auto found = pictures.find(name);
	if (found != pictures.end()) return found->second.get();
	return pictures.emplace(name, ReadPicture(name)).first->second.get();
}

// A mod can reuse the same file as an opaque cameo or a keyed flag.
// Decode directly into the matching cache without mutating shared artwork.
Surface* CountryFlag(const char* name)
{
	if (!name || !*name) return nullptr;
	auto found = countryFlags.find(name);
	if (found != countryFlags.end()) return found->second.get();
	return countryFlags.emplace(name, ReadPicture(name, PictureKey::CountryFlag)).first->second.get();
}

// External stamps share the existing theater cache, including misses.
// Bound new names without evicting native art or retaining provider data.
bool AllowLocalArt(const char* image,const char* palette) {
    return (shapes.size()<1024 || shapes.contains(image)) &&
        (palettes.size()<256 || palettes.contains(palette));
}
const void* Shape(const char* name)
{
	if (!name || !*name) return nullptr;
	auto found = shapes.find(name);
	if (found != shapes.end()) return found->second;
	return shapes.emplace(name, Asset(name, nullptr) ? FileSystem::LoadFile(name, false) : nullptr).first->second;
}
}

#if defined(YR_X64_DX11)
namespace YR::Text {
namespace {
// Read only the requested native TS/RA2 frame. Keep its canvas offsets
// so changing frames does not move the icon relative to the text.
std::unique_ptr<Surface> ReadIconShape(const Icon& icon)
{
	CCFileClass file(icon.file.c_str());
	if (!file.Is_Available() || !file.Open(FileClass::READ)) return {};
	unsigned short header[4]{};
	const int length = file.Size();
	if (file.Read(header, sizeof(header)) != sizeof(header) || header[0] != 0 ||
		!header[1] || !header[2] || header[1] > 512 || header[2] > 512 ||
		unsigned(icon.frame) >= header[3]) return {};
	const int tableEnd = int(sizeof(header) + header[3] * sizeof(SHPFrame));
	const int offset = int(sizeof(header) + icon.frame * sizeof(SHPFrame));
	SHPFrame frame{};
	if (tableEnd > length || file.Seek(offset, SEEK_SET) != offset ||
		file.Read(&frame, sizeof(frame)) != sizeof(frame) ||
		frame.Width <= 0 || frame.Height <= 0 || frame.Left < 0 || frame.Top < 0 ||
		frame.Left + frame.Width > header[1] || frame.Top + frame.Height > header[2] ||
		frame.Offset < tableEnd || frame.Offset >= length ||
		file.Seek(frame.Offset, SEEK_SET) != frame.Offset) return {};

	const int count = frame.Width * frame.Height;
	std::vector<unsigned char> indices(count);
	if (frame.Flags & 2) {
		const int limit = (std::min)(length - frame.Offset, 2 * (frame.Width + 1) * frame.Height);
		std::vector<unsigned char> encoded(limit);
		if (file.Read(encoded.data(), limit) != limit ||
			!Display::Decode_Menu_Shp_Rows(encoded.data(), frame.Width, frame.Height,
				indices.data(), true, encoded.size())) return {};
	} else if (count > length - frame.Offset || file.Read(indices.data(), count) != count) return {};

	auto path = icon.palette;
	if (auto at = path.find("~~~"); at != std::string::npos) {
		if (!Scen || Scen->Theater < 0 || Scen->Theater >= THEATER_COUNT) return {};
		path.replace(at, 3, Theaters[Scen->Theater].Suffix, 3);
	}
	CCFileClass pal(path.c_str());
	unsigned char rgb[256][3];
	if (!pal.Is_Available() || pal.Read(rgb, sizeof(rgb)) != sizeof(rgb)) return {};
	unsigned short colors[256]{};
	for (int i = 1; i < 256; ++i) {
		auto c = rgb[i];
		colors[i] = static_cast<unsigned short>(DSurface::Build_Hicolor_Pixel(c[0]<<2, c[1]<<2, c[2]<<2));
		if (!colors[i]) colors[i] = 1; // reserve key zero for transparent pixels
	}
	auto image = std::make_unique<BSurface>(header[1], header[2], 2);
	auto pixels = static_cast<unsigned short*>(image->Lock());
	if (!pixels) return {};
	std::fill_n(pixels, header[1] * header[2], 0);
	for (int y = 0; y < frame.Height; ++y) {
		auto row = pixels + (y + frame.Top) * header[1] + frame.Left;
		for (int x = 0; x < frame.Width; ++x) row[x] = colors[indices[y * frame.Width + x]];
	}
	image->Unlock();
	return image;
}
}

void LoadTextIcon(Icon& icon)
{
	icon.tried = true;
	auto source = icon.palette.empty() ? AresUI::ReadPicture(icon.file.c_str(), AresUI::PictureKey::TextIcon) : ReadIconShape(icon);
	if (!source) return;
	const int w = source->Get_Width(), h = source->Get_Height();
	const int width = std::clamp((w * icon.height + h/2) / h, 1, 128);
	if (width == w && icon.height == h) {
		icon.image = std::move(source);
	} else {
        const auto original = AresUI::PcxDetail::Find(*source);
        AresUI::PcxDetail::Snapshot* snapshot = nullptr;
        std::shared_ptr<BSurface> scaled;
        if (original && original->sealed) scaled = AresUI::PcxDetail::Create(width,icon.height,snapshot);
        else scaled = std::make_shared<BSurface>(width,icon.height,2);
		auto src = static_cast<const unsigned short*>(source->Lock());
		if (!src) return;
		auto dest = static_cast<unsigned short*>(scaled->Lock());
		if (dest) {
            if (snapshot) {
                bool intact = true;
                for (int y = 0; y < icon.height; ++y) {
                    const auto row = std::size_t(y*h/icon.height)*w;
                    for (int x = 0; x < width; ++x) {
                        const auto at = row+x*w/width;
                        const auto pixel = src[at];
                        *dest++ = pixel;
                        const auto to = std::size_t(y)*width+x;
                        snapshot->native[to] = pixel;
                        snapshot->colors[to] = original->colors[at];
                        intact = intact && pixel == original->native[at];
                    }
                }
                snapshot->sealed = intact;
            } else {
                for (int y = 0; y < icon.height; ++y) {
                    auto row = src + (y*h/icon.height)*w;
                    for (int x = 0; x < width; ++x) *dest++ = row[x*w/width];
                }
            }
			scaled->Unlock();
			icon.image = std::move(scaled);
		}
		source->Unlock();
	}
	if (icon.image) icon.width = width;
}
}
#endif
