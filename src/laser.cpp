// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/battle_scene.h"
#endif
#include "geometry.h"
#include "laser.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static int BeamDepth(const LaserDrawClass& beam)
{
	if (!GameExtensions::Battle::Enabled(YR_B_BEAM)) return beam.ZAdjust;
	return GameExtensions::Battle::Scene(YR_B_BEAM,0,-1,-1,
		{beam.Start.X,beam.Start.Y,beam.Start.Z},{beam.Fetch_Stage()},beam.ZAdjust,-4096,4096);
}
#endif
#include "_map.h"
#include "_rect.h"
#include "_surface.h"
#include "_tactica.h"
#include "ccrand.h"
#include "coord.h"
#include "dsurface.h"
#include "globals.h"
#include "goptions.h"
#include "inline.h"
#include "mouse.h"
#include "rgb.h"
#include "scenario.h"
#include "tactical.h"
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <string.h>
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "display/bloom_settings.h"
#include "display/local_lights.h"
#include "game/gpu_sprite_batch.h"
#include <algorithm>
#include "cell.h"
#include "game/extensions/weapon_visual.h"
#include "game/extensions/aurora_arc.h"
#include "game/extensions/rules_session.h"
#include <cmath>

namespace {
#if defined(YR_X64_DX11)
void LightBeam(const LaserDrawClass& beam, Point2D a, Point2D b, float strength)
{
	auto& lights = YR::Display::localLights;
	if (!lights.intensity || strength <= 0 || Map.Is_Shrouded(beam.Start) || Map.Is_Shrouded(beam.End) ||
		Map[beam.Start].IsFogged || Map[beam.End].IsFogged) return;
	const auto& rgb = beam.InnerColor;
	const unsigned tint = (unsigned(rgb.Get_Red()) << 16) | (unsigned(rgb.Get_Green()) << 8) | rgb.Get_Blue();
	lights.Add({a.X + TacticalRect.X, a.Y + TacticalRect.Y, TacticalMap->Z_Lepton_To_Pixel(beam.Start.Z),
		b.X + TacticalRect.X, b.Y + TacticalRect.Y, TacticalMap->Z_Lepton_To_Pixel(beam.End.Z),
		beam.IsSupported ? 48 : 32, tint, strength * (beam.IsSupported ? 1.4f : 0.95f)});
}

void DrawStraight(const LaserDrawClass& beam)
{
	if (!LogicalSurface || !TacticalMap || beam.Duration <= 0 || beam.BlinkState) return;
	Point2D a,b;
	TacticalMap->Coord_To_Pixel(beam.Start,a);
	TacticalMap->Coord_To_Pixel(beam.End,b);
	const int za = beam.ZAdjust - TacticalMap->Z_Lepton_To_Pixel(beam.Start.Z) - 2;
	const int zb = -TacticalMap->Z_Lepton_To_Pixel(beam.End.Z) - 2;
	const float intensity = beam.Fades ? beam.EndIntensity + (beam.StartIntensity - beam.EndIntensity) *
		(beam.Duration - beam.Fetch_Stage()) / beam.Duration : 1.f;
	const auto& rgb = beam.InnerColor;
	const auto channel = [&](int value) { return unsigned(beam.IsSupported ? (std::min)(255, 2*value) : value); };
	const unsigned inner = (channel(rgb.Get_Red()) << 16) | (channel(rgb.Get_Green()) << 8) | channel(rgb.Get_Blue());
	const auto& rim = beam.OuterColor;
	unsigned outer = 0;
	if (rim.Get_Red() || rim.Get_Green() || rim.Get_Blue()) {
		const auto vary = [&](int value, int spread) {
			return unsigned(std::clamp(value + (beam.IsHouseColor ? 0 : Sim_Random_Pick(-spread,spread)), 0, 255));
		};
		const unsigned red = vary(rim.Get_Red(), beam.OuterSpread.Get_Red());
		const unsigned green = vary(rim.Get_Green(), beam.OuterSpread.Get_Green());
		const unsigned blue = vary(rim.Get_Blue(), beam.OuterSpread.Get_Blue());
		outer = (red << 16) | (green << 8) | blue;
	}
	if (inner) LightBeam(beam, a, b, intensity);
	YR::Display::Draw_Laser(*LogicalSurface, TacticalRect, a, b, za, zb, beam.Thickness, inner, outer, intensity);
}
#endif
// Use the same continuous 30-degree projection as Tactical before its final
// integer rounding. The inverse is needed to query the actual sloping floor.
void DrawArc(const LaserDrawClass& beam,GameExtensions::Beams::Aurora::State& arc)
{
	using namespace GameExtensions::Beams::Aurora;
	if (beam.Duration<=0 || !LogicalSurface || !TacticalMap || !GameExtensions::RulesActive()) return;
	static const Scale scale{.5*ISO_TILE_PIXEL_W/CELL_LEPTON_W,.5*ISO_TILE_PIXEL_H/CELL_LEPTON_H,
		fastmath::sin(RAD_60)*(ISO_TILE_SIZE/CELL_LEPTON_DIAG)};
	const auto floor=[](int x,int y) {
		const Coord p(x,y,0);
		// A wide ribbon can cross the map edge. Avoid mutating InvalidCell.
		return x>=0 && y>=0 && Map.Is_Valid(p.As_Cell()) ? Map.Get_Height_GL(p) : 0;
	};
	const auto project=[](Vertex& v) {
		const auto& p=v.world;
		const auto pixel=TacticalMap->Coord_To_Pixel_Absolute(Coord(p.X,p.Y,p.Z));
		v.x=pixel.X;
		v.y=pixel.Y;
		v.depth=-Tactical::Z_Lepton_To_Pixel(p.Z)-2;
	};
	const bool fogged=Scen && Scen->Special.IsFogOfWar;
	const auto fog=[fogged](Point p) {
		return fogged && Map.Is_Fogged(Coord(p.X,p.Y,p.Z));
	};
	const auto submit=[](int x,int y,int ex,int ey,int za,int zb,int width,unsigned rgb,float strength) {
		const Point2D a(x,y),b(ex,ey);
#if defined(YR_X64_DX11)
		// The source creates single-color lasers with black outer color.
		// Keep bloom, depth, shroud, RGB888 and CPU replay in one path.
		YR::Display::Draw_Laser(*LogicalSurface,TacticalRect,a,b,za,zb,width,rgb,0,strength);
#else
		RGBClass color((rgb>>16)&255,(rgb>>8)&255,rgb&255);
		const bool horizontal=std::abs(ex-x)>=std::abs(ey-y);
		for (int offset=1-width;offset<width;++offset) {
			const auto delta=horizontal ? Point2D(0,offset) : Point2D(offset,0);
			const float u=1.f-float(std::abs(offset))/width;
			LogicalSurface->Draw_Depth_Antialiased_Line(TacticalRect,a+delta,b+delta,
				color,za,zb,false,true,true,true,strength*u*(.375f+u*(.3125f+.3125f*u)));
		}
#endif
	};
	const int adjust=BeamDepth(beam);
	VisitStrokes(arc.settings,beam.Fetch_Stage(),[&](Stroke stroke) {
		if (!arc.Prepare()) return;
		const auto* path=arc.Shape(stroke,{beam.Start.X,beam.Start.Y,beam.Start.Z},
			{beam.End.X,beam.End.Y,beam.End.Z},scale,floor,project);
		arc.Draw(path,stroke,TacticalMap->TacPixelX,TacticalMap->TacPixelY,
			TacticalRect.Width,TacticalRect.Height,adjust,fog,submit);
	});
}
}
#endif

