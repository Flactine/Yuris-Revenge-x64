// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include "_zbuffer.h"
#include "zbuffer.h"
#include "assert.h"
#include "bsurface.h"
#if defined(YR_X64_DX11)
#include "display/gpu_surface_trace.h"
#include "game/gpu_depth_ring.h"
#include "game/gpu_sprite_batch.h"
#include <algorithm>
#include <cstring>
#endif
#ifdef YR_MODERN_BUILD
#include "raster_rows.h"
#endif
#include <cstdlib>
#define ZBUFFER_COLOR  0xFFFF
#define ZBUFFER_BPP    2

ZGradStruct ZGradients[ZGRAD_COUNT] = {
	{+1, +1, +1, +1, -1, true},	 /// ZGRAD_GROUND
	{+2, +3, +2, +3, -1, true},	 /// ZGRAD_45DEG
	{+1, +3, +1, +3, +1, false}, /// ZGRAD_90DEG
	{+1, +1, -1, -1, -1, true}	 /// ZGRAD_135DEG
};

ZBuffer *DepthBuffer;

#if defined(YR_X64_DX11)
namespace {
// Keep the same address for the lifetime of the ring. BSurface borrows the
// watched storage, or owns an ordinary buffer if VirtualAlloc was unavailable.
class DepthSurface final : public BSurface {
public:
	DepthSurface(int width, int height, void* storage) :
		BSurface(width, height, ZBUFFER_BPP, storage), watched(storage) {}
	~DepthSurface() override
	{
		if (watched) VirtualFree(watched, 0, MEM_RELEASE);
	}

	void* const watched;
	bool armed = false;
};

void Clear_Far_Span(unsigned short* data, unsigned count)
{
	std::memset(data, 0xff, count * sizeof(*data));
	if (auto* work = YR::Display::surfaceWork) work->fill.Add(count, 1);
}

// Intersect one logical rectangle and any exposed full rows with pages
// that could contain CPU Z. A diagonal pan clears the corner only once.
void Clear_Written(const ZBuffer& ring, const YR::Display::DepthRingWrites& writes,
	RasterBufferAddress origin, const Rect& area, unsigned y0 = 0, unsigned y1 = 0)
{
	const unsigned pitch = ring.Get_Buffer_Width();
	const unsigned x0 = area.X, x1 = x0 + area.Width;
	writes.Spans(ring, origin, [&](unsigned short* data, unsigned first, unsigned length) {
		unsigned row = first / pitch;
		unsigned col = first % pitch;
		while (length) {
			const unsigned n = (std::min)(length, pitch - col);
			const bool vertical = row >= y0 && row < y1;
			const unsigned left = vertical ? col : (std::max)(col, x0);
			const unsigned right = vertical ? col + n : (std::min)(col + n, x1);
			if (left < right && (vertical || row - unsigned(area.Y) < unsigned(area.Height))) {
				Clear_Far_Span(data + (left - col), right - left);
			}
			data += n;
			length -= n;
			col = 0;
			++row;
		}
	});
}
} // namespace

void YR::Display::DepthRingWrites::Reset_Far(const ZBuffer& ring)
{
	auto& surface = *static_cast<DepthSurface*>(ring.Get_Surface());
	surface.armed = surface.watched && ResetWriteWatch(surface.watched, ring.Get_Buffer_Width() *
		ring.Get_Buffer_Height() * sizeof(unsigned short)) == 0;
}

bool YR::Display::DepthRingWrites::Read(const ZBuffer& ring)
{
	auto& surface = *static_cast<DepthSurface*>(ring.Get_Surface());
	if (!surface.armed) return false;
	ULONG_PTR n = Limit + 1;
	DWORD bytes;
	// Non-destructive: an outstanding non-far sample must survive ANY number
	// of pans, missed submissions and raw writes between Pan and publication.
	if (GetWriteWatch(0, surface.watched, ring.Get_Buffer_Width() * ring.Get_Buffer_Height() *
		sizeof(unsigned short), pages, &n, &bytes) || n > Limit || bytes != PageBytes) {
		surface.armed = false;
		return false;
	}
	count = unsigned(n);
	return true;
}
#endif

// SYNTHETIC: GAMEMD 0x007BC950 SYMBOL
// _$E2

// FUNCTION: GAMEMD 0x007BC970
ZBuffer::ZBuffer(Rect rect) :
	BufferWidth(rect.Width),
	BufferHeight(rect.Height)
{
	Bounds = rect;
	BufferSize = BufferWidth * BufferHeight * ZBUFFER_BPP;
#if defined(YR_X64_DX11)
	// Reserve write watching for rings where the bounded page list covers
	// at most a quarter of the plane. Small buffers use the original path.
	using YR::Display::DepthRingWrites;
	SurfacePtr = new DepthSurface(BufferWidth, BufferHeight,
		BufferSize >= 4 * DepthRingWrites::PageBytes * DepthRingWrites::Limit
			? VirtualAlloc(nullptr, BufferSize, MEM_RESERVE | MEM_COMMIT | MEM_WRITE_WATCH, PAGE_READWRITE)
			: nullptr);
#else
	SurfacePtr = new BSurface(BufferWidth, BufferHeight, ZBUFFER_BPP);
#endif

	Fill(ZBUFFER_COLOR);

	BufferStart = reinterpret_cast<RasterBufferAddress>(SurfacePtr->Lock());
	SurfaceOffset = 0;
	BufferEnd = BufferStart + BufferWidth * BufferHeight * ZBUFFER_BPP;
	ScrollOffset = ZBUFFER_MAX;

	SurfacePtr->Unlock();
}

