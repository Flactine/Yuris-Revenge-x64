// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"

#include "draw.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/battle_visuals.h"
#endif

#include "blit.h"
#include "bsurface.h"
#include "convert.h"
#include "msanim.h"
#include "shapeset.h"
#if defined(YR_X64_DX11)
#include "game/gpu_panel.h"
#include "game/seasonal_art.h"
#include "game/gpu_shroud.h"
#include "game/view_cull.h"
#include "display/bloom_settings.h"
#endif

#include "zgrad.hh"

#include <math.h>


// SYNTHETIC: GAMEMD 0x004AED50 SYMBOL
// _$E2

// FUNCTION: GAMEMD 0x004AED70
void Draw_Shape(Surface & surface, ConvertClass & convert, ShapeSet const * shapefile, int shapenum, Point2D const & point, Rect const & window, ShapeFlags_Type flags, unsigned char const * remap, int height_offset, ZGradientType zgrad, int intensity, unsigned short tint_color, ShapeSet const * z_shapefile, int z_shapenum, Point2D z_off)
{
	SHPStruct * shp = (SHPStruct *)shapefile;
	if (shp == NULL) return;
	if (shp->Flags == -1) {
		SHPReference * ref = (SHPReference *)shp;
		if (!ref->Loaded) ref->Load();
		shp = ref->Data;
	}
	if (shp == NULL) return;

	Rect surfrect = surface.Get_Rect();
	Rect bounds = window;
	bounds = Intersect(window, surfrect);
	if (bounds.Width <= 0 || bounds.Height <= 0) return;

	convert.Set_Remap(remap);
#if defined(YR_X64_DX11)
	if (YR::Display::SidebarPanelScope::current && !remap && !z_shapefile && !tint_color &&
		YR::Display::Try_Queue_Panel_Art(surface, convert, shapefile, shapenum, point, window, flags)) return;
	YR::Display::BloomPaletteScope palette(YR::Display::bloomEmission > 0 ? convert.Get_Bloom_Table() : nullptr);
#endif
	int x = point.X;
	int y = point.Y;
	Rect rect = shp->GetFrameBounds(shapenum);
#if defined(YR_X64_DX11)
	std::shared_ptr<const YR::Display::SeasonalFrame> seasonal;
	if (YR::Display::SeasonalScope::current && !(flags & SHAPE_DARKEN) &&
		!GameExtensions::Battle::ScaleScope::active(shapefile)) {
		seasonal = YR::Display::SeasonalScope::current->Select(shapefile, *shp, shapenum);
		if (seasonal) {
			if (seasonal->rle.empty()) return;
			rect = Rect(seasonal->left, seasonal->top, seasonal->width, seasonal->height);
		}
	}
#endif
	int width = shp->Get_Width();
	int height = shp->Get_Height();
	if (flags & SHAPE_CENTER) {
		x -= width / 2;
		y -= height / 2;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// AE unit scaling alone opts into geometry before viewport/shroud culling.
	// Other existing ScaleScope callers keep their established placement.
	const bool activeScale=!z_shapefile && GameExtensions::Battle::ScaleScope::active(shapefile);
	const bool accurateScale=activeScale && GameExtensions::Battle::ScaleScope::accurate(shapefile);
	const int nativeWidth=width,nativeHeight=height;
#endif

#if defined(YR_X64_DX11)
	// The actual frame can be much smaller than its centered SHP canvas.
	// Clip before GetPixels and before allocating an optional Z surface.
	auto cullRect=rect;
	int cullX=x,cullY=y;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (accurateScale) {
		int cullWidth=width,cullHeight=height;
		if (GameExtensions::Battle::ScaleScope::geometry(cullRect,cullWidth,cullHeight) && (flags&SHAPE_CENTER)) {
			cullX+=width/2-cullWidth/2;cullY+=height/2-cullHeight/2;
		}
	}
#endif
	const int left=cullX+cullRect.X,top=cullY+cullRect.Y;
	if (!YR::Display::FrameInView(left,top,cullRect.Width,cullRect.Height,bounds.Width,bounds.Height)) return;
	if (YR::Display::ShroudCullScope::sprite && (flags & SHAPE_ALPHA) &&
		!(flags & (SHAPE_DARKEN | SHAPE_ZWRITE | SHAPE_PREDATOR)) && !tint_color && !z_shapefile &&
		YR::Display::Fully_Shrouded(Intersect(bounds,Rect(bounds.X+left,bounds.Y+top,cullRect.Width,cullRect.Height)))) return;
#endif
	void const * buffer =
#if defined(YR_X64_DX11)
		seasonal ? seasonal->rle.data() :
#endif
		shp->GetPixels(shapenum);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (activeScale)
		GameExtensions::Battle::ScaleScope::sample(shp->HasCompression(shapenum),buffer,rect,width,height);
	if (accurateScale && (flags&SHAPE_CENTER)) {
		// sample can fail safely and retain native dimensions. Correct from
		// those actually used rather than assuming the preflight succeeded.
		x+=nativeWidth/2-width/2;y+=nativeHeight/2-height/2;
	}
#endif
	BSurface const shape(rect.Width, rect.Height, 1, (void *)buffer);

	Point2D zpoint = z_off;
	BSurface * z_shape;
	SHPStruct * zshp = (SHPStruct *)z_shapefile;
	Rect z_rect;

	if (zshp != NULL) {
		z_rect = zshp->GetFrameBounds(z_shapenum);
#if defined(YR_X64_DX11)
		// RLE_Blit reads signed depth bytes even on the CPU fallback. Intersecting
		// a frame doesn't advance a negative lock origin. Keep a legal spill into
		// the preceding row, but never form a pointer outside the depth plane.
		const auto start = zpoint - (Point2D(width, height) / 2 - rect.Top_Left()) + z_rect.Top_Left();
		const auto first = static_cast<long long>(start.Y) * z_rect.Width + start.X;
		// The right and bottom are clipped below. An invalid first byte,
		// unlike a partially clipped last row, cannot be fixed by that crop.
		if (!z_rect.Is_Valid() || first < 0 || start.X >= z_rect.Width || start.Y >= z_rect.Height)
			zshp = nullptr;
#endif
	}
	if (zshp != NULL) {
		z_shape = new BSurface(z_rect.Width, z_rect.Height, 1, zshp->GetPixels(z_shapenum));
	} else {
		z_shape = NULL;
		z_rect = RECT_NONE;
	}

	if (zshp != NULL) {
		zpoint -= ((Point2D(width, height) / 2) - Point2D(rect.X, rect.Y));
	}

	x += rect.X;
	y += rect.Y;
	rect.X = 0;
	rect.Y = 0;

	if (zshp != NULL) {
		zpoint += z_rect.Top_Left();
		Rect zr(-zpoint.X, -zpoint.Y, z_rect.Width, z_rect.Height);
		rect = Intersect(rect, zr);
		if (rect.Width <= 0 || rect.Height <= 0) goto done;
	}

	if (remap != NULL) {
		flags = ShapeFlags_Type(flags | SHAPE_REMAP);
	}

	if (
#if defined(YR_X64_DX11)
		seasonal ||
#endif
		shp->HasCompression(shapenum)) {
		RLEBlitter const * blitter = convert.RLEBlitter_From_Flags(flags);
		if (blitter != NULL) {
			RLE_Blit(surface, bounds, Rect(x, y, rect.Width, rect.Height), shape, rect, rect, *blitter, height_offset, zgrad, intensity, 0, z_shape, zpoint, tint_color);
		}
	} else {
		Blitter const * blitter = convert.Blitter_From_Flags(flags);
		if (blitter != NULL) {
			Bit_Blit(surface, bounds, Rect(x, y, rect.Width, rect.Height), shape, shape.Get_Rect(), rect, *blitter, height_offset, zgrad, intensity, tint_color, 0);
		}
	}

done:
	if (z_shape != NULL) {
		delete z_shape;
	}
}

// FUNCTION: GAMEMD 0x004AF2A0
void Blit_Block(Surface & surface, ConvertClass & convert, Surface const & source, Rect const & sourcerect, Point2D const & point, Rect const & clipwindow, unsigned char const * remap, Blitter const * blitter, int height_offset, ZGradientType zgrad, int intensity, unsigned short tint, int unknown)
{
	convert.Set_Remap(remap);

	if (blitter == NULL) {
		blitter = convert.Blitter_From_Flags((remap != NULL) ? SHAPE_REMAP : SHAPE_NORMAL);
	}

	Bit_Blit(surface, clipwindow, Rect(point.X, point.Y, sourcerect.Width, sourcerect.Height), source, source.Get_Rect(), sourcerect, *blitter, height_offset, zgrad, intensity, tint, unknown);
}
