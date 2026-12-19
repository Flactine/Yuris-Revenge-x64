// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace protocol_grid
{
// Round positive remainders up, including the final partial second.
constexpr int Seconds(int frames,int fps) noexcept
{
    if (fps<=0) fps=15;
    return frames>0 ? 1+(frames-1)/fps : 0;
}
struct Cell
{
    int x, y, w, h;
};

struct Layout
{
    int cols, rows, page, pages, count;
    Cell button, body, prev, next, close;

    Cell item(int i) const noexcept
    {
        if (cols <= 0 || rows <= 0 || i < 0 || i >= cols * rows)
            return Cell{0, 0, 0, 0};
        int contentH = body.h - 60;
        if (body.w < cols || contentH < rows)
            return Cell{0, 0, 0, 0};
        int iw = body.w / cols;
        int ih = contentH / rows;
        int c = i % cols;
        int r = i / cols;
        return Cell{body.x + c * iw, body.y + 30 + r * ih, iw, ih};
    }

    int hit(int x, int y) const noexcept
    {
        auto inside = [](const Cell &c, int px, int py) noexcept {
            return px >= c.x && px < c.x + c.w && py >= c.y && py < c.y + c.h;
        };

        if (inside(button, x, y))
            return -1;
        if (!inside(body, x, y))
            return -1;
        if (inside(close, x, y))
            return -5;
        if (inside(prev, x, y))
            return -3;
        if (inside(next, x, y))
            return -4;

        int contentH = body.h - 60;
        int contentY = body.y + 30;
        if (x >= body.x && x < body.x + body.w && y >= contentY && y < contentY + contentH)
        {
            int iw = cols > 0 ? body.w / cols : 0;
            int ih = rows > 0 ? contentH / rows : 0;
            if (iw > 0 && ih > 0)
            {
                int c = (x - body.x) / iw;
                int r = (y - contentY) / ih;
                if (c >= 0 && c < cols && r >= 0 && r < rows)
                {
                    int abs = page * (cols * rows) + r * cols + c;
                    if (abs >= 0 && abs < count)
                        return abs;
                }
            }
        }
        return -2;
    }
};

inline Layout make(int x, int y, int width, int height, int cols, int rows, int page, int count) noexcept
{
    int W = width < 320 ? 320 : width;
    int H = height < 200 ? 200 : height;

    int c = cols < 1 ? 1 : (cols > 8 ? 8 : cols);
    int r = rows < 1 ? 1 : (rows > 6 ? 6 : rows);
    int n = count < 0 ? 0 : (count > 4096 ? 4096 : count);

    if (c>W/120) c=W/120;
    if (r>(H-104)/44) r=(H-104)/44;
    int iw=W/c;
    if (iw>176) iw=176;
    int ih=(H-104)/r;
    if (ih>58) ih=58;
    int bw = c * iw;
    int bh = 60 + r * ih;
    int bx = x + (W - bw) / 2;
    int by = y + (H - bh) / 2;

    Layout L{};
    L.cols = c;
    L.rows = r;
    L.count = n;

    int per = c * r;
    L.pages = (n + per - 1) / per;
    if (L.pages > 0)
    {
        int p = page;
        if (p < 0)
            p = 0;
        if (p >= L.pages)
            p = L.pages - 1;
        L.page = p;
    }
    else
    {
        L.page = 0;
    }

    L.button = Cell{x + W - 96, y, 96, 22};
    L.body = Cell{bx, by, bw, bh};

    int cw = bw < 64 ? bw : 64;
    L.close = Cell{bx + bw - cw, by, cw, 22};

    int pw = 64;
    if (pw * 2 + 4 > bw)
        pw = (bw - 4) / 2;
    if (pw < 1)
        pw = 1;
    int py = by + bh - 22;
    L.prev = Cell{bx, py, pw, 22};
    L.next = Cell{bx + bw - pw, py, pw, 22};

    return L;
}
}
