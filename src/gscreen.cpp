// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define DIRECTDRAW_VERSION 0x0300
#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/file_names.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/spawn_playback.h"
#include "game/spawn_replay_bar.h"
#include "game/extensions/extension_ui.h"
#include "game/extensions/heading.h"
#endif
#include "ftimer.h"
#include <d3d.h>
#include "rect.h"
#include "geometry.h"

extern bool Debug_Map;

// SYNTHETIC: GAMEMD 0x004F4030 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x004F4060 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x004F4080 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x004F40A0 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x004F40C0 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x004F40E0 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x004F4100 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x004F4140 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x004F4170 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x004F41A0 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x004F41D0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x004F41E0 SYMBOL
// _$E38

#include "gscreen.h"
#include "_bench.h"
#include "_keyboar.h"
#include "_map.h"
#include "_rect.h"
#include "_surface.h"
#include "_tactica.h"
#include "_tooltip.h"
#include "_xmouse.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "wwmous.h"
#endif
#include "bench.h"
#include "cctooltip.h"
#include "gadget.h"
#include "goptions.h"
#include "keyboard.h"
#include "session.h"
#include "surface.h"
#include "tactical.h"
#include "dsurface.h"
#if defined(YR_X64_DX11)
#include "display/battle_presentation.h"
#include "display/lighting_controls.h"
#include "game/lighting_input.h"
#include "game/hud_input.h"
#include "game/extensions/atmosphere.h"
#include "_rules.h"
#include "rules.h"
#include "voc.h"
#include "game/ares_csf.h"
#include "display/game_display.h"
#include "game/ui_tutorial.h"
#include "game/battlefield_camera.h"
#include "scenario.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "bitfont.h"
#include "rgb.h"
#include "game/performance_hud.h"
#include "game/frame_cost.h"
#include "game/engine_scenario.h"
#include "game/sidebar_scale.h"
#include "game/extensions/brief.h"
#include "game/brief_format.h"
#include "game/extensions/map_rules.h"
#include "game/extensions/counter_runtime.h"
#include "game/extensions/mission_display.h"
#include "game/extensions/tooltip_ui.h"
#include "globals.h"
#include "scenario.h"
#include "scheme.h"
#include "hsv.h"
#include "house.h"
#include "game/extensions/cinema.h"
#include "game/extensions/service_lookup.h"
#include "game/vector_font.h"
#include "bsurface.h"
#include <algorithm>
#include <cwchar>
#include <memory>
#include <new>
#include <vector>
extern const wchar_t *AresReleaseNote;
namespace OwnerDraw {
int __fastcall DrawWideText(Surface *, wchar_t const *, LTRBStruct *, BitFont *, unsigned, int, int, int, int, int);
}

namespace {
// The service owns the policy and strings. Cache only native text and pixels
// so neither a plugin unload nor the shared message surface can invalidate them.
YR_MissionPageV1 missionView{};
static bool missionVisible{};
struct BriefPanel {
	uint64_t epoch{}, revision{}, generation{}, configuration{};
	bool painting{};
	struct SourceLine { std::wstring text, markup; bool styled{}; };
	std::vector<SourceLine> sourceLines;
	int sourceWidth{};
	int player{-1};
	bool richText{};
	bool jumping{};
	unsigned jumpTick{};
	YR::Text::BriefFormat format;
	const void* face{};
	int lineHeight{}, width{}, height{};
	std::vector<std::wstring> lines;
	std::vector<unsigned short> pixels;
	Rect raster{0, 0, 0, 0};
	int rasterAdvance{};

	// Only the configuration pass performs name lookup. No borrowed scenario
	// data is retained across changes of map, player or saved-game generation.
	static void Bind(std::wstring_view name, YR::Text::BriefFormat::Slot& slot)
	{
		if (!Scen || name.empty() || name.size() > 127) return;
		if (name.starts_with(L"mission:")) {
			name.remove_prefix(8);
			slot.index=name==L"count" ? 0 : name==L"remaining" ? 1 : name==L"done" ? 2 : name==L"required" ? 3 : -1;
			slot.mission=true;
			return;
		}
		slot.global = name.starts_with(L"global:");
		const bool scoped = slot.global || name.starts_with(L"local:");
		if (scoped) {
			name.remove_prefix(slot.global ? 7 : 6);
			if (name.empty()) return;
			if (name.find_first_not_of(L"0123456789") == name.npos) {
				const auto index = wcstoul(std::wstring(name).c_str(), nullptr, 10);
				if (index <= INT_MAX) slot.index = int(index);
				return;
			}
		}
		char key[512]{}; // up to 127 UTF-16 units, UTF-8 or the active code page
		BOOL replaced = FALSE;
		const bool utf8 = GetACP() == CP_UTF8;
		if (!WideCharToMultiByte(CP_ACP, utf8 ? 0 : WC_NO_BEST_FIT_CHARS, name.data(), int(name.size()),
			key, int(sizeof(key)-1), nullptr, utf8 ? nullptr : &replaced) || replaced) return;
		if (!slot.global) {
			slot.index = Scen->Local_From_Name(key);
			if (slot.index<0) slot.index=GameExtensions::MapRules::NamedIndex(false,key);
		}
		if (slot.global || (!scoped && slot.index < 0)) {
			slot.global = true;
			slot.index = Scen->Global_From_Name(key);
			if (slot.index<0) slot.index=GameExtensions::MapRules::NamedIndex(true,key);
		}
		if (!scoped && slot.index<0) slot.external.assign(name);
	}

	template<class Current>
	static bool Read(const YR::Text::BriefFormat::Slot& slot, int& value, Current current)
	{
		if (!slot.external.empty()) {
			const auto* vars=GameExtensions::Lookup<YR_BriefVariablesV1>(YR_BRIEF_VARIABLES_SERVICE,1);
			return YR::Text::ReadBriefVariable(vars,slot.external,value,[](bool credits,int32_t& number) {
				if (!Scen || (credits && !PlayerPtr)) return false;
				number=credits ? PlayerPtr->Available_Money() : Frame;
				return true;
			},current);
		}
		if (slot.mission) {
			value=!missionVisible ? 0 : slot.index==0 ? missionView.count :
				slot.index==1 ? missionView.remaining : slot.index==2 ? missionView.done : missionView.required;
			return true;
		}
		if (slot.scheme) {
			if (slot.index >= ColorSchemes.Count() || !ColorSchemes[slot.index]) return false;
			const RGBClass color = ColorSchemes[slot.index]->HSV;
			value = (color.Get_Red()<<16) | (color.Get_Green()<<8) | color.Get_Blue();
			return true;
		}
		if (!Scen) return false;
		if (GameExtensions::MapRules::Get(slot.global,slot.index,value)) return true;
		bool flag{};
		if (!(slot.global ? Scen->Fetch_Global_Value(slot.index,flag) :
			Scen->Fetch_Local_Value(slot.index,flag))) return false;
		value = flag;
		return true;
	}

	template<class Current>
	bool Update(BitFont& font, const YR_BriefTextV1& text, Current valid)
	{
		const auto current = YR::Common::Scenario().generation;
		const int owner = PlayerPtr ? int(PlayerPtr->ID) : -1;
		const auto config = GameExtensions::GameModule().DisplayRevision();
		const bool changed = epoch != GameExtensions::GameModule().ServiceRevision() ||
			revision != text.revision || generation != current || player != owner || configuration != config;
		if (changed) {
			// Copy only on a text/configuration change, before any variable
			// provider can revoke the DLL's borrowed strings.
			sourceLines.resize(text.count);
			format.slots.clear();
			for (unsigned i = 0; i < text.count; ++i) {
				auto& dst=sourceLines[i];
				const auto& src=text.lines[i];
				dst.text=src.text ? src.text : L"";
				dst.markup=src.markup ? src.markup : L"";
				dst.styled=src.markup!=nullptr;
				if (dst.styled) format.Add(i,dst.markup,Bind);
			}
			sourceWidth=text.max_line_width;
			const auto textRevision=text.revision;
			generation = current;
			player = owner;
			configuration=config;
			revision=textRevision;
			epoch=GameExtensions::GameModule().ServiceRevision();
		}
		const unsigned tick = unsigned(Frame)/4u;
		bool refreshed{};
		if (!format.Refresh([&](const auto& slot,int& value) { return Read(slot,value,valid); },valid,refreshed)) {
			epoch=0; // Retry the configuration instead of acknowledging a partial refresh.
			return false;
		}
		if (!refreshed && !changed && (!jumping || jumpTick == tick) && face == font.InternalPTR &&
			lineHeight == font.field_1C && richText == YR::Text::RichTextEnabled()) return true;
		richText = YR::Text::RichTextEnabled();
		jumpTick = tick;
		jumping = false;
		size_t cursor = 0;
		lines.resize(sourceLines.size());
		width = height = 0;
		for (unsigned i = 0; i < sourceLines.size(); ++i) {
			const auto& src = sourceLines[i];
			auto& line = lines[i];
			const bool styled = src.styled && richText;
			const auto& source = styled ? src.markup : src.text;
			format.Render(i,line,source,styled,cursor);
			if (styled) {
				jumping |= YR::Text::AnimateBrief(line,tick,i);
				YR::Text::CompileCsf(line);
			}
			int w = 0, h = 0;
			if (!line.empty() && font.GetTextDimension(line.c_str(), &w, &h, sourceWidth)) {
				width = MAX(width, w);
				height = MAX(height, h);
			}
		}
		face = font.InternalPTR;
		lineHeight = font.field_1C;
		epoch = GameExtensions::GameModule().ServiceRevision();
		raster.Set(0, 0, 0, 0);
		return valid();
	}

