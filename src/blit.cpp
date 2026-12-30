// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include "blit.h"
#include "_alpha.h"
#include "_zbuffer.h"
#include "bsurface.h"
#include "rect.h"
#if defined(YR_X64_DX11)
#include "dsurface.h"
#include "rlerle.h"
#include "display/dx11_sprite_raster.h"
#include "display/rle_blend.h"
#include "display/gpu_path_trace.h"
#include "game/frame_cost.h"
#include "game/blit_binding.h"
#include "display/gpu_surface_trace.h"
#include "game/gpu_sprite_batch.h"
#include "game/gpu_shroud.h"
#include <cstdint>
#include <typeinfo>

static bool Queue_Lit_Blit(Surface& dest, const Rect& clip, const Point2D& point, const Rect& source,
	const YR::Display::VoxelProjectionInput* projection, const Surface* indices, const Blitter* blitter,
	int zdepth, ZGradientType zgrad, int alpha, unsigned short tint);
#endif

// SYNTHETIC: GAMEMD 0x00437190 SYMBOL
// _$E2
// FUNCTION: GAMEMD 0x004371B0
int Buffer_Size(Surface & surface, int width, int height)
{
	return(width * height * surface.Bytes_Per_Pixel());
}

// FUNCTION: GAMEMD 0x004371D0
bool To_Buffer(Surface const & surface, Rect const & rect, Buffer & buffer)
{
	if (!rect.Is_Valid()) return(false);

	BSurface from(rect.Width, rect.Height, surface.Bytes_Per_Pixel(), buffer);
	return(from.Blit_From(Rect(0, 0, rect.Width, rect.Height), surface, rect));
}

// FUNCTION: GAMEMD 0x00437290
bool From_Buffer(Surface & surface, Rect const & rect, Buffer const & buffer)
{
	if (!rect.Is_Valid()) return(false);

	BSurface from(rect.Width, rect.Height, surface.Bytes_Per_Pixel(), buffer);
	return(surface.Blit_From(rect, from, Rect(0, 0, rect.Width, rect.Height)));
}

// FUNCTION: GAMEMD 0x00437350
bool Bit_Blit(Surface & dest, Rect const & destrect, Surface const & source, Rect const & sourcerect, Blitter const & blitter, int zdepth, ZGradientType zgrad, int alpha, int unknown)
{
	return(Bit_Blit(dest, dest.Get_Rect(), destrect, source, source.Get_Rect(), sourcerect, blitter, zdepth, zgrad, alpha, unknown));
}

