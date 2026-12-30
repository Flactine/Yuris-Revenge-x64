// SPDX-License-Identifier: GPL-3.0-or-later
// One frame at the active draw call. No shape pointers or decoded resources
// survive the scope. Keep the original pixel format so the normal depth,
// remap, light and shadow blitters (including DX11 capture) are still used.
static bool ShapeGeometry(int scale,Rect& rect,int& width,int& height) noexcept {
    YR::ECS::ShapeFrame frame{{rect.X,rect.Y,rect.Width,rect.Height},width,height};
    if (!frame.Scaled(scale,frame)) return false;
    rect=Rect(frame.image.x,frame.image.y,frame.image.width,frame.image.height);
    width=frame.canvasWidth;
    height=frame.canvasHeight;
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
    Rect scaled=rect;
    int canvasWidth=width,canvasHeight=height;
    if (!ShapeGeometry(current->scale,scaled,canvasWidth,canvasHeight) ||
        !sampleInto(rle,pixels,rect.Width,rect.Height,scaled.Width,scaled.Height,sourceStride)) return;
    width=canvasWidth;
    height=canvasHeight;
    rect=scaled;
}
bool ScaleScope::sampleInto(bool rle,const void*& pixels,int width,int height,int w,int h,int sourceStride) noexcept {
    if (!pixels || width<1 || height<1 || width>8192 || height>8192 ||
        w<1 || h<1 || w>8192 || h>8192 || w*h>4194304 ||
        (!rle && sourceStride>0 && sourceStride<width)) return false;
    // Only visit output samples. RLE is sequential, so advance source rows
    // once and decode only those actually selected. Nearest neighbour keeps
    // palette indices intact. Scratch grows to the largest requested frame.
    static thread_local std::unique_ptr<unsigned char[]> storage;
    static thread_local size_t capacity;
    const size_t needed=size_t(h)*(rle ? 2*w+2 : w)+width+16;
    if (capacity<needed) {
        std::unique_ptr<unsigned char[]> next(new(std::nothrow) unsigned char[needed]);
        if (!next) return false;
        capacity=needed;
        storage=std::move(next);
    }
    auto* row=storage.get();
    auto* output=row+width;
    auto* dst=output;
    auto* src=static_cast<const unsigned char*>(pixels);
    int line=0,decoded=-1;
    auto span=[](const unsigned char* data) { return data[0]+(int(data[1])<<8); };
    for (int y=0;y<h;++y) {
        const int sy=(2*y+1)*height/(2*h);
        const auto* input=src;
        if (rle) {
            while (line<sy) {
                const int length=span(src);
                if (length<2) return false;
                src+=length;
                ++line;
            }
            if (decoded!=sy) {
                const int length=span(src);
                if (length<2) return false;
                int x=0;
                for (int p=2;p<length && x<width;) {
                    const auto value=src[p++];
                    if (value) row[x++]=value;
                    else {
                        if (p>=length) return false;
                        const int run=src[p++];
                        if (!run || run>width-x) return false;
                        std::memset(row+x,0,run);
                        x+=run;
                    }
                }
                if (x!=width) return false;
                decoded=sy;
            }
            input=row;
        } else input+=sy*(sourceStride>0 ? sourceStride : width);
        auto* start=dst;
        if (rle) dst+=2;
        int gap=0;
        auto flush=[&]() {
            if (gap) { *dst++=0; *dst++=static_cast<unsigned char>(gap); gap=0; }
        };
        for (int x=0;x<w;++x) {
            const auto value=input[(2*x+1)*width/(2*w)];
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
    return true;
}