// SYNTHETIC: GAMEMD 0x0054FBB0 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x0054FBE0 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x0054FC00 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x0054FC20 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x0054FC40 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x0054FC60 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x0054FC80 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x0054FCC0 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x0054FCF0 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x0054FD20 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x0054FD50 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x0054FD60 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x0054FD80 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x0054FDA0 SYMBOL
// _$E42

DynamicVectorClass<LaserDrawClass *> LaserDrawClass::LaserDraws;

// SYNTHETIC: GAMEMD 0x0054FDC0 SYMBOL
// _$E112
// SYNTHETIC: GAMEMD 0x0054FE00 SYMBOL
// _$E109

// FUNCTION: GAMEMD 0x0054FE60
LaserDrawClass::LaserDrawClass(Coord start, Coord end, int zadjust, bool unknown, RGBClass inner_color, RGBClass outer_color, RGBClass outer_spread, int duration, bool blinks, bool fades, float start_intensity, float end_intensity) :
	StageClass(),
	Thickness(1),
	IsHouseColor(false),
	IsSupported(false),
	Start(start),
	End(end),
	ZAdjust(zadjust),
	UnusedBool1(unknown),
	InnerColor(),
	OuterColor(),
	OuterSpread(),
	Duration(duration),
	Blinks(blinks),
	BlinkState(false),
	Fades(fades),
	StartIntensity(start_intensity),
	EndIntensity(end_intensity)
{
	Set_Stage(0);
	Set_Rate(1);

	InnerColor = inner_color;
	OuterColor = outer_color;
	OuterSpread = outer_spread;

	LaserDraws.Add(this);
}

