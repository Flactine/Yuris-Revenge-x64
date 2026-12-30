// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Only the opt-in offline stress build collects these counters. Increment at
// the actual D3D call site, not once per logical sprite or voxel.
#ifdef YR_ZEP_BENCHMARK
#include <cstdio>
namespace VxlBench {
#define YR_VXL_FIELDS(X) \
    X(commands) X(draws) X(raster_dispatch) X(dense_dispatch) X(dense_draws) X(shp_dispatch) X(shp_draws) X(effect_dispatch) X(shroud_dispatch) X(bloom_dispatch) \
    X(depth_dispatch) X(column_dispatch) X(reset_dispatch) X(shadow_dispatch) X(compose_dispatch) \
    X(filtered_dispatch) X(batch_dispatch) X(batch_slots) X(atlas_alloc_bytes) X(atlas_splits) X(rle_splits) X(aa_splits) X(chrono_splits) X(warp_splits) \
    X(projection_ranges) X(projection_slots) X(projection_clear_bytes) X(projection_skipped_bytes) X(queue_hits) X(queue_misses) X(snapshot_bytes) X(shared_model_bytes) \
    X(queue_compare_bytes) X(model_hits) X(model_misses) X(model_compare_bytes) X(model_upload_bytes) \
    X(body_mask) X(turret_mask) X(light_upload_bytes) X(constant_upload_bytes) \
    X(baked_hits) X(baked_misses) X(bake_us) X(bake_attempts) X(bake_limit_hits) X(baked_upload_bytes) X(baked_parts) X(baked_mixed) X(pose_hits) X(pose_misses) X(pose_bypass) X(gpu_samples) X(gpu_scene_us) X(gpu_projection_us) X(gpu_raster_us) X(gpu_bloom_us) \
    X(terrain_dispatch) X(terrain_draws) X(terrain_replays) X(gpu_terrain_us) X(gpu_incomplete) X(gpu_new_queries) X(pose_setup_us) \
    X(present_battle) X(present_extra) X(prev_pending) X(prev_ready) X(older_pending) X(older_ready) X(gpu_vehicle_us) X(gpu_sprite_us) X(interleaved_draws) X(hud_dispatch) X(hud_draws) X(gpu_hud_us) X(gpu_composite_us) X(gpu_smaa_us) \
    X(present_call_us) X(gpu_capture_us) X(gpu_resolve_us) X(bloom_groups) X(bloom_full_groups) \
    X(color_scene) X(color_high) X(color_software) X(color_table_upload_bytes) X(color_planes_peak_bytes) \
    X(video_local_samples) X(video_local_bytes) X(video_shared_samples) X(video_shared_bytes) \
    X(world_sealed) X(world_copy_bytes) X(overlay_unlocked) X(overlay_copy_bytes) X(overlay_fallback) X(overlay_retry) \
    X(world_revoked) X(world_abandoned) X(bins_staged) X(bins_ready) X(bins_late) X(bins_changed) \
    X(sidebar_refresh) X(sidebar_materialized) X(overlay_staged) X(cursor_latched) X(uncapped_wait) X(uncapped_present) \
    X(overlap_started) X(overlap_completed) X(overlap_discarded) X(overlap_busy) X(overlap_join_us) X(overlap_work_us) X(overlap_schedule_us) X(overlap_before_join_us) \
    X(color_full_untracked) X(color_full_unretained) X(color_full_exposed) X(color_full_base_changed) \
    X(world_color_delta) X(world_color_seed) X(world_color_no_previous) X(world_color_owner_changed) \
    X(world_color_revision_miss) X(world_color_target_changed) X(world_color_scroll) X(world_color_full_damage)
struct Counters {
#define YR_FIELD(name) unsigned long long name{};
    YR_VXL_FIELDS(YR_FIELD)
#undef YR_FIELD
    void Merge(const Counters& other) noexcept {
        // Worker timings and event counts add; the allocation high-water
        // mark remains a peak across both producers.
        const auto planes_peak = color_planes_peak_bytes > other.color_planes_peak_bytes
            ? color_planes_peak_bytes : other.color_planes_peak_bytes;
#define YR_MERGE(name) name += other.name;
        YR_VXL_FIELDS(YR_MERGE)
#undef YR_MERGE
        color_planes_peak_bytes = planes_peak;
    }
    static void Header(FILE* file) {
#define YR_LABEL(name) "," #name
        std::fputs("tick" YR_VXL_FIELDS(YR_LABEL) "\n",file);
#undef YR_LABEL
    }
    void Write(FILE* file, int tick) const {
        std::fprintf(file, "%d",tick);
#define YR_VALUE(name) std::fprintf(file,",%llu",name);
        YR_VXL_FIELDS(YR_VALUE)
#undef YR_VALUE
        std::fputc('\n',file);
    }
};
#undef YR_VXL_FIELDS
inline thread_local Counters* current{};
// Only live during the measured part of a validated, offline benchmark.
// Keep the game's speed settings and the local battle rendering path intact.
inline thread_local bool uncapped{};
inline bool Uncapped() noexcept { return current && uncapped; }
}
#define YR_VXL_ADD(field,value) do { if (::VxlBench::current) ::VxlBench::current->field += (value); } while (false)
#else
#define YR_VXL_ADD(field,value) ((void)0)
#endif