// FUNCTION: GAMEMD 0x007BCA50
void ZBuffer::Copy_To(Surface *surface, Rect rect)
{

	unsigned short *surfbuffptr = (unsigned short *)(surface->Lock(Point2D(rect.X, rect.Y)));

	unsigned short *pixptr = (unsigned short *)(BufferStart + SurfaceOffset);

	int steps = (surface->Stride() / ZBUFFER_BPP) - rect.Width;

	if (surfbuffptr != NULL) {
		for (int i = 0; i < rect.Height; ++i) {
			for (int j = 0; j < rect.Width; ++j) {
				*surfbuffptr = *pixptr;
				++surfbuffptr;
				pixptr = (unsigned short *)((unsigned char *)pixptr + ZBUFFER_BPP);
				pixptr = (unsigned short *)Wrap_Overflow(reinterpret_cast<RasterBufferAddress>(pixptr));
			}
			surfbuffptr += steps;
		}
	}
	surface->Unlock();
}

// FUNCTION: GAMEMD 0x007BCAE0
void ZBuffer::Release_Surface(void)
{
#if defined(YR_X64_DX11)
	if (this == DepthBuffer) YR::Display::Flush_Before_Plane_Release();
#endif
	delete SurfacePtr;
}

// FUNCTION: GAMEMD 0x007BCAF0
void ZBuffer::Set(RasterBufferAddress dst, int size, unsigned short value)
{
#ifdef YR_MODERN_BUILD
	Raster::FillHicolorRows(reinterpret_cast<void*>(dst), 0, size, 1, value);
#else
	if (dst & 2) {
		if (size != 0) {
			*(unsigned short *)dst = value;
			dst = reinterpret_cast<RasterBufferAddress>((unsigned short *)dst + 1);
			size--;
		}
	}

	int size_half = size >> 1;
	unsigned int *dst_ptr = NULL;

	if (size_half) {
		int val = (value * (2 * ZBUFFER_MAX)) + value;
		dst_ptr = (unsigned int *)dst;
		while (size_half) {
			*dst_ptr = val;
			dst_ptr++;
			size_half--;
		}
	}

	if (size & 1) {
		if (dst_ptr != NULL) {
			*(unsigned short *)dst_ptr = value;
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x007BCB50
void ZBuffer::Pan(int x, int y, unsigned short value)
{
	int target_col;
	int target_row;
	int x_delta = x;
	int y_delta = y;

	int current_col = (SurfaceOffset / ZBUFFER_BPP) % BufferWidth;

	if (abs(x_delta) > BufferWidth || abs(y_delta) > BufferHeight) {
		Fill(value);
		ScrollOffset = ZBUFFER_MAX;

	} else {
#if defined(YR_X64_DX11)
		YR::Display::DepthRingWrites writes;
		if ((x || y) && value == ZBUFFER_COLOR && writes.Read(*this)) {
			const auto delta = (static_cast<long long>(y) * BufferWidth + x) * ZBUFFER_BPP;
			auto next = (SurfaceOffset + delta) % BufferSize;
			if (next < 0) next += BufferSize;
			SurfaceOffset = static_cast<int>(next);
			ScrollOffset -= y;
			if (!writes.Empty()) {
				// The exposed columns are at the left (x < 0) or right (x > 0)
				// of every logical row, even across a physical row seam.
				const Rect columns(x > 0 ? BufferWidth - x : 0, 0, abs(x), BufferHeight);
				const unsigned top = y > 0 ? BufferHeight - y : 0;
				Clear_Written(*this, writes, BufferStart + SurfaceOffset, columns, top, top + abs(y));
			}
			return;
		}
#endif
		target_col = current_col + x_delta;

		if (x_delta != 0) {

			SurfaceOffset += x_delta * ZBUFFER_BPP;

			RasterBufferAddress new_offset = Wrap_Underflow(SurfaceOffset + BufferStart);
			new_offset = Wrap_Overflow(new_offset);
			SurfaceOffset = static_cast<int>(new_offset - BufferStart);

			if (x_delta < 0) {
				if (target_col < 0) {
					Fill(value, Rect(0, 0, current_col, BufferHeight));
					target_col += BufferWidth;
					Fill(value, Rect(target_col, 0, BufferWidth - target_col, BufferHeight));

				} else {
					Fill(value, Rect(target_col, 0, -x_delta, BufferHeight));
				}

			} else if (target_col >= BufferWidth) {
				Fill(value, Rect(current_col, 0, BufferWidth - current_col, BufferHeight));
				target_col -= BufferWidth;
				Fill(value, Rect(0, 0, target_col, BufferHeight));

			} else {
				Fill(value, Rect(current_col, 0, x_delta, BufferHeight));
			}
		}

		int current_row = (SurfaceOffset / ZBUFFER_BPP) / BufferWidth;

		if (y_delta != 0) {
			target_row = current_row + y_delta;

			ScrollOffset -= y_delta;

			int prev_offset = SurfaceOffset;

			SurfaceOffset += y_delta * BufferWidth * ZBUFFER_BPP;

			RasterBufferAddress new_offset = Wrap_Underflow(SurfaceOffset + BufferStart);
			new_offset = Wrap_Overflow(new_offset);
			SurfaceOffset = static_cast<int>(new_offset - BufferStart);

			if (y_delta < 0) {
				if (target_row < 0) {
					Set(BufferStart, prev_offset / ZBUFFER_BPP, value);
					Set(BufferStart + SurfaceOffset, ((BufferWidth * BufferHeight * ZBUFFER_BPP) - SurfaceOffset) / ZBUFFER_BPP, value);
					return;
				}
				Set(BufferStart + SurfaceOffset, (prev_offset - SurfaceOffset) / ZBUFFER_BPP, value);
				return;
			}
			if (target_row >= BufferHeight) {
				Set(BufferStart + prev_offset, ((BufferWidth * BufferHeight * ZBUFFER_BPP) - prev_offset) / ZBUFFER_BPP, value);
				Set(BufferStart, SurfaceOffset / ZBUFFER_BPP, value);
				return;
			}
			Set(BufferStart + prev_offset, (SurfaceOffset - prev_offset) / ZBUFFER_BPP, value);
		}
	}
}


// FUNCTION: GAMEMD 0x007BCF50
bool ZBuffer::Fill(unsigned short value)
{
#if defined(YR_X64_DX11)
	if (this == DepthBuffer) YR::Display::Invalidate_Terrain_Frame();
	YR::Display::DepthRingWrites writes;
	if (value == ZBUFFER_COLOR && writes.Read(*this)) {
		if (!writes.Empty()) {
			writes.Spans(*this, BufferStart, [](unsigned short* data, unsigned, unsigned count) {
				Clear_Far_Span(data, count);
			});
			YR::Display::DepthRingWrites::Reset_Far(*this);
		}
		return true;
	}
	const bool ok = SurfacePtr->Fill_Rect(Rect(0, 0, BufferWidth, BufferHeight), value);
	if (ok && value == ZBUFFER_COLOR) YR::Display::DepthRingWrites::Reset_Far(*this);
	return ok;
#else
	return(SurfacePtr->Fill_Rect(Rect(0, 0, BufferWidth, BufferHeight), value));
#endif
}

// FUNCTION: GAMEMD 0x007BCF90
bool ZBuffer::Fill(unsigned short value, Rect rect)
{
	return(SurfacePtr->Fill_Rect(rect, value));
}

// FUNCTION: GAMEMD 0x007BCFB0
void ZBuffer::Update(Rect rect)
{
#if defined(YR_X64_DX11)
	// Avoid dirtying previously far pages just to write far again. For small
	// wipes the existing row loop can check its own spans more cheaply than
	// querying write watch once per rectangle. Never probe a whole screen.
	const bool tracked = static_cast<DepthSurface*>(SurfacePtr)->armed && rect.Is_Valid() &&
		rect.X >= 0 && rect.Y >= 0 && rect.Width <= BufferWidth - rect.X && rect.Height <= BufferHeight - rect.Y;
	const bool probeRows = tracked && rect.Size() <= 16384;
	if (tracked && !probeRows) {
		YR::Display::DepthRingWrites writes;
		if (writes.Read(*this)) {
			if (!writes.Empty()) Clear_Written(*this, writes, BufferStart + SurfaceOffset, rect);
			return;
		}
	}
#endif
	RasterBufferAddress buffptr = Get_Buffer_Offset(Point2D(rect.X, rect.Y));

	for (int i = 0; i < rect.Height; ++i) {

		unsigned int size;
		if ((buffptr + rect.Width * ZBUFFER_BPP) >= BufferEnd) {
			size = (BufferEnd - buffptr) / ZBUFFER_BPP;
			Set(buffptr, size, ZBUFFER_COLOR);
			Set(BufferStart, rect.Width - size, ZBUFFER_COLOR);
#if defined(YR_X64_DX11)
		} else if (!probeRows || YR::Display::Clear_Depth_Prefix(
			reinterpret_cast<const unsigned short*>(buffptr), rect.Width) != unsigned(rect.Width)) {
#else
		} else {
#endif
			Set(buffptr, rect.Width, ZBUFFER_COLOR);
		}

		buffptr += BufferWidth * ZBUFFER_BPP;
		buffptr = Wrap_Overflow(buffptr);
	}
}

// FUNCTION: GAMEMD 0x007BD130
RasterBufferAddress ZBuffer::Get_Buffer_Offset(Point2D pos)
{
	RasterBufferAddress buffptr = reinterpret_cast<RasterBufferAddress>(SurfacePtr->Lock(pos));

	SurfacePtr->Unlock();

	buffptr += SurfaceOffset;
	return(Wrap_Overflow(buffptr));
}