	void Paint(Surface& dst, BitFont& font, const Rect& clip, int x, int y, int step)
	{
		auto saved = font.Bounds;
		const auto previous = font.SetClipMode(true);
		const auto color = font.Color;
		const int origin = font.field_20;
		LTRBStruct bounds{clip.X, clip.Y, clip.X + clip.Width, clip.Y + clip.Height};
		font.SetBounds(&bounds);
		font.SetColor(0xffff);
		for (const auto& line : lines) {
			if (y >= bounds.Bottom) break;
			if (!line.empty() && y + step > bounds.Top)
				BitText::Instance->Print(&font, &dst, line.c_str(), x, y, 0, 0);
			y += step;
		}
		font.Set_Tab_Origin(origin);
		font.SetColor(color);
		font.SetClipMode(previous);
		font.SetBounds(&saved);
	}
};

void Draw_Mission_Page(Surface& hud,const Rect& view)
{
	static BriefPanel panel;
	missionVisible=GameExtensions::Counters::MissionPage(missionView);
	auto* face=BitFont::Instance;
	if (!missionVisible || !missionView.rows || !face || !face->InternalPTR || !BitText::Instance) return;
	const int step=(std::max)(12,face->field_1C+2);
	bool changed=panel.face!=face->InternalPTR || panel.lineHeight!=step || panel.lines.size()!=size_t(missionView.rows);
	panel.lines.resize(missionView.rows);
	// Compare only the current page. Reuse text and GPU pixels until
	// a displayed number, the page or font actually changes.
	for (int i=0;i<missionView.rows;++i) {
		missionView.text[i][95]=0;
		const auto* line=reinterpret_cast<const wchar_t*>(missionView.text[i]);
		if (panel.lines[i]!=line) { panel.lines[i]=line; changed=true; }
	}
	panel.face=face->InternalPTR;
	panel.lineHeight=step;
	const Rect box(view.X+missionView.x,view.Y+missionView.y,282,step*missionView.rows+8);
	const auto rect=Intersect(view,box);
	if (!rect.Is_Valid()) return;
#if defined(YR_X64_DX11)
	YR::Tutorial::Mark(YR::Tutorial::Kind::Mission,{rect.X,rect.Y,rect.Width,rect.Height});
	if (&hud!=CompositeSurface) {
		constexpr unsigned slot=YR::Display::BattleHud::MissionSlot;
		auto& layers=YR::Display::battleHud;
		const RECT bounds{rect.X,rect.Y,rect.X+rect.Width,rect.Y+rect.Height};
		if (changed || panel.raster!=rect || layers.layers[slot].data!=panel.pixels.data() || panel.pixels.empty()) {
			panel.pixels.assign(size_t(rect.Width)*rect.Height,0);
			BSurface target(rect.Width,rect.Height,2,panel.pixels.data());
			panel.Paint(target,*face,target.Get_Rect(),box.X-rect.X+4,box.Y-rect.Y+4,step);
			panel.raster=rect;
			YR::Display::Set_Battle_Hud(panel.pixels.data(),rect.Width*2,bounds,slot,55);
		} else layers.mask|=1u<<slot;
		return;
	}
#endif
	hud.Fill_Rect_Trans(rect,RGBClass(0,0,0),55);
	panel.Paint(hud,*face,rect,box.X+4,box.Y+4,step);
	TacticalMap->Register_Dirty_Area(rect-TacticalRect.TopLeft);
}
void Draw_Brief_Panel(Surface& hud, Rect view)
{
	static BriefPanel panel;
	YR::Text::BriefPaintScope paint(panel.painting);
	if (!paint) return;
	const auto services=GameExtensions::GameModule().ServiceRevision();
	const auto config=GameExtensions::GameModule().DisplayRevision();
	const auto generation=YR::Common::Scenario().generation;
	const auto* scenario=Scen;
	const auto* player=PlayerPtr;
	auto* font = BitFont::Instance;
	if (!font || !font->InternalPTR || !BitText::Instance) return;
	const auto* face=font->InternalPTR;
#if defined(YR_X64_DX11)
	const auto image=YR::Display::battleCapture.Read();
	const auto cover=YR::Display::battleCapture.CoverRevision();
#endif
	const auto current=[&] {
		return services==GameExtensions::GameModule().ServiceRevision() &&
			config==GameExtensions::GameModule().DisplayRevision() &&
			generation==YR::Common::Scenario().generation && scenario==Scen && player==PlayerPtr &&
			font==BitFont::Instance && face==font->InternalPTR
#if defined(YR_X64_DX11)
			&& image==YR::Display::battleCapture.Read() && cover==YR::Display::battleCapture.CoverRevision()
#endif
			;
	};
	const auto* service = GameExtensions::Lookup<YR_BriefV1>(YR_BRIEF_SERVICE, 1);
	const auto* text = service && service->text && service->place ? service->text(service->state) : nullptr;
	if (!current()) return;
	if (!text || !text->count || !text->lines) {
		if (panel.face) {
#if defined(YR_X64_DX11)
			YR::Display::Set_Battle_Hud(nullptr, 0, {}, YR::Display::BattleHud::BriefSlot);
#endif
			panel = {};
			panel.painting=true;
		}
		return;
	}
	// The brief service already decoded legacy escapes, including literal ##.
	const YR::Text::LayoutScope formatted(YR::Text::LayoutRole::FormattedPanel);
	if (!panel.Update(*font,*text,current)) return;

	const int inset = std::clamp(GameExtensions::CinemaFrame.bar_height, 0, view.Height / 2);
	view.Y += inset;
	view.Height -= 2 * inset;
#if defined(YR_X64_DX11)
	// Only reserve the right side while a real panel or radar is visible.
	const auto& active = YR::Display::battleHud;
	if (&hud != CompositeSurface && (active.mask & (1u << YR::Display::BattleHud::RadarSlot)))
		view.Width -= MAX(YR::Display::floatingRadar.width, int(YR::Display::battlePresentation.drawerWidth));
	if (active.mask & (1u << YR::Display::BattleHud::CinemaPanelSlot)) {
		const auto left = int(active.layers[YR::Display::BattleHud::CinemaPanelSlot].bounds.left);
		if (left > view.X) view.Width = MIN(view.Width, left - view.X);
	}
#endif
	YR_BriefBoxV1 box{};
	if (!service->place(service->state, view.Width, view.Height, panel.width, panel.height, &box)) return;
	if (!current()) return;
	if (box.width <= 0 || box.width > view.Width || box.height <= 0 || box.height > view.Height + 4000 ||
		box.x < 0 || box.x > view.Width || box.y < -4000 || box.y >= view.Height ||
		box.padding < 0 || box.padding > 4096 || box.advance < 1 || box.advance > 65536) return;
	const int x = view.X + box.x, y = view.Y + box.y;
	const int pad = box.padding;
	const auto rect = Intersect(view, Rect(x - pad, y - pad, box.width + 2 * pad, box.height + 2 * pad));
	if (!rect.Is_Valid()) return;
#if defined(YR_X64_DX11)
	YR::Tutorial::Mark(YR::Tutorial::Kind::Brief,{rect.X,rect.Y,rect.Width,rect.Height});
	if (&hud != CompositeSurface) {
		constexpr unsigned slot = YR::Display::BattleHud::BriefSlot;
		auto& layers = YR::Display::battleHud;
		auto& layer = layers.layers[slot];
		const Rect raster(x - rect.X, y - rect.Y, rect.Width, rect.Height);
		const bool rebuild = raster != panel.raster || panel.rasterAdvance != box.advance;
		if (rebuild) {
			panel.pixels.assign(size_t(rect.Width) * rect.Height, 0);
			BSurface target(rect.Width, rect.Height, 2, panel.pixels.data());
			panel.Paint(target, *font, target.Get_Rect(), raster.X, raster.Y, box.advance);
			panel.raster = raster;
			panel.rasterAdvance = box.advance;
		}
		// The HUD mask is renewed each frame. Retain the upload revision
		// while only the on-screen location changes (e.g. moving bars).
		const RECT bounds{rect.X, rect.Y, rect.X + rect.Width, rect.Y + rect.Height};
		if (rebuild || layer.data != panel.pixels.data())
			YR::Display::Set_Battle_Hud(panel.pixels.data(), rect.Width * 2, bounds, slot, box.backdrop_percent);
		else {
			layer.bounds = bounds;
			layer.backdropOpacity = (std::min)(100u, box.backdrop_percent);
			layers.mask |= 1u << slot;
		}
		return;
	}
#endif
	hud.Fill_Rect_Trans(rect, RGBClass(0, 0, 0), box.backdrop_percent);
	panel.Paint(hud, *font, rect, x, y, box.advance);
	TacticalMap->Register_Dirty_Area(rect - TacticalRect.TopLeft);
}

#if defined(YR_X64_DX11)
void Draw_Lighting_Panel(const Rect& view)
{
	using namespace YR::Display;
	auto* font = BitFont::Instance;
	if (!font || !font->InternalPTR || !BitText::Instance) return;
	lightingPanel.Layout(view.X,view.Y,view.Width,view.Height,font->field_1C);
	auto p = lightingPanel;
	if (!p.width) return;
	constexpr unsigned slot = BattleHud::LightingSlot;
	struct PanelState {
		const void* face;
		int x,y,width,height,page,row,minute;
		bool replay;
		int detail;
		bool hardware;
		RenderBudget::Estimate cost;
		unsigned languageRevision;
		int tabs;
		unsigned weatherMask;
		bool weatherFailed,weatherSaveFailed;
		float values[LightingPanel::maxRows]{};
		bool operator==(const PanelState&) const = default;
	};
	static thread_local PanelState previous{};
	static thread_local std::vector<unsigned short> pixels;
	PanelState state{font->InternalPTR,p.x,p.y,p.width,p.height,p.page,p.row,
		p.page == 0 ? sunLight.minutes : 0,YR::Spawn::Replay::Playing(),p.detail,p.hardware,p.EstimateCost(),AresCSF::TextRevision(),
		p.Tabs(),weatherPanel.options.available,weatherPanel.failed,weatherPanel.saveFailed};
	// At most eight visible controls. Retain both the raster and its GPU upload when idle.
	for (int i=0;i<p.Count();++i) state.values[i] = p.Value(i);
	if (state == previous && !pixels.empty() && battleHud.layers[slot].data == pixels.data()) {
		battleHud.mask |= 1u << slot;
		lightingInputs.Begin() = LightingInput::Layout();
		return;
	}
	const RECT boundsOnScreen{p.x,p.y,p.x+p.width,p.y+p.height};
	p.x = p.y = 0;
	pixels.resize(size_t(p.width)*p.height);
	BSurface hud(p.width,p.height,2,pixels.data());
	const Rect box = hud.Get_Rect();
	const auto rgb = [](int r,int g,int b) { return static_cast<unsigned short>(DSurface::Build_Hicolor_Pixel(r,g,b)); };
	const auto ice = rgb(109,222,250), white = rgb(235,244,250), dim = rgb(148,174,192);
	const auto line = rgb(52,78,98), selected = rgb(23,53,72), gold = rgb(255,201,98);
	hud.Fill_Rect(box,rgb(9,19,30));
	hud.Draw_Rect(box,line);
	auto bounds = font->Bounds;
	const auto clip = font->SetClipMode(true);
	const auto color = font->Color;
	const auto shadow = font->DefaultColor2;
	const int origin = font->field_20;
	font->SetShadowColor(0);
	auto label = [&](const wchar_t* text, int x, int y, int w, unsigned short ink) {
		y += (p.step - font->field_1C)/2;
		LTRBStruct area{x,y,x+w-1,y+font->field_1C+1};
		font->SetBounds(&area);
		font->SetColor(ink);
		BitText::Instance->DrawShadow(font,&hud,text,x,y,w,font->field_1C+1,0,0,0);
	};
	const int end = p.x+p.width;
	const auto tr = AresCSF::OptionalText;
	const auto cost = state.cost;
	const auto title = p.hardware ? tr("YRHUD:TitleGPU",L"Lighting   GPU") : tr("YRHUD:TitleCPU",L"Lighting   CPU");
	const bool showWarning=cost.warning && end>=320;
	label(title,p.x+12,p.y,end-(showWarning ? 224 : 119),white);
	label(tr("YRHUD:Reset",L"Reset"),end-96,p.y,60,gold);
	label(tr("YRHUD:Close",L"X"),end-23,p.y,18,dim);
	const wchar_t* tabs[] = {tr("YRHUD:Scene",L"Scene"),tr("YRHUD:Bloom",L"Bloom"),
		tr("YRHUD:Water",L"Water"),tr("YRHUD:Detail",L"Detail"),tr("YRHUD:Weather",L"Weather")};
	for (int i=0;i<state.tabs;++i) {
		const int x = p.x + (i*p.width+state.tabs-1)/state.tabs;
		const int w = p.x + ((i+1)*p.width+state.tabs-1)/state.tabs - x;
		if (i == p.page) {
			hud.Fill_Rect(Rect(x+1,p.y+p.step,w-1,p.step),selected);
			hud.Fill_Rect(Rect(x+1,p.Top()-2,w-1,2),ice);
		}
		const int pad=state.tabs==5 ? 5 : 12;
		label(tabs[i],x+pad,p.y+p.step,w-pad-2,i == p.page ? ice : dim);
	}
	for (int i=0;i<p.Count();++i) {
		const int y = p.Top() + i*p.step;
		const auto& item = p.pages[p.page][i];
		const int value = p.Position(i);
		const int mid = y+p.step/2;
		if (i == p.row) hud.Fill_Rect(Rect(p.x+1,y,p.width-2,p.step),selected);
		if (!p.Available(i)) {
			label(tr(item.key,item.name),p.x+12,y,99,dim);
			if (p.Weather()) {
				label(p.hardware ? tr("YRHUD:WeatherMed",L"Medium+ quality") : tr("YRHUD:GPU",L"GPU only"),
					p.Track(),y,end-p.Track()-6,dim);
				continue;
			}
			const auto effect=ControlEffect(p.page*p.rows+i);
			label(p.detail<RequiredDetail(effect) ? (RequiredDetail(effect)==2 ? tr("YRHUD:High",L"High detail") : tr("YRHUD:Medium",L"Med+ detail"))
				: tr("YRHUD:GPU",L"GPU only"),p.Track(),y,end-p.Track()-6,dim);
			continue;
		}
		label(tr(item.key,item.name),p.x+12,y,99,white);
		wchar_t number[16];
		if (p.Weather() && !i) {
			const wchar_t* names[]={tr("YRHUD:WeatherAuto",L"Automatic"),tr("YRHUD:Off",L"OFF"),
				tr("YRHUD:Drizzle",L"Drizzle"),tr("YRHUD:RainMode",L"Rain"),tr("YRHUD:Storm",L"Thunderstorm"),tr("YRHUD:AfterRain",L"After rain"),
				tr("YRHUD:Showcase",L"Demo cycle"),tr("YRHUD:Snowfall",L"Snowfall")};
			static_assert(std::size(names)==YR_WEATHER_MODES);
			const int right=end-10;
			hud.Fill_Rect(Rect(p.Track(),y+3,22,p.step-6),line);
			hud.Fill_Rect(Rect(right-22,y+3,22,p.step-6),line);
			label(L"<",p.Track()+7,y,15,ice);
			label(names[value],p.Track()+30,y,right-p.Track()-54,i==p.row ? gold : white);
			label(L">",right-15,y,15,ice);
			continue;
		}
		if (item.maximum == 1) {
			hud.Fill_Rect(Rect(p.Track(),mid-5,28,10),value ? ice : line);
			hud.Fill_Rect(Rect(p.Track()+(value ? 16 : 0),mid-7,12,14),white);
			label(value ? tr("YRHUD:On",L"ON") : tr("YRHUD:Off",L"OFF"),end-61,y,58,i == p.row ? gold : ice);
			continue;
		} else {
			const int span = p.End()-p.Track();
			const int level = value*span/item.maximum;
			hud.Fill_Rect(Rect(p.Track(),mid-2,span,4),line);
			if (level) hud.Fill_Rect(Rect(p.Track(),mid-2,level,4),ice);
			hud.Fill_Rect(Rect(p.Track()+level-3,mid-6,6,12),i == p.row ? gold : white);
			if (p.page == 0 && i == 3) swprintf_s(number,L"%02d:%02d",sunLight.minutes/60,sunLight.minutes%60);
			else if ((p.page == 0 && i == 7) || (p.page == 3 && i == 6)) swprintf_s(number,L"%.2fx",double(p.Value(i)));
			else if (p.page == 1 && i == 5) swprintf_s(number,L"%d",value+1);
			else if (p.Weather()) swprintf_s(number,L"%d",weatherPanel.Value(i));
			else swprintf_s(number,L"%.2f",double(p.Value(i)));
		}
		label(number,end-61,y,58,i == p.row ? gold : ice);
	}
	const int footer=p.y+p.step*(p.PanelRows()+2);
	hud.Fill_Rect(Rect(1,footer,end-2,1),line);
	if (p.Weather()) {
		const auto mode=weatherPanel.options.mode;
		const auto flags=weatherPanel.options.flags;
		const auto status=!p.hardware ? tr("YRHUD:NeedsGPU",L"Requires GPU rendering") :
			mode==YR_WEATHER_AUTO ? tr("YRHUD:AutoHint",L"Weather follows the map climate") :
			mode==YR_WEATHER_CLEAR ? tr("YRHUD:WeatherOffHint",L"Weather off. Settings kept.") :
			mode==YR_WEATHER_SHOWCASE ? tr("YRHUD:DemoHint",L"Demo cycle every 240 ticks") :
			tr("YRHUD:FixedHint",L"Fixed weather");
		const auto hint=!p.Available(p.row) ? tr("YRHUD:WeatherLocked",L"Check the renderer and quality") :
			p.row==7 ? tr("YRHUD:FramesHint",L"Ticks to full cover at peak snowfall") :
			p.row==6 && (!(flags & YR_WEATHER_PRECIPITATION) || !(flags & YR_WEATHER_SNOW_COVER)) ?
				tr("YRHUD:RoofRequire",L"Enable precipitation and snow cover") :
			p.row==6 ? tr("YRHUD:RoofHint",L"New buildings on snow maps only") :
			p.row==9 && !(flags & YR_WEATHER_LIGHTNING) ? tr("YRHUD:ThunderHint",L"Thunder follows lightning") :
			p.row==8 || p.row==9 ? tr("YRHUD:StormHint",L"Only in thunderstorms") :
			p.row==4 && !(flags & YR_WEATHER_WETNESS) ? tr("YRHUD:WetRequire",L"Enable wet surfaces for reflections") :
			tr("YRHUD:WeatherHelp",L"Click or scroll to change");
		label(status,12,footer,end-24,white);
		label(hint,12,footer+p.step,end-24,dim);
		if (state.weatherFailed) label(tr("YRHUD:WeatherError",L"Weather change rejected"),12,footer+2*p.step,end-24,gold);
		else if (YR::Files::startup.Has(YR_NAME_SETTINGS)) {
			const auto* prefix = state.weatherSaveFailed ? tr("YRHUD:WeatherSaveErrorTo",L"Could not save")
				: tr("YRHUD:WeatherSavedTo",L"Saved in");
			wchar_t statusFile[256];
			_snwprintf_s(statusFile, _TRUNCATE, L"%ls %hs", prefix, YR::Files::Settings());
			label(statusFile,12,footer+2*p.step,end-24,state.weatherSaveFailed ? gold : ice);
		}
		else if (state.weatherSaveFailed) label(tr("YRHUD:WeatherSaveError",L"Could not save ra2md.ini"),12,footer+2*p.step,end-24,gold);
		else label(tr("YRHUD:WeatherFile",L"Saved in ra2md.ini"),12,footer+2*p.step,end-24,ice);
	} else if (!p.Available(p.row)) {
		const auto effect=ControlEffect(p.page*p.rows+p.row);
		label(p.detail<RequiredDetail(effect) ? tr("YRHUD:Locked",L"Locked by visual detail")
			: tr("YRHUD:NeedsGPU",L"Requires GPU rendering"),12,footer,end-24,dim);
	} else if (cost.current<0) {
		label(tr("YRHUD:Unknown",L"Render estimate unavailable"),12,footer,end-24,dim);
	} else {
		const auto red = rgb(255,135,91), green = rgb(106,226,162);
		const auto meter = [&](const wchar_t* caption, int y, int percent) {
			const int span=p.End()-p.Track();
			const int fill=((std::min)(100,percent)*span+50)/100;
			const auto ink=percent>100 ? red : percent>=85 ? gold : green;
			label(caption,12,y,99,white);
			hud.Fill_Rect(Rect(p.Track(),y+p.step/2-3,span,6),line);
			if (fill) hud.Fill_Rect(Rect(p.Track(),y+p.step/2-3,fill,6),ink);
			wchar_t value[16];
			swprintf_s(value,L"%d%%",percent);
			label(value,end-64,y,61,ink);
		};
		meter(tr("YRHUD:Current",L"Current"),footer,cost.current);
		meter(cost.disabling ? tr("YRHUD:IfOff",L"If disabled") : tr("YRHUD:IfOn",L"If enabled"),
			footer+p.step,cost.projected);
		const int bottom=footer+2*p.step;
		wchar_t change[24], target[24];
		swprintf_s(change,L"%.1f%%",std::abs(cost.changeTenths)/10.);
		swprintf_s(target,L"%d %.12ls",cost.target,tr("YRHUD:FPS",L"FPS"));
		label(cost.disabling ? tr("YRHUD:Saves",L"Saves") : tr("YRHUD:Adds",L"Adds"),12,bottom,70,dim);
		label(change,84,bottom,end/2-85,cost.disabling ? green : gold);
		label(cost.unlimited ? tr("YRHUD:Reference",L"Ref.") : tr("YRHUD:Target",L"Target"),
			end/2,bottom,end-end/2-67,dim);
		label(target,end-65,bottom,62,white);
		if (showWarning) label(tr("YRHUD:Over",L"Over budget!"),end-210,p.y,100,red);
	}
	font->Set_Tab_Origin(origin);
	font->SetColor(color);
	font->SetShadowColor(shadow);
	font->SetClipMode(clip);
	font->SetBounds(&bounds);
	Set_Battle_Hud(pixels.data(),p.width*2,boundsOnScreen,slot);
	if (battleHud.mask & (1u << slot)) lightingInputs.Begin() = LightingInput::Layout();
	previous = state;
}
#endif

void Paint_Replay_Bar(Surface& hud, BitFont* font, const YR::Spawn::Replay::BarLayout& g,
	const YR::Spawn::Replay::BarState& bar)
{
	using namespace YR::Spawn::Replay;
	const auto rect = [](BarRect r) { return Rect(r.x, r.y, r.width, r.height); };
	const auto border = DSurface::Build_Hicolor_Pixel(144, 128, 72);
	const auto track = DSurface::Build_Hicolor_Pixel(40, 48, 40);
	const auto progress = DSurface::Build_Hicolor_Pixel(48, 104, 64);
	const auto marker = DSurface::Build_Hicolor_Pixel(255, 216, 64);
	const auto panel = rect(g.panel);
	hud.Fill_Rect(panel, DSurface::Build_Hicolor_Pixel(8, 12, 16));
	hud.Draw_Rect(panel, border);
	const bool canBack = bar.CanBack();
	const bool canForward = bar.CanForward();
	hud.Draw_Rect(rect(g.start), border);
	hud.Draw_Rect(rect(g.back), canBack ? border : track);
	hud.Draw_Rect(rect(g.pause), border);
	hud.Draw_Rect(rect(g.forward), canForward ? border : track);
	hud.Draw_Rect(rect(g.end), border);
	hud.Draw_Rect(rect(g.slower), border);
	hud.Draw_Rect(rect(g.faster), border);
	hud.Fill_Rect(rect(g.timeline), track);
	const int filled = BarFrameOffset(bar.frame, bar.last, g.timeline.width);
	hud.Fill_Rect(Rect(g.timeline.x, g.timeline.y, filled + 1, g.timeline.height), progress);
	if (bar.checkpoint > 0 && bar.last > 0) {
		const int mark = g.timeline.x + BarFrameOffset(bar.checkpoint, bar.last, g.timeline.width);
		hud.Fill_Rect(Rect(mark, g.timeline.y, 1, g.timeline.height), DSurface::Build_Hicolor_Pixel(64, 224, 255));
	}
	if (bar.target >= 0 && bar.last > 0) {
		const int mark = g.timeline.x + BarFrameOffset(bar.target, bar.last, g.timeline.width);
		hud.Fill_Rect(Rect(mark, g.timeline.y, 1, g.timeline.height), marker);
	}

	auto bounds = font->Bounds;
	const auto clip = font->SetClipMode(true);
	const auto color = font->Color;
	const auto shadow = font->DefaultColor2;
	const int origin = font->field_20;
	const auto bright = static_cast<unsigned short>(DSurface::Build_Hicolor_Pixel(240, 232, 184));
	font->SetColor(bright);
	font->SetShadowColor(0);
	const auto text = [&](const wchar_t* value, BarRect r) {
		LTRBStruct area{r.x + 2, r.y + 2, r.x + r.width - 2, r.y + r.height - 2};
		font->SetBounds(&area);
		BitText::Instance->DrawShadow(font, &hud, value, area.Left, area.Top,
			r.width - 4, r.height - 4, 1, 0, 0);
	};
	text(L"|<", g.start);
	text(L">|", g.end);
	if (g.pause.width >= 72) text(bar.paused ? L"Resume" : L"Pause", g.pause);
	else text(bar.paused ? L">" : L"||", g.pause);
	if (!canBack) font->SetColor(static_cast<unsigned short>(border));
	text(L"-1", g.back);
	font->SetColor(canForward ? bright : static_cast<unsigned short>(border));
	text(L"+1", g.forward);
	font->SetColor(bright);
	text(L"-", g.slower);
	text(L"+", g.faster);
	wchar_t label[96];
	if (g.status.width < 100) swprintf_s(label, L"%d", bar.fps);
	else if (g.status.width < 200) swprintf_s(label, L"%d fps", bar.fps);
	else if (bar.target >= 0) swprintf_s(label, L"%d fps  Seeking", bar.fps);
	else if (bar.checkpointFailed) swprintf_s(label, L"%d fps  Save failed", bar.fps);
	else if (bar.checkpoint > 0) swprintf_s(label, L"%d fps  Bookmark %d", bar.fps, bar.checkpoint);
	else swprintf_s(label, L"%d fps  [B] Bookmark", bar.fps);
	text(label, g.status);
	if (bar.target >= 0)
		swprintf_s(label, L"%d / %d  -> %d", bar.frame, bar.last, bar.target);
	else swprintf_s(label, L"%d / %d", bar.frame, bar.last);
	text(label, g.timeline);
	font->Set_Tab_Origin(origin);
	font->SetColor(color);
	font->SetShadowColor(shadow);
	font->SetClipMode(clip);
	font->SetBounds(&bounds);
}

void Draw_Replay_Bar(Surface& hud, const Rect& view, const YR::Spawn::Replay::BarState bar)
{
	using namespace YR::Spawn::Replay;
	auto* font = BitFont::Instance;
	if (!font || !font->InternalPTR || !BitText::Instance) return;
	const auto g = MakeBarLayout(view.X, view.Y, view.Width, view.Height, font->field_1C);
	if (!g.panel.width) return;
	const auto& p = g.panel;
#if defined(YR_X64_DX11)
	YR::Tutorial::Mark(YR::Tutorial::Kind::Replay,{p.x,p.y,p.width,p.height});
	if (&hud != CompositeSurface) {
		// Set_Battle_Hud borrows pixels until capture. Drawing on the shared
		// HUD would let later messages and performance overlays overwrite them.
		constexpr auto slot = YR::Display::BattleHud::ReplaySlot;
		static thread_local std::unique_ptr<unsigned short[]> pixels;
		static thread_local size_t capacity = 0;
		const auto required = size_t(p.width) * p.height;
		if (required > capacity) {
			auto* next = new (std::nothrow) unsigned short[required];
			if (!next) {
				YR::Display::Set_Battle_Hud(nullptr, 0, {}, slot);
				return;
			}
			pixels.reset(next);
			capacity = required;
		}
		BSurface target(p.width, p.height, 2, pixels.get());
		Paint_Replay_Bar(target, font, g.Local(), bar);
		YR::Display::Set_Battle_Hud(pixels.get(), p.width * 2,
			{p.x, p.y, p.x + p.width, p.y + p.height}, slot);
		if (!(YR::Display::battleHud.mask & (1u << slot))) return;
	} else
#endif
	{
		Paint_Replay_Bar(hud, font, g, bar);
		TacticalMap->Register_Dirty_Area(Rect(p.x, p.y, p.width, p.height) - TacticalRect.TopLeft);
	}
	PublishBarLayout(g, bar);
}
} // namespace

