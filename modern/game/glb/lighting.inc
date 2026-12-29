// SPDX-License-Identifier: GPL-3.0-or-later
// Same scalar lighting model in the CPU compositor and resolve compute shader.
// Octahedral view normal, metallic in low nibble, roughness in high nibble.
#ifdef __cplusplus
using uint = unsigned;
#define GLB_PRECISE
#define GLB_SQRT std::sqrt
#define GLB_ABS std::abs
#else
#define GLB_PRECISE precise
#define GLB_SQRT sqrt
#define GLB_ABS abs
#endif
float glbPositive(float x) { return x>0 ? x : 0; }
int glbShade(uint nx, uint ny, uint mr, float lx, float ly, float lz,
             float hx, float hy, float hz)
{
    GLB_PRECISE float x=float(nx)-127.f, y=float(ny)-127.f;
    GLB_PRECISE float z=127.f-GLB_ABS(x)-GLB_ABS(y);
    if (z<0) {
        x+=x>=0 ? z : -z;
        y+=y>=0 ? z : -z;
    }
    GLB_PRECISE float inv=1.f/GLB_SQRT(x*x+y*y+z*z);
    GLB_PRECISE float nl=(x*lx+y*ly+z*lz)*inv;
    GLB_PRECISE float nh=glbPositive((x*hx+y*hy+z*hz)*inv);
    GLB_PRECISE float metal=float(mr&15)/15.f, rough=float(mr>>4)/15.f;
    GLB_PRECISE float gloss=1.f-rough;
    GLB_PRECISE float hi=nh*nh;
    hi=hi*hi;
    GLB_PRECISE float broad=hi*hi;
    hi=broad*broad;
    hi=hi*hi;
    hi=hi*hi;
    GLB_PRECISE float spec=(broad*rough+hi*gloss)*(4.f+16.f*metal+14.f*gloss);
    GLB_PRECISE float sky=glbPositive((y*.8660254f+z*.5f)*inv);
    GLB_PRECISE float value=9.f+4.f*sky+(11.f-5.f*metal)*glbPositive(nl)
        +metal*(6.f*sky-3.f)+(nl>0 ? spec : 0);
    return value>30.5f ? 31 : int(value+.5f);
}
#undef GLB_PRECISE
#undef GLB_SQRT
#undef GLB_ABS