// FUNCTION: GAMEMD 0x0054FFB0
LaserDrawClass::~LaserDrawClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Beams::Retire(this);
#endif
	LaserDraws.Delete(this);
}

// FUNCTION: GAMEMD 0x00550000
void LaserDrawClass::All_Clear(void)
{
	while (LaserDraws.Count()) {
		delete LaserDraws[0];
	}
}

// FUNCTION: GAMEMD 0x00550080
void LaserDrawClass::AI(void)
{
	Graphic_Logic();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Beams::Update(this);
#endif
	if (Blinks) {
		BlinkState = BlinkState == false;
	}

	if (Fetch_Stage() >= Duration) {
		delete this;
	}
}

// FUNCTION: GAMEMD 0x00550150
void LaserDrawClass::Update_All(void)
{
	for (int i = LaserDraws.Count() - 1; i >= 0; i--) {
		LaserDraws[i]->AI();
	}
}

// FUNCTION: GAMEMD 0x00550240
void LaserDrawClass::Draw_All(void)
{
	for (int i = LaserDraws.Count() - 1; i >= 0; i--) {
		LaserDraws[i]->Draw_It();
	}
}

// FUNCTION: GAMEMD 0x00550260
void LaserDrawClass::Draw_It(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Display::BloomEmissionScope emission(YR::Display::bloomSettings.laser);
	if (auto* arc=GameExtensions::Beams::Arc(this)) return DrawArc(*this,*arc);
	if (Map.Is_Fogged(Start) && Map.Is_Fogged(End)) return;
#endif
#if defined(YR_X64_DX11)
	DrawStraight(*this);
#else
	if (Duration > 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExtensions::Battle::Scene(YR_B_LASER_COLOR,0,-1,-1,
			{Start.X,Start.Y,Start.Z},{Fetch_Stage(),0,0,0,Thickness},IsHouseColor,0,1)) {
#else
		if (IsHouseColor) {
#endif
			FUN_005509F0();
			return;
		}

		static Point2D _glow_offsets[16] = {
			Point2D(0, -1),
			Point2D(1, 0),
			Point2D(0, -1),
			Point2D(0, 1),
			Point2D(1, 0),
			Point2D(0, 1),
			Point2D(-1, 0),
			Point2D(1, 0),
			Point2D(-1, 0),
			Point2D(0, 1),
			Point2D(0, -1),
			Point2D(1, 0),
			Point2D(0, -1),
			Point2D(-1, 0),
			Point2D(-1, 0),
			Point2D(1, 0)
		};

		if (!BlinkState) {
			FacingType facing = Direction(Start, End).As_Facing();

			Point2D start_pixel;
			TacticalMap->Coord_To_Pixel(Start, start_pixel);
			Point2D end_pixel;
			TacticalMap->Coord_To_Pixel(End, end_pixel);

			int start_z =
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				BeamDepth(*this)
#else
				ZAdjust
#endif
				- TacticalMap->Z_Lepton_To_Pixel(Start.Z) - 2;
			int end_z = -TacticalMap->Z_Lepton_To_Pixel(End.Z) - 2;

			RGBClass outer_color;
			int outer_hicolor = 0;
			bool has_outer_glow = true;

			if (OuterColor.Get_Red() == 0 && OuterColor.Get_Green() == 0 && OuterColor.Get_Blue() == 0) {
				has_outer_glow = false;
			} else {
				int red = Sim_Random_Pick(-OuterSpread.Get_Red(), OuterSpread.Get_Red());
				int green = Sim_Random_Pick(-OuterSpread.Get_Green(), OuterSpread.Get_Green());
				int blue = Sim_Random_Pick(-OuterSpread.Get_Blue(), OuterSpread.Get_Blue());

				red += OuterColor.Get_Red();
				red = MAX(0, red);
				red = MIN(255, red);

				green += OuterColor.Get_Green();
				green = MAX(0, green);
				green = MIN(255, green);

				blue += OuterColor.Get_Blue();
				blue = MAX(0, blue);
				blue = MIN(255, blue);

				outer_hicolor = DSurface::Build_Hicolor_Pixel(red, green, blue);
				outer_color.Set_Red(red);
				outer_color.Set_Green(green);
				outer_color.Set_Blue(blue);
			}

			float current_intensity = 1.0;

			bool has_r = InnerColor.Get_Red() > 0;
			bool has_g = InnerColor.Get_Green() > 0;
			bool has_b = InnerColor.Get_Blue() > 0;

			if (Fades) {
				current_intensity = (StartIntensity - EndIntensity) * (Duration - Fetch_Stage()) / Duration + EndIntensity;
			}

			if (Options.DetailLevel != 0) {
				if (Blinks) {
					LogicalSurface->Draw_Depth_Antialiased_Line(TacticalRect, start_pixel, end_pixel, InnerColor, start_z, end_z, false, true, true, true, current_intensity);
					if (has_outer_glow) {
						LogicalSurface->Draw_Depth_Antialiased_Line(TacticalRect, _glow_offsets[2 * facing] + start_pixel, _glow_offsets[2 * facing] + end_pixel, outer_color, start_z, end_z, false, true, true, true, 1.0f);
						LogicalSurface->Draw_Depth_Antialiased_Line(TacticalRect, start_pixel + _glow_offsets[2 * facing + 1], _glow_offsets[2 * facing + 1] + end_pixel, outer_color, start_z, end_z, false, true, true, true, 1.0f);
					}
				} else if (has_outer_glow) {
					LogicalSurface->DrawRGBMultiplyingLine(TacticalRect, _glow_offsets[2 * facing] + start_pixel, _glow_offsets[2 * facing] + end_pixel, outer_color, current_intensity, start_z, end_z);
					LogicalSurface->DrawRGBMultiplyingLine(TacticalRect, _glow_offsets[2 * facing + 1] + start_pixel, _glow_offsets[2 * facing + 1] + end_pixel, outer_color, current_intensity, start_z, end_z);
					LogicalSurface->DrawRGBMultiplyingLine(TacticalRect, start_pixel, end_pixel, InnerColor, current_intensity, start_z, end_z);
				} else {
					LogicalSurface->Draw_Depth_Antialiased_Line(TacticalRect, start_pixel, end_pixel, InnerColor, start_z, end_z, false, has_r, has_g, has_b, current_intensity);
				}
			} else {
				LogicalSurface->Draw_Depth_Shaded_Line(TacticalRect, start_pixel, end_pixel,
					DSurface::Build_Hicolor_Pixel(InnerColor.Get_Red(), InnerColor.Get_Green(), InnerColor.Get_Blue()),
					start_z, end_z, false);

				if (has_outer_glow) {
					LogicalSurface->Draw_Depth_Shaded_Line(TacticalRect, _glow_offsets[2 * facing] + start_pixel, _glow_offsets[2 * facing] + end_pixel, outer_hicolor, start_z, end_z);
					LogicalSurface->Draw_Depth_Shaded_Line(TacticalRect, start_pixel + _glow_offsets[2 * facing + 1], _glow_offsets[2 * facing + 1] + end_pixel, outer_hicolor, start_z, end_z);
				}
			}
		}
	}
#endif
}

