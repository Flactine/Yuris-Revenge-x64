// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside AresUI. The caller has consumed and checked the PCX header.
static std::unique_ptr<Surface> ReadPlanarPicture(CCFileClass& file, const PCX_HEADER& hdr,
    int payload, bool icon, bool page)
{
    const int width = hdr.width - hdr.x + 1, height = hdr.height - hdr.y + 1;
    const int pitch = hdr.byte_per_line;
    const int edge = page ? 8192 : 512;
    if (hdr.color_planes != 3 || hdr.pixelsize != 8 || hdr.encoding != 1 ||
        width < 1 || width > edge || height < 1 || height > edge ||
        pitch < width || pitch > (page ? 8192 : 1024)) return {};
    const int stride = 3 * pitch;
    if (payload < height * ((stride + 62) / 63) || payload > height * stride * 2) return {};

    // One scanline may have runs across planes, never across rows. Keep only
    // that row and a bounded file buffer, including for large loading pages.
    unsigned char buffer[4096];
    int cursor = 0, end = 0;
    auto next = [&]() -> int {
        if (cursor == end) {
            const int chunk = (std::min)(payload, int(sizeof buffer));
            if (!chunk || file.Read(buffer, chunk) != chunk) return -1;
            payload -= chunk;
            cursor = 0;
            end = chunk;
        }
        return buffer[cursor++];
    };
    std::vector<unsigned char> planes(stride);
    PcxDetail::Snapshot* snapshot = nullptr;
    auto image = PcxDetail::Create(width, height, snapshot, page);
    const int key = DSurface::Build_Hicolor_Pixel(255, 0, 255);
    for (int y = 0; y < height; ++y) {
        for (int offset = 0; offset < stride;) {
            int sample = next();
            if (sample < 0) return {};
            int run = 1;
            if (sample >= 0xc0) {
                run = sample & 63;
                if (!run || run > stride - offset) return {};
                sample = next();
                if (sample < 0) return {};
            }
            std::fill_n(planes.data() + offset, run, static_cast<unsigned char>(sample));
            offset += run;
        }
        auto* row = static_cast<unsigned short*>(image->Lock(Point2D(0, y)));
        if (!row) return {};
        for (int x = 0; x < width; ++x) {
            const auto pixel = DSurface::Build_Hicolor_Pixel(planes[x], planes[pitch+x], planes[2*pitch+x]);
            // Text icons use zero as the transparent pixel. Other consumers
            // apply their own color key to the original hicolor image.
            row[x] = static_cast<unsigned short>(icon ? (pixel == key ? 0 : (pixel ? pixel : 1)) : pixel);
            if (snapshot) {
                const auto at = std::size_t(y)*width+x;
                snapshot->native[at] = row[x];
                snapshot->colors[at] = YR::Display::BGRA8::Pack({planes[x],planes[pitch+x],planes[2*pitch+x]});
            }
        }
        image->Unlock();
    }
    if (payload || cursor != end) return {};
    if (snapshot) snapshot->sealed = true;
    return image;
}
