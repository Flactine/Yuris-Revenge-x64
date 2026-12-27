// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

// Optional, local presentation only. Query ABI 1 in connect. Neither service
// grants access to a device, a swap chain, gameplay objects or unfiltered pixels.
#define YR_RENDER_DEVICE_SERVICE "yr.render.device"
#define YR_RENDER_PASS_SERVICE "yr.render.pass"
#define YR_RENDER_MAX_DXBC_BYTES 262144u
#define YR_RENDER_PARAMETER_WORDS 32u
#define YR_RENDER_MAX_PASSES 4u

#pragma pack(push, 8)
enum {
    YR_RENDER_DX11 = 1u, YR_RENDER_VISIBLE_WORLD = 2u, YR_RENDER_WARP = 4u,
    // Optional inputs. Request these bits in YR_RenderPassDescV1::inputs.
    YR_RENDER_TILE_GEOMETRY = 8u, YR_RENDER_BUILDING_HEIGHT = 16u,
    YR_RENDER_LOCAL_LIGHT = 32u,
    // Expanded surface inputs also allow native high colour. Request LIGHT
    // with SHADOWED_LIGHT. No raw light coordinates cross the interface.
    YR_RENDER_SURFACES = 64u, YR_RENDER_SHADOWED_LIGHT = 128u
};
enum {
    YR_RENDER_WATER = 1u, YR_RENDER_GROUND = 2u, YR_RENDER_CLOUDS = 4u,
    YR_RENDER_DAYLIGHT = 8u,
    YR_RENDER_THEATER_SHIFT = 8u, YR_RENDER_THEATER_MASK = 0xff00u
};
enum {
    YR_RENDER_UNKNOWN_THEATER = 0, YR_RENDER_TEMPERATE = 1, YR_RENDER_SNOW = 2,
    YR_RENDER_URBAN = 3, YR_RENDER_DESERT = 4, YR_RENDER_NEW_URBAN = 5, YR_RENDER_LUNAR = 6
};
// Material classes of final, visible receivers only. Zero means no sample.
// No object identity or tactical sorting Z. Geometry is receiver-specific.
enum {
    YR_RECEIVER_NONE = 0, YR_RECEIVER_LAND = 1, YR_RECEIVER_SOIL = 2,
    YR_RECEIVER_SHORE = 3, YR_RECEIVER_WATER = 4, YR_RECEIVER_COASTAL_WATER = 5,
    YR_RECEIVER_SPRITE = 6, YR_RECEIVER_VOXEL = 7, YR_RECEIVER_BUILDING = 8,
    YR_RECEIVER_BRIDGE = 9
};
enum {
    YR_RENDER_UNKNOWN = 0, YR_RENDER_PENDING = 1, YR_RENDER_SUBMITTED = 2,
    YR_RENDER_SKIPPED = 3, YR_RENDER_BAD_SHADER = 4,
    YR_RENDER_RESOURCE_FAILURE = 5, YR_RENDER_CALLBACK_FAILURE = 6
};

typedef struct YR_RenderDeviceInfoV1 {
    uint32_t struct_size;
    uint32_t capabilities;     // Zero until a presenter is ready.
    uint64_t generation;       // Changes on device replacement. Zero if absent.
} YR_RenderDeviceInfoV1;

typedef struct YR_RenderDeviceV1 {
    uint32_t struct_size;
    // Initialize out->struct_size. One consistent value snapshot, 1 on success.
    int32_t (__cdecl *read)(YR_RenderDeviceInfoV1* out);
} YR_RenderDeviceV1;

typedef struct YR_RenderFrameV1 {
    uint32_t struct_size;
    uint32_t tick;             // Simulation frame. Multiple submissions may share a tick.
    uint64_t scenario;         // New generation after scenario replacement.
    YR_RenderDeviceInfoV1 device;
    uint32_t width, height;    // Source plane, before zoom, camera shake and HUD.
    uint32_t left, top, right, bottom; // Half-open source battle rectangle.
    int32_t origin_x, origin_y; // Add to source pixel for projected world coordinates.
    uint32_t screen_width, screen_height; // Logical battlefield before letterboxing.
    uint32_t native_effects;
    uint32_t daylight_rgb;     // 0xRRGGBB, white when grading is disabled.
    float sun_ray_x, sun_ray_y, sunlight, cloud_seconds;
} YR_RenderFrameV1;

typedef struct YR_RenderParametersV1 {
    uint32_t words[YR_RENDER_PARAMETER_WORDS];
} YR_RenderParametersV1;

// Called synchronously on the game thread for new world publications only.
// Both pointers expire on return. Return 1 to run, 0 to leave this frame alone.
// Parameters start at zero. No reentry, rendering calls, gameplay writes or RNG.
typedef int32_t (__cdecl *YR_PrepareRenderV1)(void* user, const YR_RenderFrameV1* frame,
    YR_RenderParametersV1* parameters);

typedef struct YR_RenderPassDescV1 {
    uint32_t struct_size;
    uint32_t byte_count;
    const void* bytecode;    // Trusted precompiled cs_5_0 DXBC. Copied during install.
    uint64_t key;            // Nonzero unique provider key. Ascending order, independent of load order.
    YR_PrepareRenderV1 prepare; // Optional. NULL runs with zero parameters.
    void* user;
    uint32_t inputs;        // Union across active passes. Zero for colour and class only.
    uint32_t reserved;      // Must be zero.
} YR_RenderPassDescV1;

typedef struct YR_RenderPassV1 {
    uint32_t struct_size;
    // Game thread only. Install during connect, at most one pass per extension.
    // Returns a nonzero handle, or zero on rejection. Device validation is deferred.
    uint64_t (__cdecl *install)(const YR_RenderPassDescV1* desc);
    // Retire outside callbacks. All passes are revoked before ANY disconnect,
    // including failed connects. Do not call these functions in disconnect.
    int32_t (__cdecl *remove)(uint64_t handle);
    // Last asynchronous submission result, not a GPU completion fence.
    uint32_t (__cdecl *status)(uint64_t handle);
} YR_RenderPassV1;
#pragma pack(pop)
