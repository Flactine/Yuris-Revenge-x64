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
    YR_RENDER_DAYLIGHT = 8u, YR_RENDER_IMPACTS = 16u,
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
    uint32_t reserved;      // Zero unless YR_RENDER_REGIONAL. See YR_RenderMargins.
} YR_RenderPassDescV1;

// Optional promise, not a device capability or a new input plane. Each
// thread addresses YR_SourcePixel(id) in render_pass.inc and only reads
// and writes that pixel. Never inspect adjacent texels or group state.
// The host may dispatch isolated 16x8 pages. Without this flag the original
// source-coordinate dispatch is retained. Older hosts reject unknown flags,
// so retry installation without it. The DXBC works in either mode.
#define YR_RENDER_PIXEL_LOCAL 1024u

// Optional alternative for a bounded neighbourhood. Store the maximum input
// reach in desc.reserved in source pixels, including all modes and all taps.
// Absolute coordinates come from YR_SourcePixel(id), with numthreads(8,8,1).
// Groups keep their original 8x8 alignment, but order and id.z are private.
// Each thread may write only its own output. Results must be deterministic
// given the sealed parameters and visible input within these margins.
// Use neither replay flag for unbounded reads. On older hosts retry the
// SAME descriptor with this bit removed and reserved restored to zero.
#define YR_RENDER_REGIONAL 2048u
static inline uint32_t YR_RenderMargins(uint8_t left, uint8_t top, uint8_t right, uint8_t bottom)
{
    return left | ((uint32_t)top << 8) | ((uint32_t)right << 16) | ((uint32_t)bottom << 24);
}

// Optional extended descriptor. Set pass.struct_size to sizeof the full
// structure and include YR_RENDER_SEASONAL_ART in pass.inputs. An older host
// rejects this bit: retry with the ordinary 48-byte descriptor. Not a GPU
// input. Only one active provider. No object or map data flows to the DLL.
// Snow-theater buildings completed during play begin at zero. The host copies
// the periodic rates (0..255 per simulation tick) at install. A unit rate of
// 255 for full_ticks ticks reaches native winter art. Zero holds the level.
#define YR_RENDER_SEASONAL_ART 256u
#define YR_RENDER_MAX_SEASON_TICKS 65536u
typedef struct YR_SeasonalRenderPassV1 {
    YR_RenderPassDescV1 pass;
    uint32_t period;
    uint32_t full_ticks;
    const uint8_t* rates;
} YR_SeasonalRenderPassV1;

// Optional Home weather tab. Combine this bit with SEASONAL_ART only if
// accumulation starts enabled. Keep the ordinary pass as the first member.
// All operations run on the game thread. The host never calls a DLL from
// the GPU thread or retains a curve belonging to the DLL.
#define YR_RENDER_WEATHER_PANEL 512u
enum {
    YR_WEATHER_AUTO, YR_WEATHER_CLEAR, YR_WEATHER_DRIZZLE, YR_WEATHER_RAIN, YR_WEATHER_STORM,
    YR_WEATHER_AFTER_RAIN, YR_WEATHER_SHOWCASE, YR_WEATHER_SNOWFALL, YR_WEATHER_MODES
};
enum {
    YR_WEATHER_PRECIPITATION = 1u, YR_WEATHER_SPLASHES = 2u,
    YR_WEATHER_WETNESS = 4u, YR_WEATHER_REFLECTIONS = 8u,
    YR_WEATHER_SNOW_COVER = 16u, YR_WEATHER_BUILDING_SNOW = 32u,
    YR_WEATHER_LIGHTNING = 64u, YR_WEATHER_THUNDER = 128u,
    YR_WEATHER_RICOCHETS = 256u, YR_WEATHER_BLOOD = 512u,
    YR_WEATHER_FLAGS = 1023u
};
typedef struct YR_WeatherOptionsV1 {
    uint32_t mode, flags, full_ticks, available; // available is a read-only flag mask
} YR_WeatherOptionsV1;
typedef struct YR_WeatherPlanV1 {
    uint32_t inputs, period; // GPU inputs only. Period zero restores native building art.
    const uint8_t* rates;   // valid until the next callback
} YR_WeatherPlanV1;
enum { YR_WEATHER_PREVIEW, YR_WEATHER_APPLY };
// PREVIEW fills plan without changing current settings. APPLY commits the
// validated preview. The host persists edits to ra2md.ini. Return 1 on success.
typedef int32_t (__cdecl *YR_WeatherControlV1)(void* user, uint32_t operation,
    const YR_WeatherOptionsV1* options, YR_WeatherPlanV1* plan);
// Evaluated before native scene lighting. This is a visual transmittance,
// not a modification of the game clock. Use a nonzero strike_tick only
// during a visible flash. Thunder is local and requires a submitted flash.
typedef struct YR_AtmosphereV1 {
    float direct_light; // 0..1, applies to sun, surface glare and shadows
    uint32_t storm, strike_tick, distance_metres;
} YR_AtmosphereV1;
typedef int32_t (__cdecl *YR_AtmosphereQueryV1)(void* user, uint32_t tick,
    uint32_t theater, YR_AtmosphereV1* result);

// Optional impact prepass. One group per visible event, b3 contains
// YR_ImpactV1[128]. Write straight ARGB with InterlockedMax to the cleared
// pass output. The regular pass may then read its own pixel. No DLL gets
// an object address, damage amount, attacker position or hidden event.
enum { YR_IMPACT_RICOCHET = 1u, YR_IMPACT_BLOOD = 2u, YR_MAX_IMPACTS = 128u };
typedef struct YR_ImpactV1 {
    int32_t x, y; // projected world pixels, subtract YR_Origin
    float dx, dy; // projected incoming unit vector
    uint32_t tick, seed, kind, intensity;
} YR_ImpactV1;
typedef struct YR_WeatherRenderPassV1 {
    YR_SeasonalRenderPassV1 season;
    YR_WeatherOptionsV1 options;
    YR_WeatherControlV1 control;
    const char* section; // copied on install, 1..31 ASCII letters/digits, '_' or '-'
    YR_AtmosphereQueryV1 atmosphere; // optional
    const void* impact_bytecode; // optional cs_5_0, copied on install
    const char* ricochet_weapons; // comma-separated weapon IDs, up to 16383 bytes
    uint32_t impact_bytes, reserved;
} YR_WeatherRenderPassV1;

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
