// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ares_ui.h"
#include "debug_log.h"
#include "gpu_page_art.h"
#include <algorithm>
#include <memory>

namespace YR::Display {
// A background is opaque. Unlike title and frame layers it does not
// use a chroma key. Keep the authored position for stock-sized panels.
inline bool IsPagePCX(const char* file)
{
	const auto* ext = file ? strrchr(file, '.') : nullptr;
	return ext && !_stricmp(ext, ".pcx");
}

inline bool DrawPagePCX(Surface& target, const char* file, Point2D origin, const Rect& panel)
{
	if (!IsPagePCX(file)) return false;
	std::unique_ptr<Surface> image(AresUI::LoadPagePicture(file));
	if (!image) return false;
	const int w = image->Get_Width(), h = image->Get_Height();
	Rect dest(origin.X, origin.Y, w, h);
	if (w > panel.Width || h > panel.Height) {
		const int tw = target.Get_Width(), th = target.Get_Height();
		const double scale = (std::min)({1.0, double(tw) / w, double(th) / h});
		dest.Width = (std::max)(1, int(w * scale + 0.5));
		dest.Height = (std::max)(1, int(h * scale + 0.5));
		dest.X = (tw - dest.Width) / 2;
		dest.Y = (th - dest.Height) / 2;
	}
	YR::DebugLog::Write("loading: PCX source=%dx%d canvas=%dx%d display=%dx%d at=%d,%d", w, h,
		target.Get_Width(), target.Get_Height(), dest.Width, dest.Height, dest.X, dest.Y);
	if (auto* page = PageCapture::For(&target)) return Page_Bitmap(*page, dest, *image);
	PageCommands software;
	if (!Page_Bitmap(software, dest, *image)) return false;
	Replay_Page(target, software);
	return true;
}
} // namespace YR::Display
