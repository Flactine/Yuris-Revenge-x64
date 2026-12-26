// SPDX-License-Identifier: GPL-3.0-or-later
// One frame at the active draw call. No shape pointers or decoded resources
// survive the scope. Keep the original pixel format so the normal depth,
// remap, light and shadow blitters (including DX11 capture) are still used.
static bool ShapeGeometry(int scale,Rect& rect,int& width,int& height) noexcept {
    if (rect.Width<=0 || rect.Height<=0 || rect.Width>8192 || rect.Height>8192 ||
        width<=0 || height<=0 || width>65535 || height>65535 ||
        rect.X< -65535 || rect.X>65535 || rect.Y< -65535 || rect.Y>65535) return false;
    auto adjust=[scale](int n) { return (n*scale+(n<0 ? -500 : 500))/1000; };
    const int w=MAX(1,adjust(rect.Width)),h=MAX(1,adjust(rect.Height));
    if (w>8192 || h>8192 || w*h>4194304) return false;
    width=MAX(1,adjust(width));
    height=MAX(1,adjust(height));
    rect=Rect(adjust(rect.X),adjust(rect.Y),w,h);
    return true;
}
bool ScaleScope::geometry(Rect& rect,int& width,int& height) noexcept {
    return current && current->accurateGeometry && ShapeGeometry(current->scale,rect,width,height);
}
void ScaleScope::bounds(Rect& dirty,const Rect& frame,int x,int y,int width,int height) const noexcept {
    if (!image) return;
    auto scaled=frame;
    if (!ShapeGeometry(scale,scaled,width,height)) return;
    scaled.X+=x-width/2;
    scaled.Y+=y-height/2;
    // Retain the original region too: corrupt RLE or allocation failure
    // falls back to the unscaled frame in the subsequent Draw_Shape.
    dirty=Union(dirty,scaled);
}
void ScaleScope::sample(bool rle,const void*& pixels,Rect& rect,int& width,int& height,int sourceStride) noexcept {
    if (!current || !pixels) return;
    if (!rle && sourceStride>0 && sourceStride<rect.Width) return;
    Rect scaled=rect;
    int canvasWidth=width,canvasHeight=height;
    if (!ShapeGeometry(current->scale,scaled,canvasWidth,canvasHeight)) return;
    const int w=scaled.Width,h=scaled.Height;
    // Only visit output samples. RLE is sequential, so advance source rows
    // once and decode only those actually selected. Nearest neighbour keeps
    // palette indices intact. Scratch grows to the largest requested frame.
    static thread_local std::unique_ptr<unsigned char[]> storage;
    static thread_local size_t capacity;
    const size_t needed=size_t(h)*(rle ? 2*w+2 : w)+rect.Width+16;
    if (capacity<needed) {
        std::unique_ptr<unsigned char[]> next(new(std::nothrow) unsigned char[needed]);
        if (!next) return;
        capacity=needed;
        storage=std::move(next);
    }
    auto* row=storage.get();
    auto* output=row+rect.Width;
    auto* dst=output;
    auto* src=static_cast<const unsigned char*>(pixels);
    int line=0,decoded=-1;
    auto span=[](const unsigned char* data) { return data[0]+(int(data[1])<<8); };
    for (int y=0;y<h;++y) {
        const int sy=(2*y+1)*rect.Height/(2*h);
        const auto* input=src;
        if (rle) {
            while (line<sy) {
                const int length=span(src);
                if (length<2) return;
                src+=length;
                ++line;
            }
            if (decoded!=sy) {
                const int length=span(src);
                if (length<2) return;
                int x=0;
                for (int p=2;p<length && x<rect.Width;) {
                    const auto value=src[p++];
                    if (value) row[x++]=value;
                    else {
                        if (p>=length) return;
                        const int run=src[p++];
                        if (!run || run>rect.Width-x) return;
                        std::memset(row+x,0,run);
                        x+=run;
                    }
                }
                if (x!=rect.Width) return;
                decoded=sy;
            }
            input=row;
        } else input+=sy*(sourceStride>0 ? sourceStride : rect.Width);
        auto* start=dst;
        if (rle) dst+=2;
        int gap=0;
        auto flush=[&]() {
            if (gap) { *dst++=0; *dst++=static_cast<unsigned char>(gap); gap=0; }
        };
        for (int x=0;x<w;++x) {
            const auto value=input[(2*x+1)*rect.Width/(2*w)];
            if (rle && !value) {
                if (++gap==255) flush();
            } else {
                flush();
                *dst++=value;
            }
        }
        if (rle) {
            flush();
            start[0]=static_cast<unsigned char>(dst-start);
            start[1]=static_cast<unsigned char>((dst-start)>>8);
        }
    }
    pixels=output;
    width=canvasWidth;
    height=canvasHeight;
    rect=scaled;
}