// FUNCTION: GAMEMD 0x004373B0
bool Bit_Blit(Surface & dest, Rect const & dcliprect, Rect const & ddrect, Surface const & source, Rect const & scliprect, Rect const & ssrect, Blitter const & blitter, int zdepth, ZGradientType zgrad, int alpha, unsigned short tint, int)
{
	Rect srect = ssrect;
	Rect drect = ddrect;
	bool overlapped = false;
	void * dbuffer = NULL;
	void * sbuffer = NULL;
#ifdef YR_MODERN_BUILD
	RasterBufferAddress zbuffer_offset = 0;
	RasterBufferAddress abuffer_offset = 0;
#else
	int zbuffer_offset = 0;
	int abuffer_offset = 0;
#endif
	int zbuffer_pitch = 0;
	int abuffer_pitch = 0;
	int warp_offset = 0;
#if defined(YR_X64_DX11)
	YR::ECS::BlitDepth depth{};
	auto& current_z = depth.z;
	// Capture and fallback consume the same clipped pair. Locking before
	// capture would force CPU access to overlapping pending draws.
	if (!XSurface::Clip_Software_Copy(drect, dcliprect, dest.Get_Rect(), srect, scliprect, source.Get_Rect()))
		return false;
	if (YR::Display::Is_Sprite_Capture_Active(&dest) && source.Bytes_Per_Pixel() == 1 &&
		Queue_Lit_Blit(dest, dcliprect, drect.Top_Left(), srect + scliprect.Top_Left(),
			nullptr, &source, &blitter, zdepth, zgrad, alpha, tint)) return true;
	if (!YR::Display::LockClippedCopy(dest, dcliprect, drect, source, scliprect, srect,
		overlapped, dbuffer, sbuffer)) return false;
#else
	int current_z = 0;
	int z_fraction = 0;
	int z_step_denominator = 0;
	int z_step_numerator = 0;
	int z_step_ratio = 0;
	ZGradStruct * gradient = &ZGradients[zgrad];
	if (!XSurface::Prep_For_Blit(dest, dcliprect, drect, source, scliprect, srect, overlapped, dbuffer, sbuffer)) {
		return(false);
	}
#endif

	if (AlphaBuffer != NULL) {
		Point2D pt = dcliprect.Top_Left() + drect.Top_Left();
		pt.Y -= AlphaBuffer->Bounds.Y;
#if defined(YR_X64_DX11)
		// Surface copies do not sample the mask. In particular the tactical base copy
		// covers the whole viewport and must not materialize the pending GPU plane.
		const auto& format = typeid(blitter);
		if (!overlapped && format == typeid(BlitTransXlatAlphaZRead<unsigned short>)) {
			abuffer_offset = YR::Display::Shroud_Offset(*AlphaBuffer, pt, srect.Width, srect.Height, false);
		} else if (format != typeid(BlitPlain<unsigned short>) && format != typeid(BlitTrans<unsigned short>) &&
			format != typeid(BlitPlain<unsigned char>) && format != typeid(BlitTrans<unsigned char>) &&
			format != typeid(BlitPlainXlat<unsigned short>) && format != typeid(BlitTransXlat<unsigned short>) &&
			format != typeid(BlitTransXlat<unsigned char>) && // Indexed voxel scratch never accesses the alpha ring.
			format != typeid(BlitTransDarken<unsigned short>) && format != typeid(BlitTransLucent50<unsigned short>)) {
			// Other formats include alpha writers. Resolve before giving them a writable pointer.
			abuffer_offset = AlphaBuffer->Get_Buffer_Offset(pt);
		}
#else
		abuffer_offset = AlphaBuffer->Get_Buffer_Offset(pt);
#endif
#if defined(YR_X64_DX11)
		warp_offset = YR::ECS::WarpPhase(pt.X, pt.Y);
#else
		warp_offset = ((pt.Y ^ pt.X) & 1) | ((pt.Y & 1) << 1);
#endif
	}

	if (DepthBuffer != NULL) {
		Point2D pt = dcliprect.Top_Left() + drect.Top_Left();
		pt.Y -= DepthBuffer->Bounds.Y;
		zbuffer_offset = DepthBuffer->Get_Buffer_Offset(pt);

#if defined(YR_X64_DX11)
		depth = YR::Display::CaptureGradient(zgrad).Begin(DepthBuffer->Get_Scroll(), pt.Y, pt.Y + drect.Height, zdepth, false);
#else
		z_fraction = 0;
		z_step_denominator = gradient->StepDenominator;
		z_step_numerator = gradient->StepNumerator;
		z_step_ratio = z_step_numerator / z_step_denominator;

		if (gradient->IsTopDown) {
			current_z = (unsigned short)DepthBuffer->Get_Scroll_Delta(dcliprect.Y + drect.Y - DepthBuffer->Bounds.Y);
			current_z += zdepth;
			current_z = (current_z / gradient->LineIncrement) * gradient->LineIncrement;
		}

		else {
			current_z = (unsigned short)DepthBuffer->Get_Scroll_Delta(dcliprect.Y + drect.Y + drect.Height - 1 - DepthBuffer->Bounds.Y);
			current_z += zdepth;

			current_z = (current_z / z_step_ratio) * z_step_ratio;
			current_z -= drect.Height / z_step_ratio;
			z_fraction = z_step_numerator - drect.Height % z_step_ratio;

			if (z_fraction == z_step_numerator) {
				z_fraction = 0;
				current_z += gradient->WrapIncrement;
			}
		}
#endif
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool packed = drect.Width * dest.Bytes_Per_Pixel() == dest.Stride()
		&& srect.Width * source.Bytes_Per_Pixel() == source.Stride() && dest.Stride() == source.Stride();
	if (packed && !AlphaBuffer && !DepthBuffer && !tint && alpha == 1000) {
#else
	if (drect.Width * dest.Bytes_Per_Pixel() == dest.Stride() && dest.Stride() == source.Stride()) {
#endif
		int length = MIN(srect.Height*srect.Width, drect.Height*drect.Width);
		if (overlapped) {
			blitter.BlitBackward(dbuffer, sbuffer, length);
		} else {
			blitter.BlitForward(dbuffer, sbuffer, length);
		}
	} else {
		int sstride = source.Stride();
		int dstride = dest.Stride();
		if (DepthBuffer != NULL) {
			zbuffer_pitch = DepthBuffer->Get_Buffer_Width();
		}
		if (AlphaBuffer != NULL) {
			abuffer_pitch = AlphaBuffer->Get_Buffer_Width();
		}
		if (overlapped) {
			sstride = -sstride;
			dstride = -dstride;
			zbuffer_pitch = -zbuffer_pitch;
			abuffer_pitch = -abuffer_pitch;
			sbuffer = ((char*)sbuffer) + (srect.Height-1) * source.Stride();
			dbuffer = ((char*)dbuffer) + (drect.Height-1) * dest.Stride();
			if (DepthBuffer != NULL) {
				zbuffer_offset = (zbuffer_offset + 2 * srect.Height) - 2 * DepthBuffer->Get_Buffer_Width();
				zbuffer_offset = DepthBuffer->Wrap_Overflow(zbuffer_offset);
				current_z -= srect.Height - 1;
			}
			if (AlphaBuffer != NULL) {
				abuffer_offset = (abuffer_offset + 2 * srect.Height) - 2 * AlphaBuffer->Get_Buffer_Width();
				abuffer_offset = AlphaBuffer->Wrap_Overflow(abuffer_offset);
			}
		}

		int height = MIN(srect.Height, drect.Height);
		if (overlapped) {
			for (int y = 0; y < height; y++) {
				if (tint) {
					blitter.Blit_Move_Tinted(dbuffer, sbuffer, srect.Width, current_z, (void *)zbuffer_offset, (void *)abuffer_offset, alpha, tint);
				} else {
					blitter.BlitBackward(dbuffer, sbuffer, srect.Width, current_z, (void *)zbuffer_offset, (void *)abuffer_offset, alpha);
				}
				dbuffer = (void*)(((char*)dbuffer) + dstride);
				sbuffer = (void*)(((char*)sbuffer) + sstride);
				if (DepthBuffer != NULL) {
					zbuffer_offset += 2 * zbuffer_pitch;
					zbuffer_offset = DepthBuffer->Wrap_Underflow(zbuffer_offset);
#if defined(YR_X64_DX11)
					depth.Advance();
#else
					z_fraction += z_step_denominator;
					if (z_fraction >= z_step_numerator) {
						current_z += gradient->WrapIncrement;
						z_fraction -= z_step_numerator;
					}
#endif
				}
				if (AlphaBuffer != NULL) {
					abuffer_offset += 2 * abuffer_pitch;
					abuffer_offset = AlphaBuffer->Wrap_Underflow(abuffer_offset);
				}
			}
		} else {
			for (int y = 0; y < height; y++) {
				if (tint) {
					blitter.Blit_Copy_Tinted(dbuffer, sbuffer, srect.Width, current_z, (void *)zbuffer_offset, (void *)abuffer_offset, alpha, warp_offset, tint);
				} else {
					blitter.BlitForward(dbuffer, sbuffer, srect.Width, current_z, (void *)zbuffer_offset, (void *)abuffer_offset, alpha, warp_offset);
				}
				warp_offset ^= 3;
				dbuffer = (void*)(((char*)dbuffer) + dstride);
				sbuffer = (void*)(((char*)sbuffer) + sstride);
				if (DepthBuffer != NULL) {
					zbuffer_offset += 2 * zbuffer_pitch;
					zbuffer_offset = DepthBuffer->Wrap_Overflow(zbuffer_offset);
#if defined(YR_X64_DX11)
					depth.Advance();
#else
					z_fraction += z_step_denominator;
					if (z_fraction >= z_step_numerator) {
						current_z += gradient->WrapIncrement;
						z_fraction -= z_step_numerator;
					}
#endif
				}
				if (AlphaBuffer != NULL) {
					abuffer_offset += 2 * abuffer_pitch;
					abuffer_offset = AlphaBuffer->Wrap_Overflow(abuffer_offset);
				}
			}
		}
	}

#if defined(YR_X64_DX11)
	if (auto* work = YR::Display::surfaceWork) work->blit.Add(drect.Width, drect.Height);
#endif
	dest.Unlock();
	source.Unlock();

	return(true);
}

#if defined(YR_X64_DX11)
bool YR::Display::Configure_Sprite(SpriteDraw& draw, RLEBlitter const& blitter, int alpha, unsigned short tint, SpriteBlit path)
{
	using YR::Display::SceneRasterMode;
	const auto& type = typeid(blitter);
	auto match = [&]<template<class> class Blit>(SceneRasterMode mode, bool write) {
		using Format = Blit<unsigned short>;
		if (type != typeid(Format)) return false;
		const auto& format = static_cast<Format const&>(blitter);
		draw.view.mode = mode;
		draw.view.depthWrite = write;
		if constexpr (requires { format.Gpu_Palette(); }) {
			draw.input.palette = format.Gpu_Palette();
			if constexpr (requires { format.Gpu_Alpha_Table(alpha); }) {
				draw.input.shadeTable = format.Gpu_Alpha_Table(alpha);
				draw.view.paletteSize = format.Gpu_Palette_Size();
			} else {
				draw.view.paletteSize = 256;
				draw.view.unlitBlend = YR::Display::Is_Blend(mode);
			}
		}
		if constexpr (requires { format.Gpu_Mask(); }) draw.view.tint = format.Gpu_Mask();
		else draw.view.tint = tint;
		if (path == SpriteBlit::Rle && (Is_Blend(mode) || Is_Warp(mode))) draw.view.tint = RleBlendMask(draw.view.tint);
		return true;
	};

	return match.operator()<RLEBlitTransXlatAlphaZReadWrite>(SceneRasterMode::LitSprite, true)
		|| match.operator()<RLEBlitTransXlatAlphaZRead>(SceneRasterMode::LitSprite, false)
		|| match.operator()<RLEBlitTransDarkenZReadWrite>(SceneRasterMode::ShadowSprite, true)
		|| match.operator()<RLEBlitTransDarkenZRead>(SceneRasterMode::ShadowSprite, false)
		|| match.operator()<RLEBlitTransLucent50AlphaZReadWrite>(SceneRasterMode::Blend50, true)
		|| match.operator()<RLEBlitTransLucent50AlphaZRead>(SceneRasterMode::Blend50, false)
		|| match.operator()<RLEBlitTransLucent25AlphaZReadWrite>(SceneRasterMode::Blend25, true)
		|| match.operator()<RLEBlitTransLucent25AlphaZRead>(SceneRasterMode::Blend25, false)
		|| match.operator()<RLEBlitTransLucent75AlphaZReadWrite>(SceneRasterMode::Blend75, true)
		|| match.operator()<RLEBlitTransLucent75AlphaZRead>(SceneRasterMode::Blend75, false)
		// The 25/75 unlit write variants advance Z differently across transparent
		// runs. Keep those on the original blitter until they have their own mode.
		|| match.operator()<RLEBlitTransLucent25ZRead>(SceneRasterMode::Blend25, false)
		|| match.operator()<RLEBlitTransLucent50ZRead>(SceneRasterMode::Blend50, false)
		|| match.operator()<RLEBlitTransLucent75ZRead>(SceneRasterMode::Blend75, false)
		|| match.operator()<RLEBlitTransLucent50ZReadWrite>(SceneRasterMode::Blend50, true)
		|| match.operator()<RLEBlitTransLucent25AlphaZReadWarp>(SceneRasterMode::Warp25, false)
		|| match.operator()<RLEBlitTransLucent50AlphaZReadWarp>(SceneRasterMode::Warp50, false)
		|| match.operator()<RLEBlitTransLucent75AlphaZReadWarp>(SceneRasterMode::Warp75, false)
		|| match.operator()<RLEBlitTransLucent25ZReadWarp>(SceneRasterMode::Warp25Unlit, false)
		|| match.operator()<RLEBlitTransLucent50ZReadWarp>(SceneRasterMode::Warp50Unlit, false)
		|| match.operator()<RLEBlitTransLucent75ZReadWarp>(SceneRasterMode::Warp75Unlit, false);
}

static bool RLE_Reads_Neighbor_Pixels(RLEBlitter const & blitter)
{
	const auto& mode = typeid(blitter);
	return mode == typeid(RLEBlitTransLucent25ZReadWarp<unsigned short>)
		|| mode == typeid(RLEBlitTransLucent50ZReadWarp<unsigned short>)
		|| mode == typeid(RLEBlitTransLucent75ZReadWarp<unsigned short>)
		|| mode == typeid(RLEBlitTransLucent25AlphaZReadWarp<unsigned short>)
		|| mode == typeid(RLEBlitTransLucent50AlphaZReadWarp<unsigned short>)
		|| mode == typeid(RLEBlitTransLucent75AlphaZReadWarp<unsigned short>);
}

bool Try_Queue_Voxel_Blit(Surface& dest, const Rect& clip, const Point2D& point, const Rect& source,
	const YR::Display::VoxelProjectionInput& projection, const Blitter* blitter,
	int zdepth, ZGradientType zgrad, int alpha, unsigned short tint)
{
	return Queue_Lit_Blit(dest, clip, point, source, &projection, nullptr, blitter, zdepth, zgrad, alpha, tint);
}

static bool Queue_Lit_Blit(Surface& dest, const Rect& clip, const Point2D& point, const Rect& source,
	const YR::Display::VoxelProjectionInput* projection, const Surface* indices, const Blitter* blitter,
	int zdepth, ZGradientType zgrad, int alpha, unsigned short tint)
{
	using YR::Display::SceneRasterMode;
	if (!blitter || !DepthBuffer || !AlphaBuffer || dest.Bytes_Per_Pixel() != sizeof(unsigned short)
		|| !YR::Display::Is_Sprite_Capture_Active(&dest) || !source.Is_Valid()) return false;

	YR::Display::SpriteDraw draw{};
	const auto& type = typeid(*blitter);
	auto match = [&]<template<class> class Blit>(SceneRasterMode mode, bool writeDepth = false) {
		using Format = Blit<unsigned short>;
		if (type != typeid(Format)) return false;
		const auto& format = static_cast<const Format&>(*blitter);
		draw.view.mode = mode;
		draw.view.depthWrite = writeDepth;
		if constexpr (requires { format.Gpu_Palette(); }) {
			draw.input.shadeTable = format.Gpu_Alpha_Table(alpha);
			draw.input.palette = format.Gpu_Palette();
			draw.view.paletteSize = format.Gpu_Palette_Size();
		}
		if constexpr (requires { format.Gpu_Mask(); }) draw.view.tint = format.Gpu_Mask();
		else draw.view.tint = tint;
		return true;
	};
	const bool noDepth = projection && match.operator()<BlitTransXlatAlpha>(SceneRasterMode::LitSprite);
	if (!noDepth && !match.operator()<BlitTransXlatAlphaZRead>(projection ? SceneRasterMode::LitSprite : SceneRasterMode::IndexedSprite)
		&& (projection || (!match.operator()<BlitTransXlatAlphaZReadWrite>(SceneRasterMode::IndexedSprite, true)
			&& !match.operator()<BlitTransDarkenZRead>(SceneRasterMode::ShadowSprite)
			&& !match.operator()<BlitTransDarkenZReadWrite>(SceneRasterMode::ShadowSprite, true)
			&& !match.operator()<BlitTransLucent25AlphaZRead>(SceneRasterMode::Blend25)
			&& !match.operator()<BlitTransLucent50AlphaZRead>(SceneRasterMode::Blend50)
			&& !match.operator()<BlitTransLucent75AlphaZRead>(SceneRasterMode::Blend75)))) return false;
	// The depth-writing blitter delegates tinted calls to its untinted BlitForward.
	if (draw.view.mode == SceneRasterMode::IndexedSprite && draw.view.depthWrite) draw.view.tint = 0;

	const Point2D origin = clip.Top_Left() + point;
	const Rect area(origin, source.Width, source.Height);
	const auto& zBounds = DepthBuffer->Get_Bounds();
	const auto& aBounds = AlphaBuffer->Get_Bounds();
	if (Intersect(area, clip) != area || Intersect(area, dest.Get_Rect()) != area
		|| Intersect(area, Rect(0, zBounds.Y, zBounds.Width, zBounds.Height)) != area
		|| Intersect(area, Rect(0, aBounds.Y, aBounds.Width, aBounds.Height)) != area) return false;

	YR::Display::SpriteCaptureGuard capture(dest, true);
	if (!capture) return false;
	auto* pixels = static_cast<unsigned short*>(dest.Lock(origin));
	if (!pixels) return false;

	const Point2D zPoint(origin.X, origin.Y - zBounds.Y);
	const Point2D aPoint(origin.X, origin.Y - aBounds.Y);
	const auto grad = YR::Display::CaptureGradient(zgrad);
	draw.target.dest = &dest;
	draw.target.destPixels = pixels;
	draw.view.pitch = dest.Stride();
	draw.view.x = origin.X;
	draw.view.y = origin.Y;
	draw.view.width = source.Width;
	draw.view.height = source.Height;
	draw.target.depth = reinterpret_cast<unsigned short*>(DepthBuffer->Get_Buffer_Offset(zPoint));
	draw.view.depthStride = DepthBuffer->Get_Buffer_Width();
	draw.target.alpha = reinterpret_cast<unsigned short*>(YR::Display::Shroud_Offset(
		*AlphaBuffer, aPoint, draw.view.width, draw.view.height, true));
	draw.view.alphaStride = AlphaBuffer->Get_Buffer_Width();
	if (noDepth) {
		// SHAPE_ALPHA projectiles pass even zero depth, without writing it.
		draw.view.tint = 0;
		draw.view.depth = {-1, 0, grad.denominator, grad.numerator, 0};
	} else {
		draw.view.depth = grad.Begin(DepthBuffer->Get_Scroll(), zPoint.Y, zPoint.Y + area.Height, zdepth, false);
	}

	bool queued = false;
	if (projection) {
		queued = YR::Display::Try_Queue_Voxel(draw, *projection, source);
	} else if (indices) {
		draw.input.encoded = static_cast<const unsigned char*>(indices->Lock(source.Top_Left()));
		if (draw.input.encoded) {
			draw.view.indexStride = indices->Stride();
			// A BSurface can wrap the destination's storage. Keep live reads
			// on the original path, including reads of earlier queued writes.
			const auto first = reinterpret_cast<std::uintptr_t>(pixels) - origin.Y * draw.view.pitch - 2 * origin.X;
			const auto data = reinterpret_cast<std::uintptr_t>(draw.input.encoded);
			if (draw.view.indexStride >= draw.view.width && (data >= first + std::size_t(draw.view.pitch) * dest.Get_Height()
				|| (data < first && first - data >= std::size_t(draw.view.indexStride) * (draw.view.height - 1) + draw.view.width)))
				queued = YR::Display::Try_Queue_Sprite(draw);
			indices->Unlock();
		}
	}
	dest.Unlock();
	return queued;
}
#endif

// FUNCTION: GAMEMD 0x004379A0
bool RLE_Blit(Surface & dest, Rect const & destrect, Surface const & source, Rect const & sourcerect, RLEBlitter const & blitter, int zdepth, ZGradientType zgrad, int alpha, int unknown)
{
	return(RLE_Blit(dest, dest.Get_Rect(), destrect, source, source.Get_Rect(), sourcerect, blitter, zdepth, zgrad, alpha, unknown, NULL, Point2D(0, 0)));
}

// FUNCTION: GAMEMD 0x00437A10
bool RLE_Blit(Surface & dest, Rect const & dcliprect, Rect const & ddrect, Surface const & source, Rect const & scliprect, Rect const & ssrect, RLEBlitter const & blitter, int zdepth, ZGradientType zgrad, int alpha, int, Surface * zshape, Point2D zpoint, unsigned short tint)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	static char _temp_buf[65536] = {}; // SHP frame dimensions are 16-bit.
#else
	static char _temp_buf[256];
#endif

#ifdef YR_MODERN_BUILD
	RasterBufferAddress zbuffer_offset = 0;
	RasterBufferAddress abuffer_offset = 0;
#else
	int zbuffer_offset = 0;
	int abuffer_offset = 0;
#endif
	char * zshapelock = NULL;
	int zbuffer_pitch = 0;
	int abuffer_pitch = 0;
	Rect srect = ssrect;
	Rect drect = ddrect;
	int zshapew = 0;
	int warp_offset = 0;
#if defined(YR_X64_DX11)
	YR::ECS::BlitDepth depth{};
	auto& current_z = depth.z;
#else
	int current_z = 0;
	int z_fraction = 0;
	int z_step_denominator = 0;
	int z_step_numerator = 0;
	int z_step_ratio;
	ZGradStruct * grad = &ZGradients[zgrad];
#endif

	if (!Blit_Clip(drect, dcliprect, srect, scliprect)) {
		return(false);
	}

	int leftmargin = srect.X - scliprect.X;
	int topmargin = srect.Y - scliprect.Y;

#if defined(YR_X64_DX11)
	const Point2D origin = dcliprect.Top_Left() + drect.Top_Left();
	const bool sharedSurface = &source == &dest || zshape == &dest;
	const YR::ECS::RleView view{{origin.X, origin.Y, srect.Width, MIN(srect.Height, drect.Height)},
		leftmargin, topmargin, scliprect.Width};
	YR::ECS::SharedRleInput shared;
	const bool packed = sharedSurface && typeid(dest) == typeid(DSurface) && !dest.Is_Direct_Draw()
		&& dest.Stride() > 0 && dest.Stride() == 2LL * dest.Get_Width();
	if (packed && !view.SharedInput(dest.Get_Width(), dest.Get_Height(), dest.Stride(),
		&source == &dest, zshape == &dest, zpoint.X, zpoint.Y, shared)) return false;
	const auto sharedArea = YR::Display::ShapeBounds(shared.area);
	const bool canCapture = DepthBuffer && AlphaBuffer
		&& (zshape || srect.Width <= static_cast<int>(sizeof(_temp_buf)))
		&& dest.Bytes_Per_Pixel() == sizeof(unsigned short) && YR::Display::Is_Sprite_Capture_Active(&dest)
		&& (!sharedSurface || (packed && !dest.Is_Locked() && sharedArea.Is_Valid()));
	YR::Display::SpriteDraw sprite{};
	YR::Display::SpriteCaptureGuard capture(dest, canCapture && Configure_Sprite(sprite, blitter, alpha, tint, YR::Display::SpriteBlit::Rle));
	const bool cpuFallback = !capture && YR::Display::Is_Sprite_Capture_Active(&dest);
	if (cpuFallback)
		YR::Display::Trace_Gpu_Path("rle_cpu", canCapture ? "format" : "surface", 1);
	const bool warp = !sharedSurface && (capture ? YR::Display::Is_Warp(sprite.view.mode) : RLE_Reads_Neighbor_Pixels(blitter));
	// A warp can sample three pixels later in memory, crossing a row.
	const auto destAccess = view.NeedsFullAccess(sharedSurface, warp, warp ? dest.Get_Width() : 0)
		? dest.Get_Rect() : YR::Display::ShapeBounds(view.LocalAccess(warp));
	YR::Display::SpriteAccessScope cpuAccess(capture ? nullptr : &dest, destAccess,
		capture && sharedSurface ? &dest : nullptr, &sharedArea);
	bool gpuShapeFits = capture && zshape == &dest;
#endif

	void * dbuffer = dest.Lock(dcliprect.Top_Left() + drect.Top_Left());
	if (dbuffer == NULL) return(false);

	if (DepthBuffer != NULL) {
		Point2D pt = dcliprect.Top_Left() + drect.Top_Left();
		pt.Y -= DepthBuffer->Bounds.Y;
		zbuffer_offset = DepthBuffer->Get_Buffer_Offset(pt);
		zbuffer_pitch = DepthBuffer->Get_Buffer_Width();
#if defined(YR_X64_DX11)
		const int bottom = dcliprect.Y + ddrect.Y + ddrect.Height - DepthBuffer->Bounds.Y;
		depth = YR::Display::CaptureGradient(zgrad).Begin(DepthBuffer->Get_Scroll(), pt.Y, bottom, zdepth, zshape != nullptr);
#else
		z_fraction = 0;
		z_step_denominator = grad->StepDenominator;
		z_step_numerator = grad->StepNumerator;
		z_step_ratio = z_step_numerator / z_step_denominator;

		if (grad->IsTopDown) {
			current_z = (unsigned short)DepthBuffer->Get_Scroll_Delta(pt.Y);
			current_z += zdepth;
			current_z = (current_z / grad->LineIncrement) * grad->LineIncrement;
		} else {
			current_z = (unsigned short)DepthBuffer->Get_Scroll_Delta(dcliprect.Y + ddrect.Y + ddrect.Height - 1 - DepthBuffer->Bounds.Y);
			current_z += zdepth;
			if (zshape == NULL) {
				current_z = (current_z / z_step_ratio) * z_step_ratio;
				int zy = ddrect.Y + ddrect.Height - drect.Y;
				current_z -= zy / z_step_ratio;
				z_fraction = z_step_numerator - zy % z_step_ratio;
				if (z_fraction == z_step_numerator) {
					z_fraction = 0;
					current_z += grad->WrapIncrement;
				}
			}
		}
#endif
		if (zshape != NULL) {
			Rect zrect = zshape->Get_Rect();
			zshapew = zrect.Width;
			zshapelock = (char *)zshape->Lock(Point2D(zrect.X, zrect.Y) + zpoint + Point2D(leftmargin, topmargin));
#if defined(YR_X64_DX11)
			if (!zshapelock) {
				dest.Unlock();
				return false;
			}
			if (capture && zshape->Bytes_Per_Pixel() == 1 && zshape->Stride() == zshapew) {
				const int shapeX = zpoint.X + leftmargin;
				const int shapeY = zpoint.Y + topmargin;
				gpuShapeFits = view.DepthFits(shapeX, shapeY, zrect.Width, zrect.Height,
					shapeX < 0 && typeid(*zshape) == typeid(BSurface));
			}
#endif
		} else {
			zshapelock = _temp_buf;
		}
	}

	if (AlphaBuffer != NULL) {
		Point2D pt = dcliprect.Top_Left() + drect.Top_Left();
		pt.Y -= AlphaBuffer->Bounds.Y;
#if defined(YR_X64_DX11)
		const auto& format = typeid(blitter);
		// Unlit sidebar shapes use their own surface coordinates, which can be
		// outside the tactical plane. No alpha pointer is needed in these modes.
		if (capture || (format != typeid(RLEBlitTransXlat<unsigned short>) &&
			format != typeid(RLEBlitTransZRemapXlat<unsigned short>) && format != typeid(RLEBlitTransDarken<unsigned short>) &&
			format != typeid(RLEBlitTransLucent50<unsigned short>) && format != typeid(RLEBlitTransLucent25<unsigned short>) &&
			format != typeid(RLEBlitTransLucent75<unsigned short>))) {
			abuffer_offset = YR::Display::Shroud_Offset(*AlphaBuffer, pt, srect.Width,
				MIN(srect.Height, drect.Height), bool(capture));
		}
#else
		abuffer_offset = AlphaBuffer->Get_Buffer_Offset(pt);
#endif
		abuffer_pitch = AlphaBuffer->Get_Buffer_Width();
#if defined(YR_X64_DX11)
		warp_offset = YR::ECS::WarpPhase(pt.X, pt.Y);
#else
		warp_offset = ((pt.Y ^ pt.X) & 1) | ((pt.Y & 1) << 1);
#endif
	}

	void * sbuffer = source.Lock();
	if (sbuffer == NULL) {
#if defined(YR_X64_DX11)
		if (zshape && zshapelock) zshape->Unlock();
#endif
		dest.Unlock();
		return(false);
	}

#if defined(YR_X64_DX11)
	const auto finish = [&](bool ok) {
		if (zshape && zshapelock) zshape->Unlock();
		dest.Unlock();
		source.Unlock();
		return ok;
	};
	const auto* start = static_cast<const unsigned char*>(sbuffer);
	const auto fits = [&]() {
		const auto* row = static_cast<const unsigned char*>(sbuffer);
		const auto offset = std::size_t(row - start);
		if (offset + 2 > shared.capacity) return false;
		const unsigned length = row[0] | (unsigned(row[1]) << 8);
		return length >= 3 && length <= shared.capacity - offset;
	};
	bool resolved = !capture;
#endif
	while (topmargin > 0) {
#if defined(YR_X64_DX11)
		if (shared.capacity) {
			const auto offset = std::size_t(static_cast<const unsigned char*>(sbuffer) - start);
			if (!resolved && offset + 2 > shared.prefix) {
				// A skipped row ran beyond the captured prefix. Resolve the
				// rest once before reading even the next length word.
				YR::Display::SpriteAccessScope access(nullptr, destAccess, &dest, &destAccess);
				resolved = true;
			}
			if (!fits()) return finish(false);
		}
#endif
		warp_offset ^= 3;
		sbuffer = ((unsigned char *)sbuffer) + (*(unsigned short *)sbuffer);
		topmargin--;
	}

	int dstride = dest.Stride();
	int height = MIN(srect.Height, drect.Height);

#if defined(YR_X64_DX11)
	if (capture && (!zshape || gpuShapeFits)) {
		sprite.target.dest = &dest;
		sprite.target.destPixels = static_cast<unsigned short*>(dbuffer);
		sprite.view.pitch = dstride;
		sprite.view.x = origin.X;
		sprite.view.y = origin.Y;
		sprite.view.width = srect.Width;
		sprite.view.height = height;
		// A nonzero source window can yield a negative margin. The RLE
		// blitters skip tokens only for positive margins. Keep the signed
		// value above when locating the independently offset Z shape.
		sprite.view.leadSkip = view.LeadSkip();
		sprite.input.encoded = static_cast<const unsigned char*>(sbuffer);
		sprite.input.zShape = zshape ? reinterpret_cast<const signed char*>(zshapelock) : nullptr;
		sprite.view.zStride = zshapew;
		sprite.target.depth = reinterpret_cast<unsigned short*>(zbuffer_offset);
		sprite.view.depthStride = zbuffer_pitch;
		sprite.target.alpha = reinterpret_cast<unsigned short*>(abuffer_offset);
		sprite.view.alphaStride = abuffer_pitch;
		sprite.view.depth = depth;
		sprite.view.warpOffset = warp_offset;
		const auto skipped = std::size_t(sprite.input.encoded - start);
		const bool queued = sharedSurface
			? (!shared.capacity || skipped < shared.prefix) && YR::Display::Try_Queue_Shared_RLE(
				sprite, shared.capacity ? shared.prefix - skipped : 0, zshape == &dest,
				shared.capacity ? shared.capacity - skipped : 0)
			: YR::Display::Try_Queue_Sprite(sprite);
		if (queued) return finish(true);
	}
	if (capture || cpuFallback) FrameCost::Add(FrameCost::RleFallbacks);
	FrameCost::Timer rle_cost(FrameCost::CpuRle, capture || cpuFallback);
	YR::Display::SpriteAccessScope captureFallback(capture ? &dest : nullptr, destAccess);
	if (capture) {
		YR::Display::Trace_Gpu_Path("rle_cpu", zshape && !gpuShapeFits ? "z_clip" : "queue", 1);
		if (!sprite.view.unlitBlend) YR::Display::Shroud_Read(destAccess);
	}
#endif

	for (int y = 0; y < height; y++) {
#if defined(YR_X64_DX11)
		if (shared.capacity && !fits()) return finish(false);
#endif
		if (tint) {
			blitter.Blit_Copy_Tinted(dbuffer, ((unsigned short *)sbuffer) + 1, srect.Width, leftmargin, current_z, (void *)zbuffer_offset, (void *)abuffer_offset, alpha, warp_offset, (void *)zshapelock, tint);
		} else {
			blitter.Blit(dbuffer, ((unsigned short *)sbuffer) + 1, srect.Width, leftmargin, current_z, (void *)zbuffer_offset, (void *)abuffer_offset, alpha, warp_offset, (void *)zshapelock);
		}

		warp_offset ^= 3;
#if defined(YR_X64_DX11)
		if (shared.capacity) {
			// Blit may have rewritten this length. Validate the jump before
			// forming a pointer, and never take an unused final jump.
			if (y + 1 < height) {
				const auto* row = static_cast<const unsigned char*>(sbuffer);
				const unsigned length = row[0] | (unsigned(row[1]) << 8);
				if (length > shared.capacity - std::size_t(row - start)) return finish(false);
				sbuffer = static_cast<unsigned char*>(sbuffer) + length;
			}
		} else {
			sbuffer = ((unsigned char *)sbuffer) + (*(unsigned short *)sbuffer);
		}
#else
		sbuffer = ((unsigned char *)sbuffer) + (*(unsigned short *)sbuffer);
#endif
		dbuffer = (void *)(((char *)dbuffer) + dstride);
		if (DepthBuffer != NULL) {
			zbuffer_offset += 2 * zbuffer_pitch;
			zbuffer_offset = DepthBuffer->Wrap_Overflow(zbuffer_offset);
			if (zshape != NULL) {
				zshapelock += zshapew;
			} else {
#if defined(YR_X64_DX11)
				depth.Advance();
#else
				z_fraction += z_step_denominator;
				if (z_fraction >= z_step_numerator) {
					current_z += grad->WrapIncrement;
					z_fraction -= z_step_numerator;
				}
#endif
			}
			abuffer_offset += 2 * abuffer_pitch;
			abuffer_offset = AlphaBuffer->Wrap_Overflow(abuffer_offset);
		}
	}

#if defined(YR_X64_DX11)
	return finish(true);
#else
	dest.Unlock();
	source.Unlock();

	return(true);
#endif
}

// TEMPLATE: GAMEMD 0x00437F10
// ??H?$TPoint2D@H@@QBE?BV0@ABV0@@Z

// TEMPLATE: GAMEMD 0x00437F30
// ?Top_Left@?$TRect@H@@QBE?AV?$TPoint2D@H@@XZ