static int Draw_Release_Note(const wchar_t *text, Surface& target, const Rect& view)
{
	auto font = BitFont::Instance;
	if (!font || view.Width <= 8 || view.Height <= 8) return 0;
	int w = 0, h = 0;
	font->GetTextDimension(text, &w, &h, view.Width - 8);
	if (w <= 0 || h <= 0) return 0;
	w = MIN(w, view.Width - 8);
	h = MIN(h, view.Height - 8);
	Rect box(view.X, view.Y + view.Height - h - 4, w + 4, h + 4);
	target.Fill_Rect(view, box, 0);
	LTRBStruct area{box.X + 2, box.Y + 2, box.X + 2 + w, box.Y + 2 + h};
	OwnerDraw::DrawWideText(&target, text, &area, font, 0xff, 0, 0xc, 0, 0, 0);
#if defined(YR_X64_DX11)
	YR::Display::Publish_Battle_Hud(box.X, box.Y, box.Width, box.Height, 0);
#endif
	return box.Height;
}

Rect YR::PerfHud::Panel::Draw(Surface& destination, const Rect& view, int bottomInset) const
{
	auto* font = BitFont::Instance;
	if (!rows || !font || !BitText::Instance) return {0, 0, 0, 0};
	const int step = font->field_1C + 2;
	const int height = rows * step;
	// Measure on a new reading, mode or font, never for each glyph on every frame.
	const bool changed = !measured || face != font->InternalPTR || lineHeight != step;
	if (changed) {
		measured = 0;
		for (int i = 0; i < rows; ++i) {
			int w = 0, h = 0;
			font->GetTextDimension(lines[i].text, &w, &h, 0);
			measured = MAX(measured, w);
		}
		face = font->InternalPTR;
		lineHeight = step;
	}
	const int width = MIN(measured + 2, view.Width - 20);
	const int top = view.Height - bottomInset - height - 8;
	if (top < 3 || width <= 2 || !measured) return {0, 0, 0, 0};

	int x = view.X + 10, y = view.Y + top;
	const Rect background(x - 5, y - 3, width + 10, height + 6);
#if defined(YR_X64_DX11)
	using namespace YR::Display;
	constexpr unsigned slot = BattleHud::PerformanceSlot;
	static thread_local std::vector<unsigned short> pixels;
	const RECT screen{background.X,background.Y,background.X+background.Width,background.Y+background.Height};
	const auto& cached = battleHud.layers[slot];
	if (!changed && !pixels.empty() && cached.data == pixels.data() && EqualRect(&screen,&cached.bounds)) {
		battleHud.mask |= 1u << slot;
		return background;
	}
	pixels.assign(size_t(background.Width)*background.Height,0);
	BSurface raster(background.Width,background.Height,2,pixels.data());
	x = 5;
	y = 3;
#else
	auto& raster = destination;
	destination.Fill_Rect_Trans(background, RGBClass(0, 0, 0), 50);
#endif
	LTRBStruct bounds{x, y, x + width - 1, y + height - 1};
	auto saved = font->Bounds;
	const auto clip = font->SetClipMode(true);
	const auto color = font->Color;
	const auto shadow = font->DefaultColor2;
	const int origin = font->field_20;
	font->SetBounds(&bounds);
	font->SetShadowColor(0);
	for (int i = 0; i < rows; ++i) {
		const auto& line = lines[i];
		const auto pixel = line.level == Level::Normal ? DSurface::Build_Hicolor_Pixel(72, 255, 96)
			: line.level == Level::Warning ? DSurface::Build_Hicolor_Pixel(255, 224, 32)
			: line.level == Level::Critical ? DSurface::Build_Hicolor_Pixel(255, 64, 48)
			: DSurface::Build_Hicolor_Pixel(208, 208, 208);
		font->SetColor(static_cast<unsigned short>(pixel));
		BitText::Instance->DrawShadow(font, &raster, line.text, x, y + i * step,
			width - 1, step, 0, 0, 0);
	}
	font->Set_Tab_Origin(origin);
	font->SetColor(color);
	font->SetShadowColor(shadow);
	font->SetClipMode(clip);
	font->SetBounds(&saved);
#if defined(YR_X64_DX11)
	Set_Battle_Hud(pixels.data(),background.Width*2,screen,slot,50);
#endif
	return background;
}
#endif
#include "bench.hh"
#if defined(YR_X64_DX11)
#include "game/gpu_sprite_batch.h"
#include "game/battle_view.h"
#include "game/battle_capture.h"
#include "game/render_pointer.h"
#include "game/render_context.h"
#include "game/cinema_frame.h"
#include "game/ecs/view_transition.h"
#include "game/gpu_chrono.h"
#include "game/menu_blit.h"
#include "globals.h"
#endif

