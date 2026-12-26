// SPDX-License-Identifier: GPL-3.0-or-later
#include <yrpp_c.h>
#include <stddef.h>
#include <stdio.h>

_Static_assert(sizeof(void*) == 8, "x64 required");
_Static_assert(sizeof(YR_ServicesV1) == 32, "registry layout");
_Static_assert(sizeof(YR_RenderDeviceInfoV1) == 16, "device snapshot");
_Static_assert(sizeof(YR_RenderFrameV1) == 96 && offsetof(YR_RenderFrameV1, device) == 16 &&
    offsetof(YR_RenderFrameV1, width) == 32 && offsetof(YR_RenderFrameV1, right) == 48 &&
    offsetof(YR_RenderFrameV1, screen_width) == 64 && offsetof(YR_RenderFrameV1, sun_ray_x) == 80,
    "render_pass.inc b0");
_Static_assert(sizeof(YR_RenderParametersV1) == 128, "render_pass.inc b1");
_Static_assert(sizeof(YR_RenderPassDescV1) == 48 && offsetof(YR_RenderPassDescV1, inputs) == 40,
    "render pass descriptor");

int main(void) {
    const char* service;
    puts("table\tservice\tabi\tsize\talign\tmember\toffset\tbytes");
#define YRPP_TABLE(T,Id,Role,Base,Sized,Versioned) \
    service=Id; \
    printf("%s\t%s\t1\t%zu\t%zu\t-\t0\t%zu\n",#T,service,sizeof(T),_Alignof(T),sizeof(Base));
#define YRPP_MEMBER(T,F) \
    printf("%s\t%s\t1\t%zu\t%zu\t%s\t%zu\t%zu\n",#T,service,sizeof(T),_Alignof(T), \
        #F,offsetof(T,F),sizeof(((T*)0)->F));
#include <yrpp_contracts.inc>
#undef YRPP_MEMBER
#undef YRPP_TABLE
    return 0;
}