// SYNTHETIC: GAMEMD 0x005509E0 SYMBOL
// _$E115

#include <d3d.h>
#include "zbuffer.h"

namespace FPSCounter { extern unsigned CurrentFrameRate; }
namespace Detail { unsigned GetMinFrameRate(void); }
namespace Game { extern bool bDirect3DIsUseable; }

#include "texture3d.h"

extern Texture3DCache * DAT_008A0E10;

// FUNCTION: GAMEMD 0x005509F0
void LaserDrawClass::FUN_005509F0(void)
{
	static Point2D _offsets[16] = {
		Point2D(-1, -1),
		Point2D(1, 1),
		Point2D(0, -1),
		Point2D(0, 1),
		Point2D(-1, 1),
		Point2D(1, -1),
		Point2D(-1, 0),
		Point2D(1, 0),
		Point2D(-1, -1),
		Point2D(1, 1),
		Point2D(0, -1),
		Point2D(0, 1),
		Point2D(-1, 1),
		Point2D(1, -1),
		Point2D(-1, 0),
		Point2D(1, 0)
	};

	DirType dir = Direction(Start, End);
	FacingType facing = dir.As_Facing();

	Point2D start_pixel;
	TacticalMap->Coord_To_Pixel(Start, start_pixel);
	Point2D end_pixel;
	TacticalMap->Coord_To_Pixel(End, end_pixel);

	int start_z =
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				BeamDepth(*this)
#else
				ZAdjust
#endif
				- TacticalMap->Z_Lepton_To_Pixel(Start.Z) - 2;
	int end_z = -TacticalMap->Z_Lepton_To_Pixel(End.Z) - 2;

	bool high_detail = FPSCounter::CurrentFrameRate >= Detail::GetMinFrameRate() && Options.DetailLevel != 0;

	float current_intensity = 1.0;
	if (Fades) {
		current_intensity = (StartIntensity - EndIntensity) * (Duration - Fetch_Stage()) / Duration + EndIntensity;
	}
	int ratio = current_intensity * 255.0f;
#if defined(YR_X64_DX11)
	if (Thickness > 0) LightBeam(*this, start_pixel, end_pixel, current_intensity);
#endif

	RGBClass adjusted;
	RGBClass white(255, 255, 255);
	NoInitClass noinit;
	RGBClass bright(noinit);
	RGBClass color(noinit);

	if (IsSupported) {
		unsigned red = InnerColor.Get_Red() * 2;
		unsigned green = InnerColor.Get_Green() * 2;
		unsigned blue = InnerColor.Get_Blue() * 2;
		bright.RGBClass::RGBClass(MIN(255, red), MIN(255, green), MIN(255, blue));
		color = bright;
	} else {
		bright = InnerColor;
		color.Set_Red(InnerColor.Get_Red() >> 1);
		color.Set_Green(InnerColor.Get_Green() >> 1);
		color.Set_Blue(InnerColor.Get_Blue() >> 1);
	}

	Point2D start1 = start_pixel;
	Point2D start0 = start_pixel;
	Point2D end1 = end_pixel;
	Point2D end0 = end_pixel;

	for (int i = 1; i <= Thickness; i++) {
		if (facing & 1) {
			start0.X += _offsets[facing * 2].X;
			start0.Y += _offsets[facing * 2].Y;
			start1.X += _offsets[facing * 2 + 1].X;
			start1.Y += _offsets[facing * 2 + 1].Y;
			end0.X += _offsets[facing * 2].X;
			end0.Y += _offsets[facing * 2].Y;
			end1.X += _offsets[facing * 2 + 1].X;
			end1.Y += _offsets[facing * 2 + 1].Y;
		} else if (i & 1) {
			start0.X += _offsets[facing * 2].X;
			start1.Y += _offsets[facing * 2 + 1].Y;
			end0.X += _offsets[facing * 2].X;
			end1.Y += _offsets[facing * 2 + 1].Y;
		} else {
			start0.Y += _offsets[facing * 2].Y;
			start1.X += _offsets[facing * 2 + 1].X;
			end0.Y += _offsets[facing * 2].Y;
			end1.X += _offsets[facing * 2 + 1].X;
		}

		if (!Game::bDirect3DIsUseable) {
			if (high_detail) {
				LogicalSurface->DrawRGBMultiplyingLine(TacticalRect, start0, end0, color, current_intensity, start_z, end_z);
				LogicalSurface->DrawRGBMultiplyingLine(TacticalRect, start1, end1, color, current_intensity, start_z, end_z);
			} else {
				adjusted = color;
				adjusted.Adjust(ratio, white);
				int pixel = DSurface::Build_Hicolor_Pixel(adjusted);
				LogicalSurface->Draw_Depth_Shaded_Line(TacticalRect, start0, end0, pixel, start_z, end_z);
				LogicalSurface->Draw_Depth_Shaded_Line(TacticalRect, start1, end1, pixel, start_z, end_z);
			}

			if (IsSupported && i == 1) {
				color = InnerColor;
			} else {
				unsigned red = (unsigned)color.Get_Red() >> 1;
				unsigned green = (unsigned)color.Get_Green() >> 1;
				unsigned blue = (unsigned)color.Get_Blue() >> 1;
				unsigned limit = high_detail ? 8 : 64;
				if (red < limit && green < limit && blue < limit) break;
				color.Set_Red(red);
				color.Set_Green(green);
				color.Set_Blue(blue);
			}
		}
	}

	if (Game::bDirect3DIsUseable && DAT_008A0E10 != NULL && DepthBuffer != NULL) {
		float start_depth = (((unsigned)(unsigned short)(DepthBuffer->Get_Scroll() + DepthBuffer->Bounds.Y - start_pixel.Y - TacticalRect.Y) + start_z) & 0xFFFF);
		float start_zf = start_depth / 65535.0f;
		float end_depth = (((unsigned)(unsigned short)(DepthBuffer->Get_Scroll() + DepthBuffer->Bounds.Y - end_pixel.Y - TacticalRect.Y) + end_z) & 0xFFFF);
		float end_zf = end_depth / 65535.0f;

		int red = bright.Get_Red() * ratio >> 8;
		int green = bright.Get_Green() * ratio >> 8;
		int blue = bright.Get_Blue() * ratio >> 8;

		Triangle3D tri[2];
		tri[0].Set_Color(red, green, blue);
		tri[1].Set_Color(red, green, blue);
		tri[0].Set_Vertex(0, start0.X, start0.Y, start_zf, 0.0f, 0.0f);
		tri[0].Set_Vertex(1, start1.X, start1.Y, start_zf, 0.0f, 1.0f);
		tri[0].Set_Vertex(2, end0.X, end0.Y, end_zf, 1.0f, 0.0f);
		tri[1].Set_Vertex(0, start1.X, start1.Y, start_zf, 0.0f, 1.0f);
		tri[1].Set_Vertex(1, end1.X, end1.Y, end_zf, 1.0f, 1.0f);
		tri[1].Set_Vertex(2, end0.X, end0.Y, end_zf, 1.0f, 0.0f);
		DAT_008A0E10->Add(tri[0]);
		DAT_008A0E10->Add(tri[1]);
	} else if (high_detail) {
		LogicalSurface->DrawRGBMultiplyingLine(TacticalRect, start_pixel, end_pixel, bright, current_intensity, start_z, end_z);
	} else {
		adjusted = bright;
		adjusted.Adjust(ratio, white);
		LogicalSurface->Draw_Depth_Shaded_Line(TacticalRect, start_pixel, end_pixel, DSurface::Build_Hicolor_Pixel(adjusted), start_z, end_z, false);
	}
}