// SYNTHETIC: GAMEMD 0x004F4010 SYMBOL
// _$E2

GadgetClass * GScreenClass::Buttons = NULL;

#include "texture3d.h"

namespace Game { bool bDirect3DIsUseable; }
LPDIRECT3DDEVICE2 DAT_008A0DF8;
extern Texture3D * DAT_008A0E08;
Texture3D * DAT_008A0E0C;
Texture3DCache * DAT_008A0E10;
bool DAT_00A9FA94;

// SYNTHETIC: GAMEMD 0x004F4200 SYMBOL
// _$E41

// FUNCTION: GAMEMD 0x004F4220
GScreenClass::GScreenClass(void) :
	ScreenX(0),
	ScreenY(0),
	DrawFlags(GS_REDRAW_ALL)
{
}

// FUNCTION: GAMEMD 0x004F4240
LONG GScreenClass::QueryInterface(REFIID riid, LPVOID * ppvObject)
{
	if (ppvObject == NULL) {
		return(E_POINTER);
	}

	if (riid != IID_IUnknown && riid != IID_IGameMap) {
		return(E_NOINTERFACE);
	}

	*ppvObject = reinterpret_cast<IGameMap *>(this);

	reinterpret_cast<IUnknown *>(*ppvObject)->AddRef();
	return(S_OK);
}