// SYNTHETIC: GAMEMD 0x005512C0 SYMBOL
// _$E117

// TEMPLATE: GAMEMD 0x005512D0
// ?Clear@?$DynamicVectorClass@PAVLaserDrawClass@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x00551300
// ?ID@?$DynamicVectorClass@PAVLaserDrawClass@@@@UAEHPBQAVLaserDrawClass@@@Z
// TEMPLATE: GAMEMD 0x00551320
// ?GetItem@?$VectorClass@PAVLaserDrawClass@@@@UBEPAVLaserDrawClass@@H@Z
// TEMPLATE: GAMEMD 0x00551330
// ??8?$VectorClass@PAVLaserDrawClass@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x00551370
// ?Resize@?$VectorClass@PAVLaserDrawClass@@@@UAE_NHPBQAVLaserDrawClass@@@Z

// TEMPLATE: GAMEMD 0x00551420
// ?Clear@?$VectorClass@PAVLaserDrawClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x00551450
// ?ID@?$VectorClass@PAVLaserDrawClass@@@@UAEHABQAVLaserDrawClass@@@Z
// TEMPLATE: GAMEMD 0x00551490
// ?ID@?$VectorClass@PAVLaserDrawClass@@@@UAEHPBQAVLaserDrawClass@@@Z
// TEMPLATE: GAMEMD 0x005514B0
// ?Resize@?$DynamicVectorClass@PAVLaserDrawClass@@@@UAE_NHPBQAVLaserDrawClass@@@Z
// TEMPLATE: GAMEMD 0x00551560
// ?ID@?$DynamicVectorClass@PAVLaserDrawClass@@@@UAEHABQAVLaserDrawClass@@@Z
// SYNTHETIC: GAMEMD 0x00551590
// ??_G?$VectorClass@PAVLaserDrawClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x005515E0
// ??_G?$DynamicVectorClass@PAVLaserDrawClass@@@@UAEPAXI@Z