// FUNCTION: GAMEMD 0x004F42A0
void GScreenClass::One_Time(void)
{
	Buttons = 0;
}

// FUNCTION: GAMEMD 0x004F42B0
void GScreenClass::Init(TheaterType theater)
{
	Init_Clear();
	Init_IO();
}

// FUNCTION: GAMEMD 0x004F42D0
void GScreenClass::Init_Clear(void)
{
	DrawFlags = GS_REDRAW_ALL;
}

// FUNCTION: GAMEMD 0x004F42E0
void GScreenClass::Init_IO(void)
{
	Buttons = 0;
}

// FUNCTION: GAMEMD 0x004F42F0
void GScreenClass::Flag_To_Redraw(GScreenRedrawFlags flags)
{
	if (TacticalMap != NULL) {
		TacticalMap->IsToRedraw = true;
	}

	if (flags != GS_REDRAW_DIRTY) {
		if (DrawFlags != GS_REDRAW_ALL) {
			DrawFlags = flags;
		}
		Map.Increment_Redraw_Counter();
	}
}

// FUNCTION: GAMEMD 0x004F4320
void GScreenClass::Input(KeyNumType & key, int & x, int & y)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	FrameCost::Timer controls(FrameCost::InputControls);
    YR::Common::Engine::InputScope localInput;
#endif
	x = Get_Mouse_X();
	y = Get_Mouse_Y();

	if (Buttons != NULL) {
		if (Buttons->Is_List_To_Redraw()) {
			Flag_To_Redraw();
		}

		Surface * oldpage = LogicalSurface;
		LogicalSurface = HiddenSurface;

		key = Buttons->Input();

		LogicalSurface = oldpage;

	} else {
		key = Keyboard->Check();

		if (key != 0) {
			key = Keyboard->Get();
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	controls.Next(FrameCost::InputScreenAI);
#endif
	AI(key, Point2D(x, y));
}

// FUNCTION: GAMEMD 0x004F43F0
bool GScreenClass::SetButtons(GadgetClass & gadget)
{
	return Buttons == &gadget.Head_Of_List();
}

// FUNCTION: GAMEMD 0x004F4410
bool GScreenClass::Add_A_Button(GadgetClass & gadget)
{
	if (SetButtons(gadget)) {
		return false;
	}

	if (Buttons) {
		gadget.Add_Tail(*Buttons);
	} else {
		Buttons = &gadget;
	}
	return true;
}

// FUNCTION: GAMEMD 0x004F4450
bool GScreenClass::Remove_A_Button(GadgetClass & gadget)
{
	if (!SetButtons(gadget)) {
		return false;
	}

	Buttons = (GadgetClass *)gadget.Remove();
	return true;
}

extern bool FUN_0053BAE0(void);
extern void Multiplayer_Debug_Print(bool);

#if defined(YR_X64_DX11)
namespace {
YR::Display::CinemaTextSource::Frame Begin_Cinema_Frame()
{
	using namespace GameExtensions;
	static thread_local YR::Display::CinemaTextSource source;
	YR_CinemaFrameV1 value{};
	const auto service = GameModule().ServiceRevision();
	const auto world = YR::ECS::WorldLifetime();
	if (GameActive && ScenarioActive && TacticalActive && Session.Type == GAME_NORMAL && Scen) {
		const auto* scene = Lookup<YR_CinemaV1>(YR_CINEMA_SERVICE, 1);
		if (scene && scene->frame)
			scene->frame(scene->state, GetTickCount(), Scen->IsInputLocked, VisibleRect.Height, &value);
	}
	if (world != YR::ECS::WorldLifetime() || service != GameModule().ServiceRevision()) value = {};
	auto frame = source.Capture(value, service);
	// Other game-side consumers only need layout and phase, never text.
	value.title = value.location = value.subtitle = nullptr;
	CinemaFrame = value;
	YR::Display::Set_Full_Width_Presentation(value.hide_hud != 0);
	return frame;
}

void Cinema_Text(Surface& target, const wchar_t* text, const Rect& r, bool center, int opacity)
{
	auto* font = BitFont::Instance;
	if (!font || !BitText::Instance || !text || !text[0] || r.Width < 2 || r.Height < 16) return;
	LTRBStruct bounds{r.X, r.Y, r.X + r.Width - 1, r.Y + r.Height - 1};
	auto saved = font->Bounds;
	const auto clip = font->SetClipMode(true);
	const auto color = font->Color;
	const auto shadow = font->DefaultColor2;
	const int origin = font->field_20;
	const int level = 244 * std::clamp(opacity, 0, 1000) / 1000;
	font->SetBounds(&bounds);
	font->SetColor(static_cast<unsigned short>(DSurface::Build_Hicolor_Pixel(level, level, level)));
	font->SetShadowColor(0);
	BitText::Instance->DrawShadow(font, &target, text, r.X, r.Y, r.Width - 1, r.Height, center ? 1 : 0, 0, 0);
	font->Set_Tab_Origin(origin);
	font->SetColor(color);
	font->SetShadowColor(shadow);
	font->SetClipMode(clip);
	font->SetBounds(&saved);
}

void Draw_Cinema_Frame(Surface& target, const YR::Display::CinemaTextSource::Frame& input)
{
	using namespace YR::Display;
	if (!input.Current(GameExtensions::GameModule().ServiceRevision())) return;
	const auto& frame = input.value;
	// Each band has its own backing. A later message, subtitle or overlay
	// may overlap it without overwriting its texture before DX11 submission.
	struct Raster {
		std::vector<unsigned short> top, bottom, glyphs;
		const void* face{};
		uint64_t epoch{}, world{}, text{}, caption{}, glyphContent{};
		int width{}, height{}, span{}, rows{}, band{}, lineHeight{};
		bool title{};
	};
	static Raster cache;
	if (!frame.bar_height && !frame.subtitle) {
		if (cache.width && !frame.hide_hud) {
			Set_Battle_Hud(nullptr, 0, {}, BattleHud::CinemaTopSlot);
			Set_Battle_Hud(nullptr, 0, {}, BattleHud::CinemaBottomSlot);
			Set_Battle_Hud(nullptr, 0, {}, BattleHud::SubtitleSlot);
			cache = {};
		}
		return;
	}
	const bool layer = &target != CompositeSurface;
	const int width = target.Get_Width(), height = target.Get_Height();
	if (width < 40 || height < 64) return;
	auto* font = BitFont::Instance;
	const auto epoch = input.service;
	if (cache.width != width || cache.height != height || epoch != cache.epoch || input.world != cache.world ||
		(font && (cache.face != font->InternalPTR || cache.lineHeight != font->field_1C))) {
		// Inactive slots can still point into these vectors. Revoke them
		// before releasing storage, including on a same-size scenario load.
		Set_Battle_Hud(nullptr, 0, {}, BattleHud::CinemaTopSlot);
		Set_Battle_Hud(nullptr, 0, {}, BattleHud::CinemaBottomSlot);
		Set_Battle_Hud(nullptr, 0, {}, BattleHud::SubtitleSlot);
		cache = {};
		cache.world = input.world;
		cache.width = width;
		cache.height = height;
		cache.epoch = epoch;
		if (font) {
			cache.face = font->InternalPTR;
			cache.lineHeight = font->field_1C;
		}
	}
	const int bar = std::clamp(frame.bar_height, 0, height / 2);
	if (bar) {
		const Rect top(0, 0, width, bar), bottom(0, height - bar, width, bar);
		const int left = MAX(12, width / 48);
		auto title = [&](Surface& dst, int y) {
			Cinema_Text(dst, frame.title, {left, y + 5, width - 2 * left, MIN(21, bar - 5)}, false, 1000);
			Cinema_Text(dst, frame.location, {left, y + 26, width - 2 * left, MIN(21, bar - 26)}, false, 1000);
		};
		if (layer) {
			const bool titled = frame.title || frame.location;
			if (cache.band != bar || cache.title != titled || !battleHud.layers[BattleHud::CinemaTopSlot].data ||
				(titled && cache.caption != input.content)) {
				const auto size = size_t(width) * std::clamp(frame.full_bar_height, bar, height / 2);
				if (cache.top.size() < size) {
					cache.top.resize(size);
					cache.bottom.resize(size);
				}
				BSurface raster(width, bar, 2, cache.bottom.data());
				if (cache.title) raster.Fill_Rect({0, 0, width, MIN(bar, 48)}, 0);
				if (titled) title(raster, 0);
				cache.band = bar;
				cache.title = titled;
				cache.caption = input.content;
				Set_Battle_Hud(cache.top.data(), width * 2, {0, 0, width, bar}, BattleHud::CinemaTopSlot);
				Set_Battle_Hud(cache.bottom.data(), width * 2, {0, bottom.Y, width, height}, BattleHud::CinemaBottomSlot);
			} else battleHud.mask |= (1u << BattleHud::CinemaTopSlot) | (1u << BattleHud::CinemaBottomSlot);
		} else {
			target.Fill_Rect(top, 0);
			target.Fill_Rect(bottom, 0);
			title(target, bottom.Y);
			TacticalMap->Register_Dirty_Area(top - TacticalRect.TopLeft);
			TacticalMap->Register_Dirty_Area(bottom - TacticalRect.TopLeft);
		}
	}
	if (!frame.subtitle || !font) return;
	const int available = width - 2 * (width / 10), bottom = height - 36;
	const bool dirty = !cache.rows || cache.text != input.content;
	if (dirty) {
		int w = 0, h = 0;
		font->GetTextDimension(frame.subtitle, &w, &h, available - 8);
		cache.rows = std::clamp(h + 4, 24, bottom);
		cache.span = std::clamp(w + 8, 8, available);
		cache.text = input.content;
	}
	const int rows = cache.rows, span = cache.span;
	const int y = std::clamp(height - (std::clamp(frame.full_bar_height, 0, height / 2) + rows) / 2, 0, bottom - rows);
	const Rect r((width - span) / 2, y, span, rows);
	if (layer) {
		auto& subtitle = battleHud.layers[BattleHud::SubtitleSlot];
		// The software path can measure a new subtitle without updating
		// the retained overlay. Never treat a size hit as a glyph hit.
		if (cache.glyphContent != input.content || !subtitle.data) {
			cache.glyphs.assign(size_t(span) * rows, 0xf81f);
			BSurface raster(span, rows, 2, cache.glyphs.data());
			Cinema_Text(raster, frame.subtitle, raster.Get_Rect(), true, 1000);
			cache.glyphContent = input.content;
			Set_Battle_Hud(cache.glyphs.data(), span * 2, {r.X, y, r.X + span, y + rows}, BattleHud::SubtitleSlot);
		} else {
			// Layout can move while the text and its texture stay unchanged.
			subtitle.bounds = {r.X, y, r.X + span, y + rows};
			battleHud.mask |= 1u << BattleHud::SubtitleSlot;
		}
		subtitle.opacity = std::clamp(frame.subtitle_opacity, 0, 1000);
	} else {
		Cinema_Text(target, frame.subtitle, r, true, frame.subtitle_opacity);
		TacticalMap->Register_Dirty_Area(r - TacticalRect.TopLeft);
	}
}
}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b_native.h"
#include "game/extensions/yrpp_b_commands.h"
#include "game/extensions/client_presentation.h"
#include "_rules.h"
#include "rules.h"
namespace FPSCounter { extern unsigned CurrentFrameRate; }
extern bool GameInFocus;
bool GameExtensions::Battle::SkipPresentation() noexcept
{
	// Only the ordinary main-loop redraw calls this. Leave explicit captures,
	// nested transitions and the input/present pipeline entirely native.
	const bool notice=Enabled(YR_B_NOTICE);
	if ((!notice && !Client::Visuals()) || !GameInFocus || !GameActive || !ScenarioActive ||
		!TacticalActive || !Scen || !Rule || !MouseCursor || !TacticalMap ||
		Session.Play || Session.Record || Session.Attract || SpecialDialog || _dialog_count ||
		Debug_MotionCapture || Scen->IsInputLocked || !Map.DirtyOnly() ||
		Map.IsTargettingMode!=SUPER_NONE || Map.ScreenX || Map.ScreenY || Frame<=0 ||
		Rule->DetailMinFrameRateNormal<=0 || !FPSCounter::CurrentFrameRate ||
		FPSCounter::CurrentFrameRate>=unsigned(Rule->DetailMinFrameRateNormal)) return false;
#if defined(YR_X64_DX11)
	if (GameExtensions::Heading::Forming() || GameExtensions::Heading::Dragging() || GameExtensions::CinemaFrame.hide_hud ||
		YR::Spawn::Replay::Playing()) return false;
#endif
	if (FUN_0053BAE0()) return false;
	auto e=Native(YR_B_NOTICE,0,PlayerPtr);
	e.kind=YR_B_FRAME_NOTICE;
	e.data.notice.fps=int(FPSCounter::CurrentFrameRate);
	e.data.notice.threshold=Rule->DetailMinFrameRateNormal;
	const int period=notice ? Reduce(e,0,INT32_MAX) : 0;
	return Client::Visual(YR_UI_FRAME,period>=2 && Frame%period==0,1,Frame,
		e.data.notice.fps,e.data.notice.threshold)!=0;
}
#endif

// FUNCTION: GAMEMD 0x004F4480
void GScreenClass::Render(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Spawn::Replay::RenderScope replayDisplay(Session.MultiplayerObserver);
    YR::Common::Engine::PresentationScope displayScope;
#endif
#if defined(YR_X64_DX11)
	YR::Display::RenderContext screen(YR::Display::RenderContext::Screen);
	if (!screen) return;
	// Retire the old perspective before any frame can borrow its retained
	// terrain, radar, sidebar or prepared draw commands. Nested renders of
	// the same perspective must not revoke the outer frame.
	static thread_local YR::ECS::ViewTransition perspective;
	const bool activeWorld = GameActive && ScenarioActive && TacticalActive;
	if (activeWorld && perspective.Observe(YR::Display::CurrentBattleView(),
			PlayerPtr ? PlayerPtr->Fetch_ID() : -1, Scen && Scen->Special.IsFogOfWar)) {
		YR::Display::Invalidate_Battlefield_View();
		if (DrawFlags != GS_REDRAW_ALL) Flag_To_Redraw(GS_REDRAW_ALL);
	}
	YR::Tutorial::BeginFrame();
	const auto cinema = Begin_Cinema_Frame();
	// A nested chrono render targets a temporary surface, never the user's
	// screenshot or save preview. The primary is committed separately.
	const bool mainWorld = activeWorld && !DAT_00A9FA94 && !YR::Display::RenderContext::Changes();
	if (YR::Display::lightingPanel.ReadyToSave()) YR::Display::Save_Lighting_Settings();
	const bool drawTactical = !FUN_0053BAE0() ||
		!YR::Display::chronoCut.Fits(CompositeSurface->Get_Width(), CompositeSurface->Get_Height());
	if (YR::Display::Battlefield_Active()) {
		// The radar and sliding strip own snapshots. Text layers are rebuilt below.
		YR::Display::battleHud.mask &= Map.IsSidebarActive && !Debug_Map
			? (1u << YR::Display::BattleHud::RadarSlot) | (1u << YR::Display::BattleHud::DrawerSlot) : 0u;
	} else {
		YR::Display::battleHud.mask = 0;
		YR::Display::battleHud.native = {VisibleRect.Width,VisibleRect.Height};
	}
	// The nested chrono capture draws the new world without presenting it.
	// Transition frames still need the ordered scene queue for later UI draws.
	// Transition frames skip the pan pass that retires the previous foreground.
	// Start their queue empty while retaining the independent frozen scene.
	if (!drawTactical) YR::Display::Invalidate_Terrain_Frame();
	YR::Display::SpriteFrameScope frame(GameActive && ScenarioActive && TacticalActive, mainWorld && drawTactical);
	const auto capture = mainWorld ? YR::Display::battleCapture.Begin(frame.Recording())
		: YR::Display::BattleCapture::Stamp{};
	YR::Display::HudPaintScope hudPaint(capture);
	YR::Display::lightingPanel.ApplyLimits(Options.DetailLevel,YR::Display::renderBudget.Enhancements());
#endif
	Surface * oldpage = LogicalSurface;
	LogicalSurface = CompositeSurface;

	MouseCursor->Erase_Mouse(CompositeSurface);

	bool redraw = DrawFlags != GS_REDRAW_DIRTY;
	bool complete = DrawFlags == GS_REDRAW_ALL;
#if defined(YR_X64_DX11)
	// A frozen chrono frame consumes no terrain, depth or sidebar redraws.
	// Keep requests from campaign actions until a live pass handles them.
	if (drawTactical) {
		YR::Display::sunLight.Update(::Frame);
		if (YR::Display::weatherPanel.owner) {
			const unsigned theater=Scen && unsigned(Scen->Theater)<THEATER_COUNT ? unsigned(Scen->Theater)+1u : 0u;
			const auto cue=GameExtensions::Rendering::UpdateSky(unsigned(::Frame),theater,GetTickCount64());
			if (cue.metres && Rule && Rule->LightningSounds.Count()>0) {
				const int sound=Rule->LightningSounds[cue.index%unsigned(Rule->LightningSounds.Count())];
				if (sound>=0) VocClass::PlayGlobal(sound,1.f/(1.f+0.00068f*cue.metres),0x2000);
			}
		}
		YR::Display::cloudMotion.Update(::Frame,YR::Display::surfaceSettings.cloudSpeed);
		YR::Display::cloudFrame.Publish({YR::Display::cloudMotion.Seconds(),YR::Display::surfaceSettings.Clouds()});
		// Invalidate both depth in the pan pass and retained terrain in the
		// background pass when switching between baked and dynamic shadows.
		static thread_local unsigned previousEffects = 0;
		const unsigned effects = (YR::Display::bloomSettings.enabled ? 1u : 0u)
			| (YR::Display::waterSettings.enabled ? 2u : 0u)
			| (YR::Display::sunLight.shadows ? 4u : 0u)
			| (YR::Display::surfaceSettings.Ground() ? 8u : 0u)
			| (YR::Display::surfaceSettings.metal > 0 ? 16u : 0u);
		if (effects != previousEffects) redraw = true;
		previousEffects = effects;
		DrawFlags = GS_REDRAW_DIRTY;
#else
	DrawFlags = GS_REDRAW_DIRTY;
	if (!FUN_0053BAE0()) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		FrameCost::Timer costPan(FrameCost::Pan);
#endif
		TacticalMap->Render(CompositeSurface, redraw, DRAW_PASS_PAN);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		costPan.Stop();
		FrameCost::Timer costBackground(FrameCost::Background);
#endif
		TacticalMap->Render(CompositeSurface, redraw, DRAW_PASS_BACKGROUND);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		costBackground.Stop();
#if defined(YR_X64_DX11)
		if (!frame.ContinueRecording()) {
			LogicalSurface = oldpage;
			return;
		}
#endif
		FrameCost::Timer costSidebar(FrameCost::Sidebar);
#endif
		Draw_It(complete);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		costSidebar.Stop();
#if defined(YR_X64_DX11)
		if (!frame.ContinueRecording()) {
			LogicalSurface = oldpage;
			return;
		}
#endif
		FrameCost::Timer costForeground(FrameCost::Foreground);
#endif
#if defined(YR_X64_DX11)
		YR::Display::PointerFrame hits(capture);
#endif
		TacticalMap->Render(CompositeSurface, redraw, DRAW_PASS_FOREGROUND);
#if defined(YR_X64_DX11)
	} else {
		YR::Display::Draw_Chrono(*CompositeSurface, TacticalRect);
#endif
	}

#if defined(YR_X64_DX11)
	// All ordinary tactical draws are now in producer-owned storage. A
	// sidebar blit may already have needed the primary earlier in Draw_It.
	if (!YR::Display::SpriteFrameScope::BeforePrimary()) {
		LogicalSurface = oldpage;
		return;
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	FrameCost::Timer overlay_cost(FrameCost::Overlay);
#endif
	if (SidebarClass::IsToEraseSidebarMouse && !Debug_Map) {
		MouseCursor->Erase_Mouse(SidebarSurface, true);
		SidebarClass::IsToEraseSidebarMouse = false;
	}

	if (Buttons) Buttons->Draw_All(false);
#if defined(YR_X64_DX11)
	if (hudPaint.Current()) YR::Display::Record_Battlefield_Controls();
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if ((Map.IsTargettingMode!=SUPER_NONE || GameExtensions::Heading::Dragging() || GameExtensions::Heading::Forming()) && MouseCursor) {
		const auto point=MouseCursor->Get_Mouse_Point();
		GameExtensions::Heading::Guide(point.X,point.Y);
	}
#if defined(YR_X64_DX11)
	// The temporary chrono target has no interactive HUD of its own.
	if (!YR::Display::RenderContext::Changes() && (!activeWorld || hudPaint.Current()))
#endif
		GameExtensions::DrawUI();
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Surface* hud = CompositeSurface;
	Rect view = TacticalRect;
#if defined(YR_X64_DX11)
	if (auto* overlay = YR::Display::Battle_Hud_Surface()) {
		hud = overlay;
		view.Width = YR::Display::Battlefield_Screen_Width();
		view.Height = YR::Display::Battlefield_Screen_Height();
	}
	Draw_Cinema_Frame(*hud, cinema);
#endif
	const int noteHeight = AresReleaseNote ? Draw_Release_Note(AresReleaseNote, *hud, view) : 0;
#if defined(YR_X64_DX11)
	const bool mainHud = hudPaint.Current();
#else
	constexpr bool mainHud = true;
	YR::Spawn::Replay::ClearBarLayout();
#endif
	if (mainHud && GameActive && ScenarioActive && TacticalActive && TacticalMap) {
		if (YR::Spawn::Replay::bar.visible && YR::Spawn::Replay::Playing())
			Draw_Replay_Bar(*hud, view, YR::Spawn::Replay::bar);
		Draw_Mission_Page(*hud, view);
		Draw_Brief_Panel(*hud, view);
	}
	if (GameActive && ScenarioActive && TacticalActive && TacticalMap && YR::PerfHud::Current() != YR::PerfHud::Mode::Hidden) {
#if defined(YR_X64_DX11)
		YR::PerfHud::Read().Draw(*hud, view, noteHeight);
#else
		const Rect panel = YR::PerfHud::Read().Draw(*hud, view, noteHeight);
		if (panel.Is_Valid()) TacticalMap->Register_Dirty_Area(panel - TacticalRect.TopLeft);
#endif
	}
#endif
#if defined(YR_X64_DX11)
	if (YR::Display::lightingPanel.open && activeWorld && TacticalMap) {
		if (hudPaint.Current()) Draw_Lighting_Panel(view);
	}
	else if (YR::Display::battleHud.mask & (1u << YR::Display::BattleHud::LightingSlot))
		YR::Display::Set_Battle_Hud(nullptr,0,{},YR::Display::BattleHud::LightingSlot);
#endif
	Session.Messages.Draw();

	if (ToolTips != NULL) {
		ToolTips->Draw_Current();
	}
#if defined(YR_X64_DX11)
	GameExtensions::Tips::FinishFrame(ToolTips && ToolTips->IsToolTipShowing());
#endif

	if (Session.EnableMultiplayerDebug) {
		Multiplayer_Debug_Print(false);
	}

	MouseCursor->Draw_Mouse(CompositeSurface);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	overlay_cost.Stop();
	FrameCost::Timer blit_cost(FrameCost::Blit);
#endif
#if defined(YR_X64_DX11)
	if (!capture.world || YR::Display::battleCapture.Complete(capture, CompositeSurface))
#endif
		Blit_Display();
	LogicalSurface = oldpage;
}

// FUNCTION: GAMEMD 0x004F45B0
void GScreenClass::Blit_Display(void)
{
#if !defined(YR_X64_DX11)
	if (Game::bDirect3DIsUseable && DAT_008A0E08 != NULL && DAT_008A0DF8->BeginScene() == 0) {
		if (DAT_008A0E08->FUN_004A33A0(NULL) == 0) {
			if (DAT_008A0E0C == NULL || DAT_008A0E0C->FUN_004A33A0(NULL) == 0) {
				if (DAT_008A0E10 != NULL) {
					if (DAT_008A0E0C != NULL) {
						Triangle3D a;
						Triangle3D b;
						a.Set_Color(0x80, 0x80, 0x80);
						b.Set_Color(0x80, 0x80, 0x80);
						a.Set_Vertex(0, 0.0f, 0.0f, 0.01f, 0.0f, 0.0f);
						a.Set_Vertex(1, 0.0f, 255.0f, 0.01f, 0.0f, 1.0f);
						a.Set_Vertex(2, 255.0f, 255.0f, 0.01f, 1.0f, 1.0f);
						b.Set_Vertex(0, 0.0f, 0.0f, 0.01f, 0.0f, 0.0f);
						b.Set_Vertex(1, 255.0f, 255.0f, 0.01f, 1.0f, 1.0f);
						b.Set_Vertex(2, 255.0f, 0.0f, 0.01f, 1.0f, 0.0f);
						DAT_008A0E10->Add(a);
						DAT_008A0E10->Add(b);
					}
					DAT_008A0E10->Flush(CompositeSurface->Get_DD_Surface());
				}
			}
		}
		DAT_008A0DF8->EndScene();
	}
#endif

	if (!DAT_00A9FA94) {
		Update_Visible_Surface(false, CompositeSurface, NULL);
		DAT_00A9FA94 = false;
	}
}

extern bool TacticalActive;
extern Rect * DAT_00B0FC58;

// FUNCTION: GAMEMD 0x004F4780
void __fastcall Update_Visible_Surface(bool flip_mouse, Surface *surface, Rect *rect)
{
	Rect default_rect;

	if (rect == NULL) {
		default_rect = surface->Get_Rect();
		rect = &default_rect;
	}

	RECT client_rect;

	if (!GetClientRect(MainWindow, &client_rect)) {
		return;
	}

	POINT screen_pt;

	screen_pt.x = client_rect.left;
	screen_pt.y = client_rect.top;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!DSurface::Client_To_Surface(MainWindow, &screen_pt)) {
#else
	if (!ClientToScreen(MainWindow, &screen_pt)) {
#endif
		return;
	}

	Rect dest_rect(screen_pt.x, screen_pt.y, surface->Get_Width(), surface->Get_Height());

	int shake_x = Map.ScreenX;
	int shake_y = Map.ScreenY;
#if defined(YR_X64_DX11)
	// Translating the primary or filling its exposed strips here forces
	// pending sprite commands back onto the CPU. Publish an aligned base
	// and move only the tactical region at the final screen draw.
	const bool was_shaking = YR::Display::Frame_Layout().shake.x || YR::Display::Frame_Layout().shake.y;
	YR::Display::Clear_Battle_Shake();
	if ((shake_x || shake_y) && surface == CompositeSurface && rect == &default_rect
		&& GameActive && ScenarioActive && TacticalActive && !_dialog_count && !Debug_MotionCapture
		&& TacticalMap && TacticalMap->ZoomFactor == 1.0 && VisibleSurface
		&& typeid(*VisibleSurface) == typeid(DSurface)
		&& static_cast<DSurface *>(VisibleSurface)->Uses_Window_Presentation()
		&& YR::Display::Set_Battle_Shake({VisibleSurface->Get_Width(), VisibleSurface->Get_Height()},
			{TacticalRect.X, TacticalRect.Y, TacticalRect.X + TacticalRect.Width, TacticalRect.Y + TacticalRect.Height},
			{shake_x, shake_y})) {
		shake_x = shake_y = 0;
		FrameCost::Add(FrameCost::ShakeFrames);
		YR::Display::Request_Cursor_Present();
	} else if (was_shaking) {
		YR::Display::Request_Cursor_Present(); // Also redraw an unchanged base at rest.
	}
#endif

	if (shake_x == 0 && shake_y == 0) {
	} else {
		if (shake_x > 0) {
			dest_rect.X += shake_x;
			dest_rect.Width -= shake_x;
		} else if (shake_x < 0) {
			dest_rect.Width += shake_x;
		}
		if (shake_y > 0) {
			dest_rect.Y += shake_y;
			dest_rect.Height -= shake_y;
		} else if (shake_y < 0) {
			dest_rect.Height += shake_y;
		}
	}

	if (!Options.IsSidebarOnRight && !Debug_Map) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int sidebar_width = YR::Display::Sidebar_Screen_Width();
#else
		const int sidebar_width = SidebarSurface->Get_Width();
#endif
		dest_rect.X += MAX(MIN(sidebar_width, VisibleRect.Width - dest_rect.Width), 0);
	}

	{
	Rect src_rect = *rect;

	if (TacticalMap && (TacticalMap->ZoomFactor != 1.0)) {
		int zoom_surface_width = surface->Get_Width();
		int zoom_surface_height = surface->Get_Height();

		Rect tmp;
		double zoomed_width = (double)zoom_surface_width / TacticalMap->ZoomFactor;
		tmp.X = (int)(((double)zoom_surface_width - zoomed_width) / 2.0);
		double zoomed_height = (double)zoom_surface_height / TacticalMap->ZoomFactor;
		tmp.Y = (int)(((double)zoom_surface_height - zoomed_height) / 2.0);
		tmp.Width = (int)zoomed_width;
		tmp.Height = (int)zoomed_height;

		src_rect = tmp;

	} else {
		if (src_rect.Width >= dest_rect.Width) {
			src_rect.Width = dest_rect.Width;
		}
		if (src_rect.Height >= dest_rect.Height) {
			src_rect.Height = dest_rect.Height;
		}
	}

	if (shake_y < 0) {
		src_rect.Y -= shake_y;
	}

	if (shake_x < 0) {
		src_rect.X -= shake_x;
	}

	if (TacticalActive) {
#if defined(YR_X64_DX11)
		// An unchanged command bar may exist only in the retained DX11
		// frame. Only copy its rows from the composite when Tab drew them.
		// A tooltip crossing the bar requests that draw during layout.
		bool showing = surface != CompositeSurface && ToolTips != NULL && ToolTips->IsToolTipShowing();
#else
		bool showing = ToolTips != NULL && ToolTips->IsToolTipShowing();
#endif
		if (!Map.unknown_byte_5546 && shake_y == 0 && !showing) {
			dest_rect.Height -= DAT_00B0FC58->Height;
			src_rect.Height -= DAT_00B0FC58->Height;
		}
	}

	if (shake_x != 0) {
		Rect fill_rect(screen_pt.x, screen_pt.y, abs(shake_x), surface->Get_Height() - DAT_00B0FC58->Height);
		fill_rect.X = shake_x < 0 ? dest_rect.X + dest_rect.Width : dest_rect.X - shake_x;

		VisibleSurface->Fill_Rect(VisibleSurface->Get_Rect(), fill_rect, 0);
	}

	if (shake_y != 0) {
		Rect fill_rect(screen_pt.x, 0, surface->Get_Width(), abs(shake_y));
		fill_rect.Y = shake_y < 0 ? dest_rect.Y + dest_rect.Height : dest_rect.Y - shake_y;

		VisibleSurface->Fill_Rect(VisibleSurface->Get_Rect(), fill_rect, 0);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Keep flip_mouse intact for DX11 menu and game-start presentation decisions.
	auto *const blit_cursor = flip_mouse && Needs_Cursor_Blit(MouseCursor, surface) ? MouseCursor : nullptr;
	if (blit_cursor) {
#else
	if (flip_mouse && MouseCursor != NULL) {
#endif
		MouseCursor->Draw_Mouse(surface, false);
	}

#if defined(YR_X64_DX11)
	if (dest_rect.Width == src_rect.Width && dest_rect.Height == src_rect.Height) {
		// Movie_Update_Visible_Surface can switch to AlternateSurface. The
		// primary still holds the previous pixels, whichever source drew them.
		const bool backdrop = !ScenarioActive && !TacticalActive
			&& (surface == HiddenSurface || (surface == AlternateSurface && !flip_mouse && rect == &default_rect));
		// Title_Screen_Restore replaces the last battlefield. Decide before
		// SpriteCopyScope requests the old destination for an ordinary blit.
		if (backdrop && !flip_mouse && surface == HiddenSurface && dest_rect == src_rect
			&& !Session.FUN_0069BBE0()
			&& YR::Display::Try_Replace_Menu_Backdrop(*VisibleSurface, *surface, dest_rect)) return;
		FrameCost::Timer setup(FrameCost::BlitSetup, surface == CompositeSurface);
		YR::Display::SpriteCopyScope copy(VisibleSurface, dest_rect, surface, src_rect);
		setup.Stop();
		// Select_Game copies HiddenSurface again before Session.Resume,
		// sometimes stopping above the command bar.
		const bool starting = surface == HiddenSurface && ScenarioActive && TacticalActive
			&& !::Frame && flip_mouse && rect == &default_rect;
		if ((backdrop || starting) && !Session.FUN_0069BBE0()
			&& surface != VisibleSurface && dest_rect == src_rect && !dest_rect.X && !dest_rect.Y
			&& dest_rect.Width == surface->Get_Width() && dest_rect.Height > 0
			&& dest_rect.Height <= surface->Get_Height() && surface->Get_Rect() == VisibleSurface->Get_Rect()
			&& !surface->Is_Locked() && !VisibleSurface->Is_Locked()
			&& typeid(*surface) == typeid(DSurface) && !surface->Is_Direct_Draw()
			&& typeid(*VisibleSurface) == typeid(DSurface)
			&& static_cast<DSurface *>(VisibleSurface)->Uses_Window_Presentation()) {
			// SpriteCopyScope already guards both surfaces. Prep_For_Blit
			// takes the only pixel locks, released before notification.
			const auto damage = YR::Display::Copy_Menu_Base(*static_cast<DSurface *>(VisibleSurface),
				*surface, dest_rect, src_rect);
			YR::Display::Request_Menu_Present(damage);
			if (damage.edges != UINT64_MAX) copy.Commit();
		} else {
			FrameCost::Timer transfer(FrameCost::BlitCopy, surface == CompositeSurface);
			bool copied = copy.Copy_Visible_Base();
			if (!copied) {
				transfer.Next(FrameCost::BlitFallback);
				if (surface == CompositeSurface) FrameCost::Add(FrameCost::VisibleFallbacks);
				copied = VisibleSurface->Blit_From(dest_rect, *surface, src_rect, false, _dialog_count == 0);
			}
			if (copied) {
				transfer.Next(FrameCost::BlitPublish);
				copy.Commit();
				if (surface == CompositeSurface && rect == &default_rect)
					YR::Display::battleCapture.Copied(surface, VisibleSurface);
			}
		}
	} else
#endif
	{
#if defined(YR_X64_DX11)
		if (VisibleSurface->Blit_From(dest_rect, *surface, src_rect, false, _dialog_count == 0) &&
			surface == CompositeSurface && rect == &default_rect)
			YR::Display::battleCapture.Copied(surface, VisibleSurface);
#else
		VisibleSurface->Blit_From(dest_rect, *surface, src_rect, false, _dialog_count == 0);
#endif
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (blit_cursor && blit_cursor == MouseCursor) {
#else
	if (flip_mouse && MouseCursor != NULL) {
#endif
		Sleep(50);
		MouseCursor->Erase_Mouse(surface, false);
	}
	}
}


// FUNCTION: GAMEMD 0x004F4BB0
void GScreenClass::AI(KeyNumType &, Point2D const &)
{
	if (!(::Frame & 1)) {
		if (ScreenX < 0) {
			ScreenX = -1 - ScreenX;
		} else if (ScreenX > 0) {
			ScreenX = 1 - ScreenX;
		}
		if (ScreenY < 0) {
			ScreenY = -1 - ScreenY;
		} else if (ScreenY > 0) {
			ScreenY = 1 - ScreenY;
		}
	}
}

// FUNCTION: GAMEMD 0x004F4C00
// GScreenClass::~GScreenClass
