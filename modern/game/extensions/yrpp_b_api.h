// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scenario_commands_api.h"
#define YR_B_EVENTS_SERVICE "yr.b.events"
#define YR_B_OPERATIONS_SERVICE "yr.b.operations"
#define YR_B3_ART_V1 1
#ifdef __cplusplus
extern "C" {
#endif
#pragma pack(push, 8)
// Game thread only. For ABI 1 require sizeof(table), version 1 and the
// callbacks used. All pointers in a call are borrowed until it returns.
enum {
    YR_B_CREATE=1, YR_B_FLIGHT, YR_B_LOST, YR_B_COLLISION, YR_B_DETONATE, YR_B_RETIRE,
    YR_B_THREAT, YR_B_ELIGIBLE, YR_B_SIGHT, YR_B_WEAPON,
    YR_B_DAMAGE, YR_B_DAMAGED, YR_B_HIT, YR_B_AREA, YR_B_ARMOR,
    YR_B_SPAWN, YR_B_UPDATE, YR_B_DESTROY, YR_B_LAUNCH, YR_B_DELIVERED,
    YR_B_NODE, YR_B_BUDGET, YR_B_SUPPORT, YR_B_PRODUCTION, YR_B_ORDER_RESULT,
    YR_B_JOIN, YR_B_LEAVE, YR_B_SCRIPT, YR_B_ANIM_ACTION, YR_B_BUILD_ACTION,
    YR_B_EFFECT, YR_B_SCENARIO, YR_B_TERRAIN, YR_B_SCAN_DELAY,
    YR_B_CHILD, YR_B_DRIFT, YR_B_ATTRIBUTION,
    // Local presentation only. No commands, RNG or changes to simulation.
    YR_B_DRAW, YR_B_PALETTE, YR_B_OVERLAY, YR_B_BEAM, YR_B_RADAR,
    YR_B_BRIEFING, YR_B_KEY, YR_B_FOG, YR_B_REDRAW, YR_B_SOUND, YR_B_LIGHT,
    YR_B_WEATHER,
    YR_B_QUEUE_BEGIN, YR_B_QUEUE_CANCEL, YR_B_QUEUE_PLACE, YR_B_QUEUE_PAUSE, YR_B_QUEUE_RESULT,
    YR_B_STEP, YR_B_SURVIVE, YR_B_SALE, YR_B_LAUNCH_CHECK, YR_B_LAUNCH_RESULT,
    YR_B_PATH, YR_B_GRAVITY, YR_B_OBSTACLE, YR_B_SCATTER, YR_B_CLUSTER, YR_B_SHRAPNEL,
    YR_B_PARTICLE_MOVE, YR_B_SYSTEM_MOVE, YR_B_ANIM_DAMAGE, YR_B_ANIM_WATER,
    YR_B_ACTION, YR_B_CONDITION, YR_B_UNLINK, YR_B_LINK, YR_B_LAYER, YR_B_RESOURCE, YR_B_CRATER, YR_B_ADMIT, YR_B_RECRUIT,
    YR_B_VOXEL, YR_B_SHP, YR_B_SHADOW, YR_B_INSIGNIA, YR_B_SPRITE, YR_B_VISIBLE,
    YR_B_AUDIO, YR_B_VIEW, YR_B_CAMPAIGN, YR_B_RENDER, YR_B_VOXEL_PALETTE, YR_B_ARCS, YR_B_LASER_COLOR,
    YR_B_SW_ELIGIBLE, YR_B_BASENODE_FAILED, YR_B_SCAN, YR_B_FIRE_ALLOWED, YR_B_TEAM_DELAY,
    YR_B_ORDNANCE, YR_B_RECEIPT, YR_B_VOICE, YR_B_MINIMAP, YR_B_SEED,
    YR_B_BREAK_ANIM, YR_B_BREAK_SOUND, YR_B_SEQUENCE, YR_B_AMBIENT,
    YR_B_TRACK_BEAM, YR_B_BOLT_PLOTS, YR_B_INSTANT, YR_B_SPREAD,
    YR_B_DRIFT_LIMIT, YR_B_REAIM, YR_B_FUSE, YR_B_DISK_RADIUS, YR_B_SHADOW_LAYERS,
    YR_B_KILL, YR_B_READY_VOICE, YR_B_POINTER, YR_B_REPAIR_ENTRY, YR_B_NATURAL, YR_B_CELL_PULSE, YR_B_PART_SHADOW, YR_B_LINE_CHECK, YR_B_LINE_CHANGE, YR_B_ALERT, YR_B_AIM, YR_B_INITIAL, YR_B_RAY, YR_B_LOAD_SETTINGS, YR_B_SUCCESSORS, YR_B_SUCCESSOR_RESULT, YR_B_ALERT_PREVIEW, YR_B_ALPHA, YR_B_PITCH, YR_B_OFFER, YR_B_OFFER_RESULT, YR_B_SITE, YR_B_NODE_MATCH, YR_B_UPGRADE_NODE, YR_B_TINT, YR_B_WEAPON_POINT, YR_B_TERMINAL, YR_B_TRIGGER_WEIGHT, YR_B_SITE_CHECK, YR_B_AREA_VIEW, YR_B_DROP_PLANE, YR_B_SIGNED_ARMOR, YR_B_REMEMBER_RADAR, YR_B_PATROL, YR_B_SCAN_INITIAL, YR_B_RECRUIT_CHECK, YR_B_SECONDARY, YR_B_HOME, YR_B_FRAGMENT, YR_B_DISPERSION,
    YR_B_VOLLEY, YR_B_ANIM_SYSTEM, YR_B_CHUTE, YR_B_ROCKET, YR_B_WAKE, YR_B_RECRUIT_MATCH,
    YR_B_REVEAL_RADIUS, YR_B_SIGHT_SHARE,
    YR_B_ANCHOR, YR_B_ANIM_HIT, YR_B_ANIM_DRAW, YR_B_INVOKER,
    YR_B_KEEP_ANIM, YR_B_EXTEND_FRAME,
    YR_B_LAYER_CHANGE, YR_B_LAYER_RESULT,
    YR_B_LAYER_INPUT, YR_B_LAYER_COMMIT, YR_B_MOTION, YR_B_PIVOT, YR_B_MOTION_PLAN, YR_B_MOTION_RESULT, YR_B_KEY_RESULT, YR_B_RADAR_ORIGIN,
    YR_B_BEACON_KEY, YR_B_BEACON_SLOT, YR_B_SIDEBAR_WHEEL, YR_B_KEY_RELEASE, YR_B_RELOAD_DURATION,
    YR_B_SPREAD_AMMO, YR_B_IMPACT_AMMO,
    YR_B_GUARD_MODE, YR_B_FALLBACK, YR_B_SPLIT_TARGETS, YR_B_PARALLEL_LINE,
    YR_B_WATER_SEQUENCE, YR_B_INFANTRY_RATE, YR_B_SPARKLES, YR_B_FLASH, YR_B_NOTICE,
    YR_B_SW_PLAN, YR_B_SW_PLAN_RESULT, YR_B_SUPER_DEPENDENCY, YR_B_SUPER_CYCLE,
    YR_B_PULSE_SLOT, YR_B_PULSE_RESULT, YR_B_SW_BLOCK,
    YR_B_ORE_THRESHOLD, YR_B_ORE_COLOR, YR_B_ORE_RAMP, YR_B_TERRAIN_CYCLE, YR_B_SOW,
    YR_B_CRUMBLE, YR_B_CRUMBLE_SOUND, YR_B_UNIT_ART, YR_B_BADGE, YR_B_SEQUENCE_RATE, YR_B_COLORIZE,
    YR_B_BOLT_STYLE, YR_B_RANK_EFFECT, YR_B_TRAILER_DELAY,
    YR_B_TURRET_FRAME, YR_B_TURRET_IMAGE, YR_B_BADGE_POSITION, YR_B_DEFAULT_VISUAL,
    YR_B_BOMB_CENTER, YR_B_BOMB_MARKER, YR_B_RECOIL, YR_B_ROCK,
    YR_B_LIGHT_STYLE, YR_B_RING, YR_B_WEAPON_TIME,
    YR_B_IMPACT_STYLE, YR_B_DEBRIS_IMPACT, YR_B_EXTRA_SHADOW,
    YR_B_BURST_CONTROL, YR_B_VISUAL_ENDPOINT, YR_B_UI_OPTION, YR_B_HIT_POLICY, YR_B_MARKER, YR_B_ECONOMY, YR_B_SCHEDULE,
    YR_B_STANCE, YR_B_CLICK, YR_B_GRIND_AUDIO, YR_B_SETTLED, YR_B_FIELD_AMMO, YR_B_LAND_SITE, YR_B_BLAST_SHAPE, YR_B_MAP_IMPACT,
    // Selection underlay is a local marker notification (kind 0, no details).
    // WIDGET_PICK kind 1: position is the released pixel.
    // Widget release accepts the first 1 with a registered target, rechecked
    // by the caller. Neither grants access to simulation commands.
    YR_B_UNDERLAY, YR_B_WIDGET_PICK,
    // Controller, owner, type_index, instance=step, position.x=captive count.
    // Particle -2 keeps native, -1 disables. RENDER.type_index is the
    // targeted superweapon or -1.
    // Synchronized kinds 1..5: step, delay, damage, particle, count. Sound is local.
    YR_B_OVERLOAD, YR_B_OVERLOAD_SOUND,
    // Synchronized scene choices. Zero subscription handle on older hosts.
    YR_B_EXPIRY_FX, YR_B_DEATH_ART, YR_B_DEPLOY_ART,
    // Attached art is synchronized. Air draw is local presentation only.
    YR_B_ATTACHED_ART, YR_B_AIR_DRAW,
    YR_B_MUZZLE, YR_B_DISTANCE, YR_B_AREA_POINT,
    // Read-only synchronized notifications. DETONATION once for each
    // eligible target, RECEIVE on each accepted non-forced damage call.
    // position=blast center or victim. original and hit_policy.amount are
    // incoming, before absorption. Use DAMAGED / SETTLED for final deltas.
    // hit_policy supplies warhead, distance, victim, health and maximum.
    // instance >= 0 with YR_B_TIMING_FACTS supplies raw nonzero armor
    // effectiveness (before damage rounding), warping and the type's voxel
    // flag. Never infer these from client assets. Older hosts set -1.
    YR_B_TARGET_TIMING,
    YR_B_SPECIAL_RULE, YR_B_POD_RULE,
    // Local icon override. Kind 0 missing icon, 1..4 overlay, 5 selection.
    // Return 1, shape_file borrowed until the next callback, count=frame.
    // Layers 2..4 with position.z=1 accept dx=1 for a separate palette
    // query: kind 6, position.z=original layer, same type, owner and flags.
    // Return palette_file (basename.pal), count=0. Never write both aliases.
    YR_B_CAMEO,
    // Once per eligible explosion with burrowed candidates. Same input
    // as BLAST_SHAPE. 0 skips, 1 uses xyz distance, 2 uses xy distance.
    YR_B_BLAST_DEPTH,
    // PRE_FIRE: flags bit 16 is direct-shot lane 1, explicit native action is
    // lane 0. kind 14 pending, 15 complete, 16 retire a changed binding.
    YR_B_ROTATION, YR_B_MOUNT_DRAW, YR_B_PRE_FIRE,
    // PROTECTION: kind 1 iron curtain, 2 force shield. hit_policy supplies
    // warhead, amount and victim. instance 0 impact, 1 receive. Return
    // -1 to block even healing, 0 native, 1 bypass this protection only.
    YR_B_PROTECTION,
    // TEMPORAL_STEP: each attacker's unmodified contribution before
    // helpers. kind=slot, instance=weapon, type_index=warhead.
    // Select multiplier and/or armor calculation, not a final group total.
    YR_B_TEMPORAL_STEP,
    YR_B_ART_LOCAL, YR_B_SMUDGE_STAMP,
    // TOOLTIP: local text for owner, instance=RTTI, type_index=type,
    // position.x=selected, y=locked. SET 1, count=1..512 UTF-16 units.
    YR_B_TOOLTIP, YR_B_DELIVERY,
    YR_B_HIT_RELEASE, YR_B_PARASITE_EXIT,
    // HIT_CHANGE: first eligible target after release. actor=attacker,
    // target=victim, owner=source house, type_index=warhead. hit_policy
    // carries victim house, warhead name and damage. kind 1: SET 1 to
    // capture or 2 for permanent mind control. kind 2: optional ring
    // animation index. kind 3: same-category mobile type index after
    // capture. For 2 and 3, -1 is absent. instance=current type index.
    YR_B_HIT_CHANGE,
    // HIT_CREDITS: signed amount for owner. kind 1 checks affordability
    // only, 2 settles once at detonation. type_index=warhead, actor=firer,
    // hit_policy.warhead=name. POSTED broadcasts actual signed delta
    // (original) and requested amount (hit_policy.amount), position=impact.
    YR_B_HIT_CREDITS, YR_B_HIT_POSTED,
    // TRIGGER_PLAN: after shot, confirmed kill, surviving damage or impact.
    // actor=source, target=original victim (may have expired), owner=firing
    // house. kind=YR_B_AFTER_*. Position is shooter, victim or impact.
    // SET/STOP with actions as ORDNANCE. STOP + REQUEST_ROLLS, null
    // actions and count 1..32 draws once, then re-enters only that listener
    // with current=ROLLS_READY. Borrowed samples expire on callback return.
    // Invalid second reply or PASS ends this trigger. TRIGGER_RESULT
    // broadcasts data.ordnance with status/result/ordinal per action.
    YR_B_TRIGGER_PLAN, YR_B_TRIGGER_RESULT,
    // PROVOKE: actor=victim, target=attacker, instance=human owner,
    // type_index=warhead ID, hit_policy.warhead=name. 0 suppresses only
    // the specified response. AUTO_STRUCTURE: actor=searcher, target=
    // non-threatening structure, type_index=weapon ID, instance=human owner. -1 native, 0 exclude, 1 allow.
    YR_B_PROVOKE, YR_B_AUTO_STRUCTURE,
    // SEARCH uses native candidates only. Missing or out-of-range replies
    // retain the original. RANGE: instance=control (0,1,2), original=final
    // guard range, return leptons 0..map width. ZONE: only on mismatch,
    // 0 reject, 1 any, 2 test nearby firing position. REQUEST: SET flags
    // 1 score, 2 include reverse fire error, 4 include forward range test.
    // BONUS: signed addition to native threat. FINAL: SET nonnegative score
    // before coordinated fire ranking, 0 vetoes. Directions clockwise,
    // north=0, one turn=65536. Type index is the weapon ID or -1.
    YR_B_SEARCH,
    // CONTROL_CHANGE broadcasts committed LINK / MOVE / UNLINK. Actor=
    // controller, target=subject, owner=controller house, type_index=source
    // warhead ID or -1. Original owner and previous controller survive a
    // same-house MOVE. Persist only saved identities via the save service.
    // CONTROL_RULE: ACQUIRE / RETURN_FIRE veto (0) only against controlled
    // targets. Actor=searcher, previous=current controller. RESET (default
    // deny) allows a mobile type conversion with only control manager changes.
    // Actor=holder, type_index=next type, instance=prior type, original=0.
    YR_B_CONTROL_CHANGE, YR_B_CONTROL_RULE,
    // CONTROL_BUDGET for ordinary finite managers with more than one
    // slot. Actor=controller, target=candidate (null for FULL). Existing
    // control count and native capacity in data.control. SET 1 to use
    // weights, 2 also permits replacing oldest victims on capture only.
    // dx=current total (zero iff empty), dy=positive candidate cost or
    // minimum cost for FULL. Use private saved links, rebind on restore,
    // retire on UNLINK / LOST, and move on MOVE. LOST is a post-removal
    // CONTROL_CHANGE, target may already be expired. Never retain pointers.
    YR_B_CONTROL_BUDGET,
    YR_B_WORLD_HIT,
    // Post-write notification from Assign_Target. actor=issuer, target
    // is zero for null/non-Techno. kind distinguishes null (0) from a
    // non-null native target (1). Drop any earlier ownership of this order.
    YR_B_TARGET_WRITE,
    // BEFORE_HIT data.trigger_plan on a loaded carrier. instance=seat
    // count. Optional REQUEST_ROLLS as for TRIGGER_PLAN, without reuse.
    // selection is an array in read_seats order, count=instance, zero
    // reference skips a seat. DAMAGE uses signed dx, FATAL uses native
    // maximum strength and forced damage. Host supplies owner and distance.
    YR_B_SEAT_HIT,
    // Positive RadLevel at projectile detonation, before site creation
    // or accumulation. First SET/STOP 1 owns this emission. FALLBACK
    // keeps native behavior. Site identity, persistence, scheduling and
    // per-foundation hit limits belong to the provider.
    YR_B_FIELD_EMIT,
    // Direct projectile contact. instance=interceptor id, kind=incoming
    // projectile id, type_index=interceptor projectile type. The two
    // flight records are borrowed until return. PASS keeps native impact.
    // CLAIM consumes this contact. REARM also changes weapon (dx=index,
    // dy=final signed damage). REPLACE also changes type and max speed.
    // To retire/detonate the incoming shot, reply at its own FLIGHT.
    // A negative original supplies ~original hit points AFTER this strike
    // (zero for an unarmored round). Zero preserves the legacy contract.
    // Set count=TRACK to commit that result, OR FINISH for retirement.
    // REARM/REPLACE can request the resolved weapon's DAMAGE instead of
    // dy, with ADD to accumulate it on the incoming payload.
    YR_B_INTERCEPT,
    // Positive spread: INTERCEPT_AREA runs first with no incoming.
    // Submit tracked candidates in strictly ascending registration order
    // via projectiles/count. SET 1 consumes impact, 2 also runs native
    // impact. All keys validated before any INTERCEPT, out-of-range and
    // spawned secondary animations excluded. PASS tries direct contact.
    YR_B_INTERCEPT_AREA,
    // Final ordinary shot damage before selecting disk or projectile.
    // instance=weapon slot, type_index=weapon id. Original/current are
    // signed. INT32_MIN is never accepted.
    YR_B_SHOT_DAMAGE,
    // Optional profile during a locomotor-warhead link, before turning.
    // type_index=warhead id. SET 1 with a complete borrowed jet profile.
    YR_B_JET_PROFILE,
    // AI target after native constraints. SET 1 proposes cell dx,dy
    // subject to the normal eligibility and coverage tests. SET -1 vetoes.
    // at() uses YR_TECHNO_* and is valid only during this callback.
    YR_B_SW_PICK,
    // AIR_EDGE: kind=0 entry, 1 retreat. position=reference cell or
    // (-1,-1). data.edge.default_edge=0..3. SET 1 explicit edge dx,
    // SET 2 random edge, SET 3 closest with +/-dx synchronized scatter.
    YR_B_AIR_EDGE,
    // FALL_DAMAGE before forced landing damage, original=current HP.
    // Since protocol 0x64050082: legal landings without a parachute
    // only. water covers unbridged water or beach. Illegal placements
    // cannot be rescued here. SET nonnegative damage; zero suppresses it.
    YR_B_FALL_DAMAGE,
    // DEATH_GATE: actor=victim, target=optional killer/crusher. SET 0/1.
    // DEATH_LOADOUT: same context. SET 1 and dx=weapon index. Optional
    // owner is the credited house and target the saved invoker reference.
    // Invalidated or captured invokers lose only unit credit.
    YR_B_DEATH_GATE,YR_B_DEATH_LOADOUT,
    // Opt in via YR_AttachRuleV1.discard |= YR_B_WATCH_LAYER.
    // Committed evaluations only, after timers and native discard tests.
    // actor=recipient, target=live invoker, kind=YR_AE_* event or 0.
    // SET 1 discards using the layer's existing recreate delay.
    YR_B_LAYER_POLICY,
    // After successful atomic transfer only. actor=old recipient,
    // target=new recipient. instance=first appended index, kind=count.
    // Read the committed range using effect_layer. No reply is consumed.
    YR_B_LAYER_MOVED,
    // Optional proposal at native settlement. Defaults are the proposed
    // points, due frame and hull damage. SET 1 with dx=points, dy=due,
    // count=hull damage (zero for recovery), all checked together.
    YR_B_SHIELD_PLAN,
    // Descent edges. actor=foot, kind=1 after successful drop, 0 at
    // landing/cancellation. Keep saved refs in the provider, never ids.
    YR_B_DESCENT,
    // Supplemental air-only range scan, after the native air bins.
    // actor=scanner. Return SET 1 + selection/count in desired tie order.
    // Invalid/duplicate refs reject the entire reply. A landed unit, a
    // native air-bin candidate or a failed native test is not considered.
    YR_B_FALL_TARGETS,
    // Deployed weapon check at actor position. field.weapon_name and
    // field.level identify the weapon and its emission. original is
    // the native site level (-1 absent). Return -1 or a nonnegative level.
    YR_B_FIELD_LEVEL,
    // Local lighting only. position is the queried tile center.
    // SET 1 with combined field_light deltas, each within +/-2000.
    YR_B_FIELD_LIGHT,
    // Read-only, same decision for targeting and settlement. Only
    // active, non-pierced shields. SET 0 bypasses this warhead.
    // shield_plan.before and warhead_name are borrowed for the call.
    YR_B_SHIELD_COVER,
    // After a shield change. before is the prior state. points, due
    // and hull are the committed values. No reply is consumed.
    YR_B_SHIELD_COMMITTED,
    // Before native locomotion. actor and owner identify the mover.
    // SET YR_B_SHIFT_STEP or YR_B_SHIFT_ARC with a borrowed sample.
    // ARC on a ground actor reserves its landing spot each step.
    // While falling, continue with ARC or pass for native descent.
    // RESULT broadcasts original=1 committed, 0 rejected, position after.
    YR_B_DISPLACE,YR_B_DISPLACE_RESULT,
    // Reinforcement only. position=entry, air_spawn.focus=target.
    // SET flag mask, dx=signed distance in leptons along target->entry,
    // dy=initial AGL. FACE uses the final entry point.
    YR_B_AIR_SPAWN,
    // Pure actor binding. Persist the actor and stable rule name in
    // module state. PASS uses the type, REMOVE suppresses its shield.
    // BIND selects a registered rule by name. REBIND is the same rule
    // after restore and preserves a valid points/timer pair.
    YR_B_SHIELD_PROFILE,
    // Local presentation only. LOSS is a read-only settlement notification
    // (owner=killer house, target=victim, details borrowed during callback).
    // CUE runs once after logic,
    // owner=viewer, data.notice.name=country ID. Return 1 + notice, or
    // 2 to stop only this provider's currently playing cue. Use tick deltas
    // and reset local counters when owner.generation changes.
    YR_B_LOCAL_LOSS,YR_B_LOCAL_CUE,
    // Synchronous, read-only policy before a native mission or target
    // check. type_index=actor type, instance=weapon id or -1.
    YR_B_ORDER_POLICY,
    // FOLLOW_ROUTE runs before an attack-move update. position=goal,
    // target=original goal if a techno. SET 1 + reply.target for a
    // live same-house attack-move leader or 2 to finish at the goal.
    // FOLLOW_RESULT: kind=request, target=proposed leader, original=success.
    YR_B_FOLLOW_ROUTE,YR_B_FOLLOW_RESULT,
    // AIR_RUN: read-only, once per eligible strafe step or spy reveal.
    // instance=slot, type_index=weapon ID, position=pre-shot target.
    // SET 1: dx=one-based ordinal, dy=total, count=flags, air_delay=exit
    // delay (-1 native). SET 2 suppresses an exhausted spy reveal.
    // AIR_RUN_RESULT: original=actual success, run.ordinal and run.total
    // identify the step. Count only successes. A DLL owns any saved cursor.
    YR_B_AIR_RUN,YR_B_AIR_RUN_RESULT,
    // Simulation only. INFANTRY_LOAD: original=free seats, scene.type_name
    // is the carrier. Return a cap in [0, original] once, before spawning.
    // HARVEST_QUOTE: original=maximum requested levels (0 request means
    // all), type_index=ore, position=cell. SET 1 with dx=levels 1..original
    // and dy=final signed credits (except INT_MIN), or SET 2 to refuse.
    // PASS retains legacy pricing. No extra purifier or rounding on SET.
    // FIRE_OWNER: unowned building fire animation. kind=Makes_Infantry,
    // type_index=weapon ID, scene.type_name=animation. SET 1 uses firer.
    // FIRE_OWNER kind 2: SET 32|owner-kind(0..6)|remap(16), CreateUnit takes precedence.
    YR_B_INFANTRY_LOAD,YR_B_HARVEST_QUOTE,YR_B_FIRE_OWNER,
    YR_B_UNIT_RULE,
    // Same non-null target requested again. No change to native orders.
    // Watchers decide whether to release their own control record.
    YR_B_TARGET_REPEAT,
    // Simulation notification after a committed projectile move. position is
    // the accepted endpoint, path.source/destination are start and aim.
    // original is piercing. No change to trajectory or fuse is accepted.
    YR_B_PATH_RESULT,
    // Local projectile only. scene.palette/resource = inherited/type color.
    // 0 keep slot, 1 animation palette if available. Never a color index.
    YR_B_PROJECTILE_PALETTE,
    // Initializing only, after simulation admission. kind=YR_B_LAYER_*,
    // type_index=rotation type or -1, original=parsed value, unit_rule.a=
    // previous layer, b=provider declaration. PASS retains current, SET or
    // STOP must return exactly b. Do not use local state or consume RNG.
    YR_B_RULE_LAYER,
    // Read-only observation after a recipient's final committed layer
    // change (including power, transfer and last removal). Once per
    // affected recipient per batch, never during preview or drawing.
    // actor=recipient, type_index=native type index, tick=current frame.
    // instance supplies FACTS and optionally VOXEL only. Read effect_layer
    // with YR_BLayerInfoV1 and use LIVE_LAYER, not base.applied. No writes.
    // Drop derived state on loss, disconnect or reset. Older hosts return
    // subscription handle 0. Replies are ignored.
    YR_B_LAYER_PUBLISHED,
    // Offline, read-only. One committed structural change, including a
    // waiting layer. kind=YR_B_INDEX_*, data.ordered_layer is borrowed
    // only for this notification. MOVE carries the old recipient in target.
    // No proposals, retries, failed transactions or load-time replays.
    // Older hosts reject this stage. Do not subscribe without ordered_layer.
    YR_B_LAYER_INDEX,
    // Local presentation only. Both require native visibility. A zero
    // subscription handle on old hosts disables only that feature.
    YR_B_BAR_LOCAL,   // data.bar_local, SET as specified below
    YR_B_VISIBLE_ART, // data.visible_art, observation only, no reply
    // One proposed integer interval before each cluster scatter draw.
    // scene.frame = cluster ordinal. Native -1. STOP with packed
    // (max<<16)|min, 0 <= min <= max <= 32767. Equal bounds draw nothing.
    // Accepted rows bypass the old CLUSTER post-draw reduction.
    YR_B_CLUSTER_RANGE,
    // After a successful grind including zero refunds. actor=station,
    // target=incoming unit, type_index=station type ordinal, tick=Frame.
    // original=-1. STOP with a nonnegative weapon ordinal for a single
    // self-shot. Host validates the weapon and live station, outside the
    // callback. No nested grind or unsynchronized effect from a provider.
    YR_B_GRIND_RESULT,
    // AIRBURST_CHILD only. Same fields and data.flight as SECONDARY, except
    // kind = parent projectile type Fetch_ID (>=0). original=-1. STOP with
    // FX mask 0..63 suppresses the legacy query. Otherwise try SECONDARY once.
    YR_B_AIRBURST_FX,
    // Before Damage_Tick. Instance is the animation, type_index is its
    // native ordinal. actor=attached techno, target=live invoker. Mask
    // [0,7], original=0. ONCE skips nonmatching stages without advancing
    // accumulation. POWER only has meaning with BY_INVOKER. No RNG.
    // BY_INVOKER handles attribution instead of the old ANIM_HIT query.
    // A filtered tick bypasses ANIM_DAMAGE too. Zero preserves both paths.
    YR_B_ANIM_POLICY,
    YR_B_FLIGHT_RULES,
    // Per-impact extra-warhead program. kind=0 borrows a bounded plan;
    // kind=1 checks current target filters, trigger_plan.distance=row ordinal.
    // Host interleaves native RNG, filter queries and child detonations.
    YR_B_EXTRA_WARHEADS,
    // Chained final floating-point threat, after native and Phobos bonuses.
    YR_B_EXTRA_THREAT,
    // Non-techno movement. Optional synchronized Anim.While emissions
    // follow the same contract as MOTION_PLAN / MOTION_RESULT.
    YR_B_TRAIL_PLAN, YR_B_TRAIL_RESULT,
    YR_B_LIMIT
};
enum { YR_B_ANIM_ONCE=1, YR_B_ANIM_POWER=2, YR_B_ANIM_BY_INVOKER=4 };
enum { YR_B_ANIM_TERRAIN=1, YR_B_ANIM_REVERSE=2,
       YR_B_ANIM_HAS_HOUSE=4, YR_B_ANIM_HAS_POWER=8 };
// HARVEST_QUOTE only. instance is effective purifier count before adding
// the AI-only bonus. data.harvest.purifiers retains the legacy total.
enum { YR_B_HARVEST_REAL=0x48525631 };
enum { YR_B_TIMING_FACTS=1, YR_B_TIMING_NONZERO=2, YR_B_TIMING_WARPING=4, YR_B_TIMING_VOXEL=8 };
enum {
    YR_B_LAYER_UPDATES=1, // bits 1 occupier, 2 passenger, 4 parasite
    YR_B_LAYER_TRAFFIC,   // 0 or 1
    YR_B_LAYER_SIGHT,     // signed cell delta, native effective range still clamped
    YR_B_LAYER_ROTATION   // bits 1 rotate on crash, 2 explicit key
};
enum { YR_B_CHUTE_NO_ART=-3 };
// SPECIAL_RULE 5 only. Facts come from the resolved target building,
// never from source INI, inferred dimensions or a local display flag.
// Without FACTS, neither bit can be interpreted as a known false value.
enum {
    YR_B_TARGET_BUILDING_FACTS=256,
    YR_B_TARGET_STRANGE=512,
    YR_B_TARGET_CAN_C4=1024,
    // SPECIAL_RULE 7: exact live ground/deck facts; EMPTY is a cell target.
    YR_B_TARGET_SURFACE_FACTS=2048,YR_B_TARGET_WATER=4096,YR_B_TARGET_EMPTY=8192
};
// AIR_DRAW 3/4 harvesting only: with flags bit 0, observer contains
// TotalFramesWalked. Add to tick as uint32_t modulo 2^32 before reducing.
// Kind 4 palette is available frames. Keep the original frame on failure.
// Absent flag: only the legacy 15-frame phase is known.
enum { YR_B_AIR_WALK_CLOCK=1 };
// Local AIR_DRAW only. Actor and type are the marker source for 5 and 9.
// 5 = RGB base (0xRRGGBB); 6 = brightness; 7 = pod animation index.
// 8 = pod picture. scene.type_name is infantry ID, scene.frame is the
// drawing code. SET 1 with shape_file (NUL terminated .shp basename,
// max 31 bytes, borrowed until next callback). Missing/invalid picture
// or frame falls back to 7 then native. The host owns all resources.
// 9 = targeting tint: target is marked, original = native color index,
// SET 0..15. No simulation state, asset pointers or RNG may be retained.
enum { YR_B_AIR_POD_IMAGE=8, YR_B_AIR_TARGET_TINT=9 };
// POD_RULE uses scene.type_name, layer=RTTI, frame=height (leptons),
// flags bit 0=flipped. Before placement actor may be unavailable.
// 1 angle (1000..1570796 microradians), 2 height and 3 min speed
// (1..32767), 4 trail interval (frames, 0 off), 5 attach trail (0/1),
// 6 entry, 7 puff, 8 landing, 9 trail (animation indices), 10 weapon
// index. For 6..10 SET -1 disables. 11 = suppress fire on open water.
// SPECIAL_RULE 3: after successful paradrop, scene.flags bit 1 human,
// original mission ordinal. Return a legal mission or PASS. 5: airstrike
// permission, scene.palette=warhead ID. AIR_DRAW 5 = local RGB, 7 =
// local pod animation index. Never use these local replies for simulation.
// Pure simulation query. SET a value inside data.unit_rule.low..high.
// type_index=actor type heap index. a,b,x,y meanings below. PASS keeps
// the current choice. No extension of object lifetime or permission.
enum {
    YR_B_RULE_REPAIR=1, // no actor, instance=RTTI, a=raw cost, b=max HP, x=step, y=fraction
    YR_B_RULE_PROMOTE, // actor=spawn, target=carrier, x/y=XP, return fraction of gap in thousandths
    YR_B_RULE_RECALL, // actor=patient, x/y=health ratio/green threshold, boolean
    YR_B_RULE_BOARD_HEAL, // actor=carrier, target=new rider, a/b=HP/max, return new HP
    YR_B_RULE_HEALTH_FIRST, // a/b=ammo/HP, boolean
    YR_B_RULE_KEEP_LINKS, // a=current count, b=next type, return retained prefix length
    YR_B_RULE_LOOKAHEAD, // a=prediction, b=ignore buildings, return intervening cells
    YR_B_RULE_AWARD_RETRY, // a=duration, b=award mode, return ticks to first retry or 0 to skip
    YR_B_RULE_DOCK_START, // actor=unloader, first adjacent direction 0..7
    YR_B_RULE_SEAT_VALUE, // target=rider, mask 1=self 2=children 4=parasite 8=hijacker
    YR_B_RULE_RECOVERY_BOX, // actor=building, target=spawn, negative radius: 0 same cell, 1 legacy box
    YR_B_RULE_RESCAN_GATE, // a=scan reason, b=mission, SET 1 to ask RESCAN even when normally skipped
    YR_B_RULE_AI_STRUCTURE, // enemy on AI attack move, a=weapon ID, -1 native, 0 veto, 1 allow
    YR_B_RULE_ORE_LIMIT, // after RESCAN, a=long scan cells, return exclusive distance in leptons
    YR_B_RULE_AFTER_HIT_SOURCE, // actor=victim, a=1 self or 0 environment, b=damage. 1 opts into AFTER_HIT
    YR_B_RULE_COUNTER_EVENT, // actor=victim, target=killer if known, a=1 capture loss or 2 allied kill, 1 opts in
    YR_B_RULE_WALK_PERIOD, // actor=walker, global frame period for wake, 0 disables
    YR_B_RULE_EXTRA_ARC, // a=absolute angle difference, return maximum (32768=half-turn)
    YR_B_RULE_GUARD_FOCUS, // target=mobile guard subject, 1 use subject coordinates
    YR_B_RULE_FRENZY_NAV, // a=accepted mission, 1 clear destination, 0 retain
    // Return PASS for unknown kinds. Both queries preserve explicit permission gates.
    YR_B_RULE_ABDUCT_DRIVER, // actor=abductor, target=driverless passenger, a=weapon ID, mask 1 reset 2 ignore (wins)
    YR_B_RULE_SCATTER_DEFAULT, // actor=victim, a=warhead ID, 1 prevent scatter, only when no explicit override
    YR_B_RULE_SHARE_AMOUNT, // carrier -> eligible rider, a=remaining ammo, b=rider ammo. 0 skips
    YR_B_RULE_LOAD_COUNT, // actor=initial carrier, a=payload type index, b=type RTTI. 0 skips
    YR_B_RULE_RELEASE_INDEX, // controller -> default release target, a=count, b=keep, choose current index
    YR_B_RULE_TRAFFIC_ALLOW, // requester -> candidate, a=path, b=center, 0 veto
    YR_B_RULE_DEPLOY_INTENT, // actor=unit, a=ammo, b=unloading, 0 hold, 1 begin, 2 cancel
    YR_B_RULE_DOCK_ALLOW, // miner -> compatible dock, a=direction, 0 continue search
    YR_B_RULE_SEAT_QUOTE, // host -> rider, a=legacy total, bounded 0..a
    YR_B_RULE_PURSUIT, // actor=foot, a=in range, b=stop, boolean
    YR_B_RULE_STOP_APPROACH, // actor=foot, a=open and loaded, boolean
    YR_B_RULE_MOVING_EXEMPTIONS, // actor=infantry, moving exemption mask 0..3
    YR_B_RULE_FIRING_INDEX, // a=weapon, b=count, x=direction, y=saved slot or 512+initial slot, position=saved FLH or initial world muzzle
    YR_B_RULE_DIRECT_INTERCEPT, // actor=missile. Explicit 1 requests DEATH_LOADOUT on direct interception
    // Protocol 0x64050083. Falling projectile, after moving, before
    // committing the next vertical speed. actor absent, instance = ID,
    // type_index = projectile type. a = prior signed speed, b = parachute
    // cap, x = native attachment flag (0/1), y = bare fall cap.
    // original = native next speed. SET a signed speed in leptons/tick.
    // A missing visual does not imply that the policy must abstain.
    YR_B_RULE_PROJECTILE_FALL
};
// ECONOMY / SHARE: owner=unit owner, actor=unit, instance=issuer house slot.
// SET 1 to allow subject to native mutual alliance and command checks.
// ECONOMY / JAM: instance=source RTTI, type_index=source type,
// position.x=receiver type, y=relation (self/ally/enemy 1/2/4).
// JAM position.z=1 for a non-self neutral receiver, otherwise 0.
// JAM_STEP: actor=source, position=current. instance 0..2 queries
// the last sampled X/Y/Z (original=current axis), -1 broadcasts revoke.
// HIT_RELEASE: first eligible impact per target, before normal damage.
// kind=available operations (without QUIET), SET subset. QUIET suppresses
// this victim's release sound only. No state is retained after the hit.
// PARASITE_EXIT: kind=parasite RTTI, instance=parasite type index,
// original=negative damage, SET 0/1. Does not override sonic expulsion.
// Both: actor=source, target=victim, type_index=warhead, owner=source
// house, hit_policy.warhead, amount, victim. Synchronous simulation only.
enum { YR_B_FREE_VICTIM=1, YR_B_FREE_CONTROLLED=2, YR_B_CLEAR_DISGUISE=4,
       YR_B_FREE_QUIET=8 };
// BLAST_SHAPE: one synchronous query per positive spread. type_index=WH,
// position=detonation, data.hit_policy.warhead/amount. SET a mask.
// CYLINDER ignores vertical distance, but preserves DamageAirThreshold.
// Exclusions apply to damage, not to native EMP and curtain eligibility.
enum { YR_B_BLAST_CYLINDER=1,YR_B_BLAST_SKIP_AIR=2,YR_B_BLAST_SKIP_GROUND=4 };
// HIT_POLICY is a pure simulation query. actor=source if registered,
// target=victim, owner=source house (or explicit fallback), type_index=WH.
// PROJECTILE and AREA can repeat before native effects. Only RECEIVE can
// scale damage (once, before absorption) or allow allied psychedelic hits.
// Forced damage bypasses the query. First valid SET/STOP wins. value is
// DENY alone or a combination of SCALE (vx=nonnegative factor) and ALLIED.
// A zero factor leaves the native zero damage rules intact. Unknown house
// has relation 0, same owner 1, ally 2, enemy 3. rank=0/1/2. No saved IDs.
// FOOTPRINT is queried once per blast before applying capped hits. SET
// MERGE combines building hits in first surviving order, using summed
// radial weights and one armor calculation. DIRECT is queried for a
// projectile's ordinary nonzero impact. SET SINGLE, dx=snap distance
// in leptons (0..INT32_MAX) to hit only the original object or miss.
// Both use hit_policy.warhead/amount, type_index, position and owner.
// DIRECT also sets projectile and target when applicable. PASS is native.
enum { YR_B_WARP_MULTIPLIERS=1, YR_B_WARP_VERSUS=2 };
enum { YR_B_AT_DETONATION=1, YR_B_AT_RECEIVE };
enum { YR_B_POLICY_PROJECTILE=1,YR_B_POLICY_AREA,YR_B_POLICY_RECEIVE,
    YR_B_POLICY_FOOTPRINT,YR_B_POLICY_DIRECT,
    YR_B_POLICY_SHRAPNEL, // DENY suppresses fragments only, not the parent impact.
    // Before changing shield or granting AE. instance is -1 for disabled
    // Verses checks, 0 for ground and 1 for air. DENY suppresses effects only.
    YR_B_POLICY_EFFECTS };
enum { YR_B_SHRAPNEL_EMIT=1, YR_B_SHRAPNEL_UNIQUE=2, YR_B_SHRAPNEL_WEAPON=4 };
enum { YR_B_POLICY_MERGE=8,YR_B_POLICY_SINGLE=16 };
// KEEP_ONE requires SCALE. A nonzero factor truncating a nonzero input
// to zero retains one point of the original sign. Zero factor stays zero.
// On RECEIVE, instance>=0 identifies the actual weapon and qualifies
// hit_policy.incoming/facing (north=0, clockwise, one turn=65536).
// Only for directional vehicle hits within 64 leptons when the legacy
// directional armor service is absent. Otherwise instance=-1. Combine
// all factors once for both shield and hull.
// KEEP_ZERO explicitly extends KEEP_ONE to a zero multiplier. Only
// valid with SCALE and KEEP_ONE. Zero input always remains zero.
enum { YR_B_POLICY_KEEP_ONE=32,YR_B_POLICY_KEEP_ZERO=64 };
// RECEIVE only. An original of HEALTH permits HEALTH|SCALE in the
// response. vx is the house multiplier, vy and vz the source and target
// health coefficients. Sample health after receipt effects, before armor.
// Zero original retains V1's nonnegative precomputed SCALE.
enum { YR_B_POLICY_HEALTH=128 };
enum { YR_B_POLICY_DENY=1,YR_B_POLICY_SCALE=2,YR_B_POLICY_ALLIED=4 };
// RENDER.kind is 1 for an observer, 0 for a player, -1 when unavailable.
// RENDER.tick is Frame. These fields are for local presentation only.
// SCHEDULE is simulation only. PRIORITY and PICKED use trigger,
// PRIORITY supplies candidate index and adjusted weight in instance and
// type_index. SET priority 0..32767. PICKED supplies -1 for both and
// identifies the chosen trigger via name, first, second and enemy.
// CREATED, UPDATE and ENDED use schedule, instance=live team ID,
// type_index=team type, actor=first member if present. On UPDATE return
// 0 native, 1 wait once, 2 release one member of an unformed team.
// Only PRIORITY and UPDATE accept replies. Do not retain team IDs.
enum { YR_B_SCHED_PRIORITY=1,YR_B_SCHED_PICKED,YR_B_SCHED_CREATED,
    YR_B_SCHED_UPDATE,YR_B_SCHED_ENDED };
// STANCE is synchronous. STRUCTURE starts at 0, SET 1 bypasses only
// the nonthreatening building filter. SCAN/RETALIATE start at 1, 0 vetoes.
// instance=threat mask, type_index=weapon (structure), warhead (retaliate)
// or -1. No manual orders or scripted commands are changed here.
enum { YR_B_STANCE_STRUCTURE=1,YR_B_STANCE_SCAN,YR_B_STANCE_RETALIATE };
// CLICK is local, offline only. original=unit action, kind=group action,
// instance=selection index, type_index=count, actor=unit, target=clicked.
// During this dispatch only, test at most 64 candidates for the same
// permitted action. SET 1 supplies a target for revalidation, SET 2 asks
// for stationary area guard on NOMOVE. No accepted reply has count=0.
typedef struct YR_BClickTestV1 {
    int32_t (__cdecl *test)(const YR_TechnoRefV1*);
} YR_BClickTestV1;
typedef struct YR_BScheduleV1 {
    int32_t created,total,required,full,moving,reforming,forced,defense;
} YR_BScheduleV1;
// ECONOMY is a pure simulation query. type_index=type heap index,
// instance=type RTTI, actor and owner when available. REPAIR carries
// the native cost (including its minimum) in position.x. REPAIR,
// RESCAN and REFINERY all start at zero. SET 0/1 selects
// native/alternate calculation. STORAGE takes and returns an ore slot
// (0..3), subject to availability and value-preserving conversion.
enum { YR_B_ECON_REPAIR=1,YR_B_ECON_RESCAN,YR_B_ECON_REFINERY,YR_B_ECON_STORAGE,
    YR_B_ECON_DEFEND,YR_B_ECON_STATION,YR_B_ECON_CAPTURE_SELL,YR_B_ECON_ANGER,
    YR_B_ECON_AUTO_REPAIR,YR_B_ECON_HUNT,YR_B_ECON_GRIND,
    YR_B_ECON_KEEP_CENTER,YR_B_ECON_CENTER,YR_B_ECON_STRAY,
    YR_B_ECON_SUCCESSOR,YR_B_ECON_INHERIT,YR_B_ECON_JAM,YR_B_ECON_JAM_STEP,YR_B_ECON_SHARE,
    // FIRST_ALLY: initial AI enemy selection only, owner=choosing house.
    // 1 permits nearest valid ally only if there is no valid enemy.
    // DROP_NODE: campaign, existing node above the failure limit. 1 drops.
    // Both start at 0 and preserve forced assignments and native checks.
    YR_B_ECON_FIRST_ALLY,YR_B_ECON_DROP_NODE,
    // COLLECT: actor=unit, type_index=unit type. instance bits 1 harvester,
    // 2 weeder, 4 ore tile, 8 mature veins. -1 native, 0 veto, 1 ore, 2
    // veins. Host rechecks type, cell and capacity before a single harvest.
    YR_B_ECON_COLLECT };
// KEEP_CENTER, STRAY default 0. STRAY carries member, team ID in
// instance, distance limit in type_index and cell x/y, z=0 rally/1 move.
// CENTER: return an owned yard ordinal (instance=count), -1 native.
// SUCCESSOR: return a house slot or -1. INHERIT: 1 permits the current
// actor to transfer to the proposed slot in instance, 0 declines.
// GRIND checks the station (actor) and incoming unit (target); instance
// and type_index describe that unit's type RTTI and index. 0 vetoes.
// GRIND_AUDIO is local, kind 1=death voice (0 suppress), 2=entry sound
// (-1 silent or valid sound index). SETTLED is a synchronous notification.
// original=actual credit delta or shield loss; type_index=ore slot, -1,
// or warhead. actor=station/victim, target=incoming unit/attacker.
enum { YR_B_SETTLED_ORE=1,YR_B_SETTLED_GRIND,YR_B_SETTLED_SHIELD,YR_B_SETTLED_REPAIR };
// DEFEND/STATION/CAPTURE_SELL/ANGER/HUNT start at 1. SET 0 vetoes.
// HUNT is independent of SALE and carries only the acting house.
// target is the threat or candidate station. ANGER has no actor,
// instance=other house index and type_index=positive change.
// AUTO_REPAIR: -1 native, SET 0 off or 1 on, subject to native checks.
// UI_OPTION is local, read only. CSF_SPACES and CHAT: SET 0/1.
// STEALTH: instance=viewer slot. Only if type_index>0 and FACTS is set,
// audience.subject=owner, viewer=current viewer. relation is owner ->
// viewer (0 unknown, 1 self, 2 ally, 3 enemy). Flags describe viewer.
// Missing, stale or unknown facts retain native visibility.
enum { YR_B_STEALTH_FACTS=1,YR_B_STEALTH_NEUTRAL=2,YR_B_STEALTH_OBSERVER=4 };
// TIMER_SECONDS: original=display seconds, instance=speed, type_index=FPS,
// position.x=multiplayer (0/1). Return nonnegative display seconds.
// TIMER_BLINK: original=scheme, instance=scheme count. Return a valid index.
enum { YR_B_UI_CSF_SPACES=1,YR_B_UI_CHAT,YR_B_UI_TIMER_SECONDS,YR_B_UI_TIMER_BLINK,
    YR_B_UI_PLAN_PATHS,YR_B_UI_CENTER_PAUSE,YR_B_UI_HIDE_EMPTY,YR_B_UI_LOADING_NOTE,YR_B_UI_REPAIR_ON,
    YR_B_UI_TEXT,YR_B_UI_WHEEL,YR_B_UI_HOVER,YR_B_UI_SCHEME,
    YR_B_UI_STEALTH,YR_B_UI_RADAR,YR_B_UI_REMAP,YR_B_UI_LOCKED,
    YR_B_UI_TYPE_MATCH=18 };
// TYPE_MATCH: only after native candidate checks. PASS retains selection,
// SET 0 excludes, SET 1 retains. Names are borrowed for this call, modes
// are zero-based or -1 if unavailable. Never issue orders from this event.
// TEXT borrows UTF-16 only during the callback. WHEEL/HOVER use screen
// pixels; instance is wheel direction (+1/-1), SET 1 consumes wheel.
// SCHEME takes a color ID in instance and scheme count in type_index.
// -1 preserves native resolution.
// REPAIR_ON only displays synchronized state (-1 native, 0 off, 1 on).
// Module input action, parameter 0. Consume only after command submission.
enum { YR_B_INPUT_REPAIR=0x10001 };
// PLAN_PATHS, CENTER_PAUSE, HIDE_EMPTY are local flags, default off.
// LOADING_NOTE borrows page for this callback only. position.x/y are
// panel dimensions. First accepted stage copies a 1..31 byte CSF key,
// line width 32..8192 and 1 or 2 lines. Null config/country is valid.
struct YR_SidebarConfigV2;
typedef int32_t (__cdecl *YR_BPageStageV1)(const char* csf,int32_t width,int32_t lines);
typedef struct YR_BPageV1 {
    const struct YR_SidebarConfigV2* config;
    const char* country;
    int32_t observer,campaign;
    YR_BPageStageV1 stage;
} YR_BPageV1;
// BURST_CONTROL (simulation). actor/owner identify the shooter. type_index,
// scene.type_name, facing, frame, layer and resource are weapon ID, name,
// slot, burst index, burst size and base ROF. FIRED is an observation
// before wrapping the index. Track the last shot by actor, weapon name
// and tick. Save actors with persist/bind. Revalidate ownership on use.
// SWITCH before firing and IDLE without target (no current weapon):
// SET 1, dx=previous weapon asset ordinal, dy=last committed tick.
// Host checks the asset and timeout and applies remaining proportional ROF.
// IDLE expires at max(previous ROF,30) ticks. SWITCH uses elapsed ticks.
// SKIP_CHARGE: SET 1 bypasses building wind-up on follow-up shots only.
enum { YR_B_BURST_FIRED=1,YR_B_BURST_SWITCH,YR_B_BURST_IDLE,YR_B_SKIP_CHARGE };
// VISUAL_ENDPOINT (local). position=source, flight.destination=visual end,
// flight.weapon and weapon_name identify the weapon. SET 1 with dx,dy
// in leptons (-4096..4096). Use only local randomness. Does not move aim.
enum { YR_B_END_LASER=1,YR_B_END_BOLT,YR_B_END_BEAM };
// SPLIT_TARGETS kind=-1: optional SET reply. Without OPTIONS only value is used.
// dx = radius in leptons (0..524288), dy = fallback cell range (-1 disables,
// 0..2048), vx = probability of accepting the shooter (0..1). count = flags.
// No target selection or simulation RNG in the provider.
enum { YR_B_SPLIT_OPTIONS=1, YR_B_SPLIT_CYLINDRICAL=2, YR_B_SPLIT_REPEAT=4 };
// CELLS is non-split airburst. SET count=OPTIONS, value 1 evenly spaced
// or 2 random Cluster cells. Without OPTIONS launch at every valid cell.
// FILTER checks one candidate with the child weapon. SET 0 vetoes.
// Only for FILTER, flight.damage carries YR_B_TARGET_* facts (zero = unknown).
enum { YR_B_SPLIT_CELLS=1, YR_B_SPLIT_FILTER=2 };
// PULSE_SLOT is a pure, repeatable query (including cursor previews).
// actor/instance = site/ref ID, owner = launching house, type_index = super,
// position = cell, target = current cell occupant if available. Return a
// valid slot (0..126), AUTO for live weapon selection or DENY to skip.
// PULSE_RESULT is observational. QUEUED starts a pending launch, FIRED or
// CANCELLED ends it. Immediate shots have only a terminal receipt. References
// can expire during the shot. Use instance only within this scenario. For
// saves persist the site via the module reference service and rebind on load.
// Invalid slot values reject the site. DENY is final across providers.
// SW_BLOCK: same identity and super_state as LAUNCH_CHECK. Pure predicate,
// 1 vetoes use, 0 leaves native suspension, charge and eligibility untouched.
// Store any overlapping locks in module scenario state, never in previews.
enum { YR_B_PULSE_DENY=-2, YR_B_PULSE_AUTO=-1,
       YR_B_PULSE_CANDIDATE=1, YR_B_PULSE_AIM, YR_B_PULSE_FIRE,
       YR_B_PULSE_QUEUED, YR_B_PULSE_FIRED, YR_B_PULSE_CANCELLED };
// SUPER_DEPENDENCY: actual ownership transition, kind=YR_TECHNO_*, type_index,
// data.dependency.delta = +/-1. Counts are mid-transition. SET 1 to request
// one pending native availability refresh. Never fire from this callback.
// SUPER_CYCLE: once per eligible AI house tick. original=expert cycle.
// SET 0 skips, 1 requests normal AI evaluation subject to campaign IQ.
// Persist custom cadence in the module. No callback during loading.
//
// Local only. LINK_NOTICE once after any successful linked adjustment.
// WIN/LOSS, LINK_NOTICE and SUPER_NOTICE accept SET value=1 with notice,
// borrowed until the next callback. Unused fields are zero. Names are
// NUL-terminated INI IDs, text is literal UTF-16. Zero duration leaves
// the track running. An explicit later play always replaces the timer.
// FRAME_NOTICE: guarded ordinary redraw only. SET 2..INT32_MAX gives
// a period for omitting low-FPS redraws. Zero retains normal presentation.
enum { YR_B_WIN=1,YR_B_LOSS,YR_B_SUPER_NOTICE,YR_B_FRAME_NOTICE,YR_B_LINK_NOTICE,
    // Local successful impact launch. original=configured nonzero amount,
    // position=impact leptons, notice.automatic=effect-only. Reply value=1,
    // notice.text, count=RGB, dx/dy pixels +/-4096. No economy mutation.
    YR_B_IMPACT_NOTICE };
enum { YR_B_SELF=1,YR_B_ALLY,YR_B_ENEMY };
typedef struct YR_BNoticeV1 {
    uint32_t struct_size;
    int32_t duration;
    char theme[32],eva[40];
    uint16_t text[128];
} YR_BNoticeV1;
// SPARKLES: simulation decision for a warping building. Zero is native.
// Combine CENTER with one of OCCUPIED, SLOTS or OFFSETS. Empty native
// slots fall back to center. OFFSETS borrows 1..256 pixel offsets from
// render origin, in slot order (x/y +/-4096, z=0), through the next call.
// Each slot i is emitted when (tick+i)%delay==0. No extra physical seats.
enum { YR_B_CENTER=1,YR_B_OCCUPIED=2,YR_B_SLOTS=4,YR_B_OFFSETS=8 };
// FLASH: local only. kind 1 combat light, 2 screen shake. SET 0 hides
// this instance. type_index=warhead ID or -1, scene.resource=damage,
// scene.flags=disable flags, scene.frame=detail. Shake never alters RNG.
// SHAKE scene.layer=1 if native Coord_To_Pixel accepts the impact,
// 0 outside, -1 without a tactical map. scene.palette=1 inside exact viewport.
enum { YR_B_COMBAT_LIGHT=1,YR_B_SHAKE=2 };
// LIGHT_STYLE (local) uses the same scene input as FLASH, plus layer=
// native detail gate and brightness=FPS gate. Reply 0 hide, 1 show,
// 2 black. vx is rejection probability [0,1] using only visual RNG.
// RING (local) original=owner control. scene.observer and kind 0 self,
// 1 ally, 2 enemy, 3 neutral. Return 0/1 after native power/range checks.
// WEAPON_TIME (simulation) actor=shooter, type_index=weapon ID,
// scene.frame=zero-based shot, layer=burst size, facing=weapon slot.
// JITTER returns value=1 with inclusive dx..dy or PASS for native 0..2.
// BURST_WAIT accepts value=1 and equal dx/dy, PASS for native delay.
// CHARGED is a receipt for all providers after Arm is set. original is
// actual rearm delay. Persist private clocks via modules.persist/rebind.
// CHARGE_FRAME queries the resulting turret index [0,scene.resource).
// No weapon or slot on this query. layer=Arm left, frame=native duration.
// FIRE_SEQUENCE queries the next shot before firing. scene.resource is the
// sequence length, brightness the current frame, flags bit 0 moving,
// original the native launch frame (-1 for a turretless SHP vehicle).
// Return a frame in [0,length), with dy=0 for just the wind-up or
// dy=1 to keep firing in this sequence. dx is the next interval, 0
// means one frame, -1 requests one native 3..5 roll on success.
// SEQUENCE_SHOT is a receipt. original=next scheduled frame or -1 for
// full reload. A provider can persist this ordinal with the shooter.
// RETARGET: original=-1, target is new target if a techno. scene.flags
// bit 0 any target, frame=remaining animation ticks. Return 1 reset or
// 0 retain, loss always resets if the provider opts in.
enum { YR_B_JITTER=1,YR_B_BURST_WAIT,YR_B_CHARGED,YR_B_CHARGE_FRAME,
    YR_B_FIRE_SEQUENCE,YR_B_SEQUENCE_SHOT,YR_B_RETARGET_SEQUENCE };
// BOMB_CENTER (simulation) and BOMB_MARKER (local) identify the bomb by
// instance, source weapon ID or -1 by type_index. owner is planter house.
// CENTER and MARKER kind 1 choose 0 original, 1 target center. MARKER
// kind 0 chooses a relation mask for the planter and eligible detectors
// relative to the viewer. -1 uses native rules. scene.observer is local.
// RECOIL (simulation) type_index=weapon ID, kind=slot, actor=shooter,
// return 0 to suppress both recoil tracks on this successful shot.
// ROCK (simulation) type_index=warhead ID, original=damage before scaling.
// Return value 1 with vx=final amplitude [0,4]. The native threshold stays.
enum { YR_B_MARK_SELF=1,YR_B_MARK_ALLY=2,YR_B_MARK_ENEMY=4,YR_B_MARK_NEUTRAL=8 };
// Local UI only, no simulation mutations. BEACON_KEY: original is native
// permission, kind is the game mode. Return 0/1 to deny/allow. BEACON_SLOT:
// only for the local player when opening beacon mode with all three slots
// full. position.x/y/z are the slot numbers 0..2, oldest first. Return
// 0 to keep all, 1..3 to request native deletion of that slot plus one
// (e.g. return position.x+1 for the oldest). No callback during playback.
// SIDEBAR_WHEEL: kind=1 up, 0 down, position=client pixels. Return 0
// to consume before native sidebar scroll or 1 to continue. Never called
// for direct keyboard commands or wheel input already claimed by the HUD.
// RADAR_ORIGIN: local, type_index=side ID, kind=resolved style,
// original=panel X, position.x=sidebar design width, position.y=140.
// Return absolute X with the entire radar inside the sidebar.
// VOICE: original -2 uses native, -1 silent, >=0 voc index. HIT_VOICE
// actor is victim, target is attacker. MOVE_VOICE carries NavCom and link.
// MINIMAP: 0xRRGGBB. SEED: value=resource index, dx,dy=absolute cell,
// count=quantity 1..11. PASS keeps native spread. BREAK_* default -1.
// DISK_RADIUS in leptons. For SPRITE reply.count=YR_B_PALETTE_FILE,
// owner.slot=0 preserves palette colors, 1+scheme remaps slots 16..31.
// SPRITE ground and overlay: picture.owner_slot is the actual cell owner
// or -1. picture.palette is the zero-based scheme of that owner, then the
// local player, or -1 if neither exists. Ground also carries health,
// maximum and position.z bit 0 for crumbling.
// ORE_RAMP and TERRAIN_CYCLE are pure type queries. Approved hosts may
// issue them during initial map placement before the first simulation tick.
// palette_file is a borrowed base name ending in .pal, max 31 bytes,
// optional ~~~ theater token. Failures retain the native color converter.
enum { YR_B_PALETTE_FILE=65536 };
// REAIM=0 preserves system aim across a rotation. DRIFT_LIMIT is the
// symmetric gas X/Y clamp, 0..256 leptons. DRIFT is wind contribution.
// INSTANT=1 requests immediate resolution of an eligible invisible round.
// SPREAD: type_index projectile type, kind weapon slot, path.range effective
// weapon range, path.speed target distance, reply in leptons.
// TRACK_BEAM bits 1 firer, 2 target, 4 stop on firer conversion.
// BOLT_PLOTS selects 0..32 native plots. ARCS selects 0..3 colored strands.
// BOLT_STYLE (local, once at Fire) type_index=weapon ID, position to
// path.destination. First valid value is split depth 0..12 (8 native,
// 0 straight), count masks hidden strands (bits 0..2), dx=duration in
// frames (0 inherit, otherwise clamp 1..31), dy=0 inherit/1 fixed/2 follow.
// RANK_EFFECT (simulation) before conversion, actor promoted to kind 1
// veteran or 2 elite, scene.frame=old rank (0..1), flags bit 0=silent.
// Reply with a single animation index or count=1..4096 and animations.
// Host samples a list once with scenario RNG, never the presentation RNG.
// TRAILER_DELAY (simulation) on live debris with trailer before movement.
// scene.type_name and resource identify debris and trailer. scene.frame
// is the first active frame (-1 before start). -1 retains native parity,
// 0/1 emit every tick, larger values give a period from first active AI.
// SEQUENCE=0 preserves the firing animation on FireOnce target release.
// AMBIENT=0 excludes the primary target from the ambient damage pass.
// KEY reply.value: replace (empty consumes only), add, remove, or clear.
// Only owned live selectable objects may be returned. No UI pointer survives.
enum { YR_B_REPLACE=1,YR_B_ADD,YR_B_REMOVE_SELECTION,YR_B_CLEAR_SELECTION,
    YR_B_FOCUS_SELECTION, // KEY: replace with one ref, cancel modes and center on success
    YR_B_SELECTION_MISS, // KEY: no refs, cancel modes and play the local error cue
    YR_B_SELECT_GROUP, // KEY: replace with 1..4096 owned army refs, cancel modes, one voice, no centering
    YR_B_HOLD_KEY }; // KEY: consume without refs. One held key per local window.
// Subscribe KEY_RELEASE under the same provider. key and modifiers are
// those of the accepted press. kind=0 released, 1 canceled by focus loss.
// No selection or borrowed functions on release. Clear local UI state on
// scenario reset or disconnect as well. Repeated key-downs are consumed.
enum { YR_B_DEFAULT_HARVESTER=1, YR_B_CONTROLLED=2, YR_B_PERMANENT=4, YR_B_ON_SCREEN=8 };
// ATTACK_VOICE: combat.weapon is the actual slot, armor=1 for elite.
// MOVE_VOICE: combat.weapon=1 on a carryall, armor=1 for a Foot destination.
// ANIM_VOICE: animation Start, instance/type_index/scene.type_name,
// scene.resource=native report. SET >=0 for one additional detached
// positional sound. No controller or lease, no change to native report.
enum { YR_B_MOVE_VOICE=1,YR_B_ENTER_VOICE,YR_B_HIT_VOICE,YR_B_FREE_VOICE,
       YR_B_ATTACK_VOICE,YR_B_ANIM_VOICE,
       YR_B_EMPTY_HOLD, // positional after the last seat is lost, combat.warhead=ID
       // Local voice at the confirmed grinder command only. Never aliases
       // normal ENTER. PASS preserves native audio, SET -1 silences it and
       // SET to a valid VOC index queues it. No change to the mission.
       YR_B_GRINDER_VOICE=8 };
enum { YR_B_SEAT_DAMAGE=1,YR_B_SEAT_FATAL=2 };
// SEAT_HIT optional STOP + REQUEST_SEAT, no selection, count=0,
// vx=pass-through product, vy=fatal product, dx=damage all (0/1).
// Only valid finite requests consume draws: pass if vx>=1 or draw<=vx,
// then fatal if vy>0 and draw<=vy, then native [0,instance-1] unless
// damage all. Failure stops here. Success calls only this listener with
// current=SEAT_READY, count=2, samples={fatal (0/1), seat (-1 for all)}.
// Borrowed during this callback only. Return ordinary matching SEAT_*
// selection, no further draws. An immune selected passenger is not rerolled.
enum { YR_B_REQUEST_SEAT=1003,YR_B_SEAT_READY=1004 };
// GRIND_RESULT only. Check this exact kind before testing weapon_rof.
// Callback is borrowed during this event only. Invalid ordinal returns -1.
enum { YR_B_GRIND_ROF=0x47524f46 };
// FREE_VOICE is positional, once for the first surviving freed slave.
// actor and owner are post-capture. combat.distance is the native sound.
// -2 keeps that sound, -1 silences it. No player-control restriction.
enum { YR_B_PARTICLE=1, YR_B_SYSTEM, YR_B_ANIMATION, YR_B_GROUND, YR_B_PROJECTILE, YR_B_DEBRIS=7 };
// OBSTACLE only, after the native Level and On_Ground checks. Original 1.
// instance=bullet ID, type_index=projectile Fetch_ID, position=current,
// path.impact=land. A zero skips this branch alone. Keep later AA tests.
enum { YR_B_LEVEL_GROUND=8 };
// SW_PICK only. Check the event size and this exact kind before eligible.
// Cell coordinates. 1 eligible, 0 skip, negative abandons the optional
// filter. No RNG or launch. Borrowed only for this synchronous callback.
// Unavailable: retain the original proposal path. Host rechecks the winner.
enum { YR_B_PICK_ELIGIBLE=0x5049434B };
// ALPHA is local. 0 skips only creation of the particle/system alpha image.
// scene.resource is the creating warhead ID (-1 outside its spawn scope),
// scene.frame is local detail level, type_name is borrowed for this call.
// DEBRIS uses SPAWN/UPDATE/DESTROY, resource=attached particle system ID,
// flags bit 0=invisible. Read updated coordinates after native bounce.
enum { YR_B_PASS=0, YR_B_SET=1, YR_B_STOP=2 };
enum { YR_B_NATIVE=0, YR_B_VELOCITY=1, YR_B_EXPLODE=2, YR_B_REMOVE=3, YR_B_RETARGET=4 };
enum { YR_B_SCRIPT_ID=1, YR_B_ACTION_ID=2, YR_B_EVENT_ID=3 };
typedef struct YR_BPointV1 { int32_t x,y,z; } YR_BPointV1;
// ORE_THRESHOLD: HideIfNoOre animation type, scene.resource=cell value.
// Return signed threshold (absolute value). PASS preserves native visibility.
// ORE_COLOR: local ore type, position=cell, scene.frame=amount, RGB 0xRRGGBB.
// ORE_RAMP: pure ore type predicate, scene.frame=cardinal slope (1..4).
// TERRAIN_CYCLE: terrain type, scene.frame=total SHP frames, flags bit 0
// marks a resource producer. Return stages per cycle (1..frames/2).
// flags=2 asks once at placement whether to schedule a non-producer (0/1).
// CRUMBLE: pure query by terrain type, position and total SHP frames
// (scene.frame). Return a constant first frame in [1,frames/2) or PASS.
// Stage remains relative. The host stops at frames/2, then dispatches
// BREAK_SOUND and BREAK_ANIM once. CRUMBLE_SOUND selects a sound index
// at start only (-1 none). SPRITE position.z bit 0 marks crumbling.
// SOW: at producer cycle completion, value=1 and sow borrowed until next
// callback. Ordered relative cells, z=0. Inclusive ranges, one randomized
// start per attempt. 1..262144 offsets, 0..262144 attempts, at most
// 1048576 candidate checks per cycle, stages 0..255 clamped to last frame.
// A full/blocked neighborhood ends the batch. PASS keeps
// SEED and native spread. Particle index -1 disables the cycle effect.
typedef struct YR_BSowV1 {
    uint32_t struct_size,count;
    int32_t resource,min_cells,max_cells,min_stage,max_stage,particle;
    const YR_BPointV1* offsets;
} YR_BSowV1;
typedef struct YR_BHouseV1 { int32_t slot,id; uint64_t generation; } YR_BHouseV1;
typedef struct YR_BFlightV1 {
    YR_BPointV1 destination;
    double vx,vy,vz; // leptons/tick
    int32_t weapon,warhead,damage,speed; // type object IDs, -1 if absent
    const char *projectile_name,*weapon_name,*warhead_name;
} YR_BFlightV1;
// FUSE runs immediately before DAMAGE. Supply a list of validated leases
// to shorten the timers to this tick. This never performs immediate damage,
// changes a death bomb into a timed bomb, or postpones an expired timer.
// Query related objects via world.manifest/garrison and actor.parasite.
typedef struct YR_BFuseV1 {
    YR_TechnoRefV1 target;
    int32_t lease;
} YR_BFuseV1;
typedef struct YR_BBombV1 {
    uint32_t struct_size;
    int32_t lease,planted,due,on_death,weapon,limbo;
    YR_TechnoRefV1 planter;
    YR_BHouseV1 owner;
} YR_BBombV1;
// KILL: target victim, actor and owner independently nullable. Do not
// resolve a dead target to recover its type. Use the event snapshot.
// Boolean unless specified. PASS always keeps the native branch.
enum {
    YR_B_POLICY_HARVEST=1, // 0 resume mining, 1 guard, 2 guard only after acquisition
    YR_B_POLICY_ENGINEER, // use ordinary armed-unit acquisition
    YR_B_POLICY_KEEP_LOCK, // maintain a temporal beam on movement / idle
    YR_B_POLICY_FOLLOW_SELF, // track the guard subject instead of its destination
    YR_B_POLICY_CONTROLLED, // controlled insignificant actor is a candidate
    YR_B_POLICY_BERZERK, // return a native mission number, -1 keeps native handling
    YR_B_POLICY_PSYCHIC, // allow a detector test for this attacker
    YR_B_POLICY_STRAY, // distance from guard focus in leptons
    YR_B_POLICY_PURSUIT, // continue pursuit while moving or firing
    YR_B_POLICY_FRIENDLY,YR_B_POLICY_CURSOR, // per-weapon allied attack and cursor
    YR_B_POLICY_ESTIMATE, // deduct estimated damage on acquisition
    YR_B_POLICY_DEPLETED, // allow low-priority candidate with no predicted health
    YR_B_POLICY_DROP, // release such a target before firing
    YR_B_POLICY_WALL, // 0 skip, 1 score, 2 prefer first wall. context=owner slot or -1, -2 for scan gate
    YR_B_POLICY_RESCAN, // context identifies the acquisition point
    YR_B_POLICY_SCAN_BELOW, // request the native underground layer during a range scan
    YR_B_POLICY_BELOW, // permit a specific projectile against a sensed tunnel target
    YR_B_POLICY_MIN_RANGE,YR_B_POLICY_MAX_RANGE, // leptons during rearm
    YR_B_POLICY_STRAFE, // per selected aircraft weapon
    YR_B_POLICY_PASSES, // number of strafing shots or spy reveals
    YR_B_POLICY_AMMO,YR_B_POLICY_CELL,YR_B_POLICY_SIM_BURST,
    YR_B_POLICY_DELAY, // post-run ticks
    YR_B_POLICY_AGGRESSIVE, // engage on attack move
    YR_B_POLICY_SCORE // final nonnegative priority of a depleted target
};
enum {
    YR_B_RUN_FIRST=1,YR_B_RUN_NEXT,YR_B_RUN_SPY_ENTER,YR_B_RUN_SPY_EXIT,YR_B_RUN_DIRECTIONAL
};
enum { YR_B_RUN_ALTERNATE=1,YR_B_RUN_SPEND=2,YR_B_RUN_CELL=4 };
enum {
    YR_B_SCAN_STOP=1,YR_B_SCAN_MOVE,YR_B_SCAN_HARVEST,YR_B_SCAN_ATTACK_LOST,
    YR_B_SCAN_SITE_LOST,YR_B_SCAN_LOST,YR_B_SCAN_DAMAGED,YR_B_SCAN_PREDICTED
};
typedef struct YR_BKillV1 {
    YR_BHouseV1 victim;
    int32_t victim_kind,victim_type,killer_kind,killer_type,points,capture;
    int32_t veteran_rank,mind_controlled,neutral;
    uint32_t killer_allies,victim_allies;
} YR_BKillV1;
// ALERT_PREVIEW: same payload and replies, before mitigation. damage is
// the positive native armor/distance estimate. Subscribe to one timing only.
// ALERT: local after positive damage. actor is the victim. kind=1 for
// a building treated as a vehicle, 0 otherwise (-1 on older hosts). Select radar
// and at most one sound. dx is a VOC index, or palette_file an EVA name.
enum { YR_B_ALERT_RADAR=1,YR_B_ALERT_SOUND=2,YR_B_ALERT_EVA=4 };
typedef struct YR_BAlertV1 {
    YR_BHouseV1 source;
    int32_t warhead,malicious,allied,onscreen,in_playfield,insignificant,spawned;
    int32_t feedback,attack,damage,building;
} YR_BAlertV1;
// READY_VOICE: -2 native, -1 suppress, >=0 positional sound. Add 65536
// to a valid sound index for a queued global voice instead of native EVA.
// POINTER=0 rejects this candidate. kind 0 overlay, GROUND terrain,
// 6 Techno. Position is cursor, type_index is within the native category.
typedef struct YR_BCombatV1 {
    YR_TechnoRefV1 source; // independent of actor (invoker) and owner
    int32_t weapon,warhead,distance,armor,delay,self_owned;
    const YR_EffectItemV1* items; // EFFECT only, requested list, not retained
    uint32_t count;
} YR_BCombatV1;
// PARALLEL_LINE: independent AI production only. actor/type_index
// identify producer. kind=lane YR_TECHNO_*, plan.reserved=naval,
// plan.kind/candidate=final product kind/index, plan.node=building
// category or -1, plan.quantity=1 if shared slot occupied, 0 if free.
// SET 1 to use the single queue (busy rejects), 2 to track the first
// producer but permit parallel orders, 0 to preserve native behavior.
// Does not bypass build, docking, ownership or budget checks.
// OFFER: actor is an idle AI producer. plan.kind/candidate are ordinary
// kind/index (-1 absent). SET with value=YR_TECHNO_*, dx=proposed index.
// Only mobile types. Normal admission still applies. OFFER_RESULT for
// every accepted reply: original=1 started, -3 rejected. type_index/kind
// name the request. instance=actual product ID on success, -1 otherwise.
// TRIGGER_WEIGHT: a qualified candidate before native sampling. instance
// is the trigger ordinal. trigger.name is call-only. 0 excludes, 5000
// retains native override semantics. Never adjusts the stored weight.
// SITE_CHECK: AI construction candidate before native spacing checks.
// position is the top left cell, plan.quantity/age the foundation size.
// Return 0 to exclude a reserved site, 1 to continue native checks.
// REVEAL_RADIUS: only the explicit public reveal of a building.
// scene.resource is its base sight. PASS keeps normal modifiers.
// SET 0 disables it, 1..512 selects a native cell radius.
// SIGHT_SHARE: local audience only. kind=1 look, 2 add, 3 remove.
// owner is the source house. SET 0/1 excludes/includes this player.
// PASS preserves native alliance and spy rules. Never affects the raw
// observer ledger. Use the same rule for adding and removing vision.
// POINTER: owner remains the viewer. For kind 6, audience.subject is
// the actual owner. Terrain and overlay supply type_name only.
// audience.relation is 0 unknown, 1 self, 2 allied, 3 enemy.
// RECRUIT_MATCH: directional AI task-force aliases. kind=YR_TECHNO_*,
// type_index=actual product, match.requested=required type within kind.
// SET 1 to accept an additional match. PASS preserves earlier providers.
// Exact matches and accepted identity service results are never vetoed.
// Query only. No roster mutation or reservation here.
// ROCKET: actor is the launched aircraft. kind=0 chooses the native
// tilt (0) or raise (1) sequence, kind=1/6 sets the next takeoff effect
// interval in the waiting/raising state (0..INT_MAX frames).
// WAKE: kind below. scene.resource is the default animation array index,
// or -1 if absent. SET -1 for silence or select a valid animation.
// Both callbacks expose the actor type INI name as scene.type_name.
enum { YR_B_DRIVING=1,YR_B_HOVERING,YR_B_SAILING,YR_B_WALKING,YR_B_GRAPPLE,YR_B_SINKING };
// ANIM_SYSTEM: one new animation at its initial world point. kind is the
// extras flag. SET a particle system type array index or PASS for none.
// CHUTE: at projectile birth before CREATE, flight as for CREATE.
// SET an animation type index or YR_B_CHUTE_NO_ART to fall without art.
// PASS retains native behavior. Do not use local asset presence as a rule.
// HOME: after resolving a homing aim, before rotation. flight.destination
// is the current aim, kind=1 when a live target supplied it. Return 1 to
// remember this aim or use the last saved aim if the target disappeared.
// FRAGMENT: current shrapnel candidate, actor may be absent. target is
// the candidate, fragment.initial is the original occupant. Return 0/1.
// DISPERSION: before sampling. SET 1 for absolute or 2 for distance/range
// scaled radii. dx,dy inclusive sample interval [0,65535], count 0..100
// for a <= percentile test against 0..100, 101 skips the chance draw.
// Invalid or PASS uses the original distribution, with no extra draws.
// SECONDARY: once after accepted child creation. instance is the child
// id. position/source and flight.destination are exact world endpoints.
// kind is the launch route below. SET an effect mask (0..63). PASS keeps
// native visuals. Does not create another bullet or reissue an attack.
// Animation and particle creation require synchronized providers.
// DISPERSE is a projectile salvo, distinct from a generic payload.
enum { YR_B_AIRBURST_CHILD=1, YR_B_FRAGMENT_CHILD=2, YR_B_PAYLOAD_CHILD=3, YR_B_DISPERSE_CHILD=4 };
enum { YR_B_FX_LASER=1, YR_B_FX_BOLT=2, YR_B_FX_RAD=4, YR_B_FX_SYSTEM=8,
       YR_B_FX_MUZZLE=16, YR_B_FX_REPORT=32 };
// RECRUIT_CHECK: an available actor is about to cover one missing
// production slot. Return 0 to keep the demand open. Never adds a member.
// ADMIT/JOIN remain the actual team entry veto and success notification.
// SCAN_INITIAL: one opportunity for a new actor, also on a fresh map
// after simulation enablement, never on restore. kind=RTTI, type_index
// is the type ordinal. data.scan.human is controller status. 0 keeps the
// timer without a draw, 1 draws a synced 0..15 and starts 45+draw, 2 draws
// but keeps the timer. SCAN_DELAY applies only on subsequent search.
// PATROL: negative script argument only. data.step supplies the original
// signed argument and a borrowed member cursor. actor is the native leader.
// SET 1 with dx,dy cell to run native patrol, 2 clears current live members'
// attack targets and advances without changing destinations. PASS preserves
// native behavior. Do not negate a signed minimum in 32-bit arithmetic.
// SIGNED_ARMOR: owner.generation may carry the current scenario for an
// asset lookup when slot=id=-1. It conveys no owner or house permissions.
// Negative amount after ARMOR, before the native short
// healing radius. SET 1 applies signed falloff and armor instead. The
// forecast does not dispatch this policy or any damage callback.
// REMEMBER_RADAR: local only. type_index is a radar event, position is a
// cell. Return 0 to omit it from camera recall while keeping the marker.
// DROP_PLANE: once before allocating a paradrop team. type_index is
// the team type, data.drop.name is borrowed for this call. Return an
// aircraft type ordinal. Missing or invalid override keeps the native
// country/side/default (-1 means none). Does not affect superweapons.
// AREA_VIEW: accepted area damage. position in world leptons, owner
// resolved from the shot. SET value=1, dx=reveal to owner, dy=cover for
// enemies. Each is 0 disabled, -1 whole map, or positive cell radius
// (reveal 1..10, cover 1..40). No policy call in local view branches.
// SITE: AI defense placement. SET value=1, dx/dy absolute cell.
// NODE: plan.reserved reports Placed. 0 skips this node, including rebuild.
// UPGRADE_NODE: 1 marks the matching successful upgrade placed and resets
// attempts. No action on ordinary construction or failed placement.
// NODE_MATCH: actual built node only, position=cell, plan.quantity/age
// are foundation width/height. 0 treats the built node as unmatched.
typedef struct YR_BPlanV1 {
    int32_t node,attempts,credits,reserved,kind,candidate,quantity,age;
    int32_t mode,players,difficulty,power,drain;
    // TEAM_DELAY only. Slots exclude Neutral and observers. allies includes self.
    int32_t starting_points;
    uint32_t participants,alive,allies;
    // REPAIR_ENTRY / NATURAL: exact map-import scope, current repair flag.
    int32_t preplaced,repair;
} YR_BPlanV1;
typedef struct YR_BSceneV1 {
    int32_t frame,layer,palette,facing,resource,brightness,observer,flags;
    const char* type_name; // Borrowed particle INI name; these types have no numeric ID.
} YR_BSceneV1;
// RECRUIT kind=1: action.waypoint is a team catalog ordinal; kind=0
// has no type identity. This reuses an otherwise absent waypoint.
typedef struct YR_BActionV1 {
    int32_t space,number,parameter,waypoint,format,first;
} YR_BActionV1;
typedef struct YR_BSelectionV1 {
    YR_TechnoRefV1 object;
    int32_t type_index;
} YR_BSelectionV1;
// Per-key, read-only metadata. GroupAs falls back to the native type ID.
// The type ordinal is only needed to break cost ties and is queried on
// demand. Strings are borrowed until the end of this callback.
typedef struct YR_BSelectionInfoV1 {
    uint32_t struct_size;
    int32_t category,type_index,cost,actual_cost,ordinal,selected,eligible;
    const char *name,*group;
    const uint16_t* label;
} YR_BSelectionInfoV1;
typedef struct YR_BInputV1 {
    uint32_t key,modifiers,count;
    const YR_BSelectionV1* selection; // input order, immutable
    // KEY only. Literal UTF-16 (1..127 code units), one local line per
    // key dispatch. The host copies text. No formatting or network traffic.
    int32_t (__cdecl *message)(const uint16_t*,uint32_t length,int32_t ticks);
    // Optional non-null in KEY and KEY_RESULT only. Describe an owned,
    // live member of this or a previous selection. ordinal=0 skips lookup.
    int32_t (__cdecl *describe)(const YR_TechnoRefV1*,int32_t ordinal,YR_BSelectionInfoV1*);
    // KEY_RESULT: kind is the requested selection mode. count and at()
    // reflect the actual selection after native callbacks. selection is
    // null. original=1 accepted, 0 rejected or requested focus/group
    // not established. Always consult at() after native selection triggers.
    int32_t (__cdecl *at)(uint32_t index,YR_BSelectionV1*);
    // KEY only. First check event.type_index >= (int32_t)sizeof(YR_BInputV1) and
    // both pointers. Older hosts report -1. Start cursor at zero for
    // selectable, owned candidates in native ground / air / top order.
    // Stop at zero return. Never retain a cursor beyond this callback.
    // The provider chooses counted types and the wrap point. harvesting
    // returns 1 working, 0 idle, -1 invalid, foreign or expired.
    int32_t (__cdecl *next_owned)(uint64_t* cursor,YR_BSelectionV1*);
    int32_t (__cdecl *harvesting)(const YR_TechnoRefV1*);
    // Optional KEY tail, guarded by type_index >= sizeof(YR_BInputV1).
    // -1 invalid or no longer an owned selectable army member. Otherwise
    // a bit mask of local facts. No surface means ON_SCREEN is clear.
    // DEFAULT_HARVESTER is the native default before DLL type overrides.
    int32_t (__cdecl *traits)(const YR_TechnoRefV1*);
    // KEY only, size-check as for traits. Look up a NUL-terminated CSF
    // key (1..63 bytes). Null if absent. Borrowed UTF-16 until callback
    // return. Use message() with the chosen translation before MISS.
    const uint16_t* (__cdecl *localized)(const char* key);
} YR_BInputV1;
// All extended inputs are borrowed. type is the native category unless a
// YR_TECHNO_* kind is explicitly requested. House IDs always include the epoch.
// PART_SHADOW: kind 1 turret, 2 barrel. picture.image=layers,
// picture.maximum=frames, picture.frame=current frame, picture.palette=layer.
// Reply value=1, dx=layer, dy=frame or -1 (current). Default disabled.
// SHADOW_LAYERS: picture.frame original layer, kind layer count, instance
// frame count. SET with zero count hides. Otherwise return distinct layers.
// Use frame -1 to retain native pose. Count must not exceed available layers.
typedef struct YR_BShadowLayerV1 { int32_t layer,frame; } YR_BShadowLayerV1;
typedef struct YR_BPictureV1 { int32_t frame,brightness,dx,dy,scale,visible,image,palette;
    int32_t observer,player_slot,owner_slot,allied,health,maximum; } YR_BPictureV1;
// Extended picture input on VOXEL/SHP/SHADOW/PART_SHADOW/INSIGNIA.
// Use only when size>=sizeof(YR_BPictureViewV1). position is in world
// leptons. Height fields are valid for shadow events with ALTITUDE.
// cruise is the native jumpjet, flight or rules cruise baseline.
enum { YR_B_ALTITUDE=1,YR_B_AIRCRAFT_ART=2,YR_B_JET_ART=4,
       YR_B_SELECTED_ART=8,YR_B_HOVER_ART=16,YR_B_VOXEL_ART=32,YR_B_SHP_AE=64 };
typedef struct YR_BPictureViewV1 {
    YR_BPictureV1 base;
    uint32_t size,flags;
    int32_t altitude,cruise,category,rank;
} YR_BPictureViewV1;
// SHP only, when size covers this view and YR_B_SHP_AE is set. Reuses
// the two shadow-only altitude words, leaving event size/alignment intact.
// vx is the final scale in thousandths, after ART * effect and ART cap.
// PASS retains the host effect. No other stage consumes this view.
typedef struct YR_BSHPViewV1 {
    YR_BPictureV1 base;
    uint32_t size,flags;
    double effect;
    int32_t category,rank;
} YR_BSHPViewV1;
// UNIT_ART is local to the visible vehicle or aircraft body. kind is
// YR_TECHNO_UNIT or YR_TECHNO_AIRCRAFT. water excludes bridges. Read
// private effects by actor only during this call. The host does not
// infer an effect from the art. Return value = same-category type index
// plus one, count = optional fallback index plus one. A zero value keeps
// native art. No recursive replacement or simulation writes.
typedef struct YR_BUnitArtV1 {
    uint32_t struct_size;
    int32_t health,maximum,ammo,passengers,rank,water,bridge,voxel;
    double stored; // sum of the four ore quantities, before conversion to credits
} YR_BUnitArtV1;
// BADGE is a local, visible insignia draw after the ordinary INSIGNIA
// choice. original is the current frame (-1 absent). weapon is zero
// based, passengers is a count, rank=0/1/2. Return a nonnegative frame
// and a badge borrowed until the next call. Empty file names inherit.
// TURRET_FRAME (local) scene.frame=hull frame, layer=turret clock,
// resource=loaded turret frame count, type_index=draw type. Return a frame.
// TURRET_IMAGE (local) scene.type_name=borrowed graphic name, facing=0..31.
// Return value 1 and shape_file (basename.shp, max 31 bytes, borrowed
// until next callback). Requires 32 images followed by 32 shadows.
// BADGE_POSITION (local) scene.frame=rank, layer=weapon, flags bit 0
// selected, bit 1 hovered, resource=bracket pixel delta, observer and
// kind=0 self/1 ally/2 enemy. Return 0 hide, 1 place with dx/dy relative
// to the native marker or count=1..6 at a building bracket anchor in
// top, left top, left bottom, bottom, right bottom, right top order.
// DEFAULT_VISUAL (local) kind=0 self/1 ally/2 enemy. Return 0 normal,
// 1 indistinct, 2 darken, 3 shadowy, 4 ripple, 5 hidden from local
// display and click targeting. Never overrides cloak or raw sight checks.
// Only basenames with their .shp / .pal extensions, including the NUL.
// kind gives the size of YR_BBadgeInputV1. When available, occupied()
// returns the native total passenger size once per badge callback or -1
// outside the query. Only call it for rules using size instead of count.
// VIEW_FILTERED: the host has checked visibility, EnemyInsignia and the
// viewer's disguise. Use display_kind with type_index, never the original
// actor type. With MASKED, cargo and weapon details are unavailable.
enum { YR_B_BADGE_VIEW_FILTERED=1, YR_B_BADGE_MASKED=2 };
typedef struct YR_BBadgeInputV1 {
    int32_t rank,weapon,passengers;
    int32_t (__cdecl *occupied)(void);
    uint32_t view_flags;
    int32_t display_kind;
} YR_BBadgeInputV1;
// A filtered host understands these reply.count values. Zero inherits
// the previous draw. A named style can instead use the stock pip sheet
// or intentionally omit a rookie badge without exposing type-local art.
enum { YR_B_BADGE_USE_PIPS=1, YR_B_BADGE_HIDE=2 };
typedef struct YR_BBadgeV1 {
    uint32_t struct_size;
    char image[32],palette[32];
} YR_BBadgeV1;
typedef struct YR_BQueueV1 {
    int32_t operation,category,index,naval,option,power,drain,credits,alive,buildings;
} YR_BQueueV1;
typedef struct YR_BStepV1 {
    int32_t number,argument,first;
    // 0 pass, 1 wait, 2 advance. Copy refs only; never keep the cursor.
    void* context;
    int32_t (__cdecl *next)(void*,YR_TechnoRefV1*);
} YR_BStepV1;
enum { YR_B_SW_INSPECT=0,YR_B_SW_GRANT,YR_B_SW_LOSE,YR_B_SW_CHARGE,YR_B_SW_HOLD,YR_B_SW_FIRE,YR_B_SW_STRIKE };
enum { YR_B_IGNORE_INHIBITORS=1,YR_B_IGNORE_DESIGNATORS=2 };
enum { YR_B_SW_ABSENT=-10,YR_B_SW_WAIT=-11,YR_B_SW_SUSPENDED=-12,YR_B_SW_COST=-13,
       YR_B_SW_TARGET=-14,YR_B_SW_CONSTRAINT=-15,YR_B_SW_BUSY=-16,YR_B_SW_VETO=-17,YR_B_SW_REJECT=-18 };
// SUCCESSORS after an activated/deferred launch, never a selection or
// delivery. kind=0 formal, 1 direct strike. Return 1..32 rows. The
// owner and cell are inherited. Results carry the parent event, ordinal
// and status. Reject cycles, depth > 16 and attempts beyond 64 per root.
// Optional weighted path. STOP with value REQUEST_ROLLS, count 1..32
// and no rows reserves this provider. It receives one further SUCCESSORS
// callback with current=ROLLS_READY and that many synchronized [0,1]
// samples. Reuse a sample for both chance and weight. Return at most
// one row per sample. Invalid second reply or zero winners ends the list.
// Samples are borrowed through this callback only, before child launches.
// INITIAL/PATH only: STOP + REQUEST_ROLLS, count 1..8, selection null.
// Save any needed input scalars before returning. On synchronous reentry
// current=ROLLS_READY and only data.rolls.count/samples are valid in data.
// Samples are borrowed until return. Reply STOP with a valid trajectory.
// Draws commit to this listener. Failure resumes native behavior without
// redrawing or consulting another listener. Other stages keep their contracts.
enum { YR_B_REQUEST_ROLLS=1001, YR_B_ROLLS_READY=1002 };
// INITIAL/PATH only, when original has HAS_RANGED. STOP + REQUEST_RANGES
// supplies 1..8 ordered rows borrowed until the next callback. Kind 0:
// inclusive integer bounds (high-low <= INT32_MAX), equal = no draw.
// Kind 1: original double sample, both bounds must be zero. Validate all
// before advancing RNG. Same ROLLS_READY reentry and lifetime as above,
// with integer results exactly represented in the double samples.
enum { YR_B_HAS_RANGED=0x10000, YR_B_REQUEST_RANGES=1003 };
// FLIGHT_RULES reply.count, scoped to the requested projectile only.
// PATH event.original marks a target change before steering this tick.
enum { YR_B_SEEK_FORWARD=1, YR_B_SEEK_LOCKED=2, YR_B_DISPERSE_HOUSES=4, YR_B_USE_DISPERSE_COORD=8, YR_B_PATH_NEW_TARGET=0x40000 };
typedef struct YR_BRangeV1 { int32_t low,high,kind; } YR_BRangeV1;
typedef struct YR_BSuccessorV1 { int32_t index,action,flags; } YR_BSuccessorV1;
// SW_PLAN uses the same rolls, reply.successors and 32-row bound. Called
// for a committed source only (position -1,-1 if no cell). kind bit DIRECT
// marks a strike, AFTER marks the second phase after successor dispatch.
// Before: STORE index=building type, flags=nonnegative virtual group.
// After: ADJUST index=owned SW slot, flags=one optional grant and at
// most one charge action. GRANT_ONCE never replaces an existing grant.
// RESET_NEW changes charge only when this row created the grant.
// SW_PLAN original>=0 with CAN_READY_NEW allows GRANT_ONCE|READY_NEW.
// Only a newly granted slot becomes ready. Existing grants are unchanged.
// Never combine READY_NEW with another charge action or use on STORE.
// CAN_UNGROUPED allows -1 for an untagged delivery, distinct from group zero.
enum { YR_B_CAN_READY_NEW=1,YR_B_CAN_UNGROUPED=2,YR_B_READY_NEW=16 };
// PLAN_RESULT data.successor has a zero-based ordinal and per-row status:
// STORE -> GRANTED / AT_LIMIT / 0, ADJUST -> 1 or negative YR_* reason.
// Invalid requests never fire a weapon. Rows live until the next callback.
enum { YR_B_PLAN_DIRECT=1,YR_B_PLAN_AFTER=2 };
enum { YR_B_PLAN_STORE=1,YR_B_PLAN_ADJUST=2 };
enum { YR_B_GRANT_ONCE=1,YR_B_RESET_CHARGE=2,YR_B_READY_CHARGE=4,YR_B_RESET_NEW=8 };
typedef struct YR_BChainResultV1 {
    YR_BSuccessorV1 request;
    int32_t ordinal,status;
} YR_BChainResultV1;
typedef struct YR_BSuperV1 {
    uint32_t struct_size;
    int32_t present,ready,suspended,one_time,remaining,shots,available,affordable,allowed,valid;
    int32_t max_shots,amount;
    float min_range,max_range;
} YR_BSuperV1;
typedef struct YR_BActorV1 {
    uint32_t struct_size;
    YR_BHouseV1 owner;
    YR_BPointV1 position;
    int32_t ammo,driver_killed,strength,weapon,range,damage,warhead;
    YR_TechnoRefV1 parasite;
    int32_t falling,shield,mission,armor;
} YR_BActorV1;
// Pass &base with base.struct_size=sizeof(YR_BLauncherV1) to actor().
// Signed burst is the native zero-based index. Snapshot before applying
// weapon-specific damage or rounding; veteran multiplier is a separate step.
typedef struct YR_BLauncherV1 {
    YR_BActorV1 base;
    int32_t burst,weapon_burst;
    double firepower,veteran;
} YR_BLauncherV1;
// Optional actor() suffix. Use launcher.base.struct_size for negotiation.
// rank=0..2, emp=remaining ticks. Identity and values are current only.
typedef struct YR_BActorStateV1 {
    YR_BLauncherV1 launcher;
    YR_TechnoRefV1 target;
    int32_t maximum,rank,curtain,force,emp,deactivated,transported,sinking;
    int32_t underground,warping,limbo,active,charge,stage;
} YR_BActorStateV1;
enum { YR_B_OVERRIDE_ATTACK=1,YR_B_RELEASE_ATTACK=2 };
// WEAPON_POINT is the non-Techno counterpart of WEAPON. position is
// the target's native coordinate, kind its RTTI, instance its ID (-1 if
// absent). Use space.pose(actor) for the shooter's origin. Return the
// weapon slot, or PASS. No target reference or candidate() for this case.
// WEAPON only. Query slots in DLL priority order. can_fire is the native
// TechnoClass verdict without B re-entry, before final live command checks.
// NeverUse is reported independently so the policy can interpret its list.
typedef struct YR_BCandidateV1 {
    uint32_t struct_size;
    int32_t weapon,warhead,ammo_cost,has_ammo,never_use,anti_air,anti_ground;
    int32_t minimum_range,maximum_range,target_air,target_water,target_bridge;
    int32_t can_fire,native_reason,flags;
    double versus;
} YR_BCandidateV1;
typedef struct YR_BViewStateV1 {
    uint32_t struct_size;
    int32_t tracking,grey,allies,viewed,shade,overridden;
    YR_BHouseV1 house;
} YR_BViewStateV1;
typedef struct YR_BPathV1 {
    YR_BPointV1 source,destination;
    double vx,vy,vz;
    int32_t range,damage,speed,impact,forced,exhausted;
} YR_BPathV1;
// PITCH: arcing launch after native prediction and scatter, before
// Unlimbo. kind=1 valid native solution, 0 unsolved. flight.destination
// is the predicted scattered endpoint. VELOCITY supplies all components.
// AIM: position=muzzle, flight.destination includes non-Techno targets,
// instance=slot, kind=check_range, 0 vetoes. INITIAL accepts VELOCITY or MANAGED.
// RAY kind=0 moving or 1 invisible. position=start, flight.destination=end.
// -1 preserves native path. 0..1000000 is a first contact fraction.
// PATH reply: SEGMENT replaces native integration with a checked endpoint
// (dx,dy,count as signed z) and velocity (vx,vy,vz), still subject to map,
// firestorm and fuel. OBSTACLE=0 skips that obstacle. COLLISION can PIERCE.
// GRAVITY uses 1/1024 leptons per tick squared. SCATTER/CLUSTER are leptons.
// PIVOT is a synchronized query. Only deterministic inputs are allowed.
// kind 1 firing, 2 action line, 3 visual turret, 4 shadow, 5 hybrid.
// position is the unscaled native offset in leptons.
// SET value=1, vx/vy/vz = replacement local X/Y/Z (-32768..32767),
// dx = uniform scale in per mille, 1..8000. Host applies scale once to
// the pivot and firing offset. To scale the art itself use picture replies.
// Part shadows also accept vx=scale per mille, 0 keeps native dimensions.
// SHP kind 0 ordinary body, 1 separate composite turret, 2 its dedicated
// shadow pass (scale only). Offsets for kind 1 are final screen pixels.
// Picture replies: value=-1 hide or frame, dx/dy pixels, vx scale per mille,
// SPRITE uses count=palette scheme+1, vz=same-kind image index+1.
// Zero retains the current texture/palette. SHP scaling preserves indexed
// pixels. Independent Z masks retain their native size and layout.
// vy brightness+1. Zero vx/vy preserves that input. STEP cursor is call-only.
// MANAGED at INITIAL preserves the supplied launch velocity and source
// even for invisible / homing shots. At PATH it supplies a SEGMENT and
// defers the ordinary proximity fuse and ground snap for this tick only.
// Explicit barriers, map limits and fuel still apply. End from FLIGHT.
// A virtual shot must not additionally request INSTANT.
enum { YR_B_SEGMENT=5, YR_B_PIERCE=6, YR_B_NO_OWNER=7, YR_B_MANAGED=8,
    // INITIAL or a stationary PATH turn. Absolute start dx/dy, count as signed
    // z. Keeps original muzzle as path.source. Invalid start falls back.
    YR_B_MANAGED_ORIGIN=9,
    // FLIGHT only. Replace the target with a map cell, preserving an exact
    // world destination (dx,dy,count as signed z). Re-arms the native fuse.
    YR_B_RETARGET_POINT=10,
    // PATH only. MANAGED coordinates and velocity, request native terminal
    // processing at the accepted endpoint after collision and fuel checks.
    YR_B_END_SEGMENT=11 };
// TERMINAL: after native target snapping, before cluster dispatch. position
// is the proposed impact point. PASS keeps the entire native result.
// SET value=1 with dx,dy,count (signed z) and impact_damage (not INT_MIN)
// to replace both, or value=2 for a silent end. No extra explosion is queued.
// Temporary callback result, only used for this bullet's terminal dispatch.
struct YR_ObjectRefV1;
// SPREAD_AMMO: opt in to one IMPACT_AMMO callback per native area
// recipient before damage, including zero-damage blasts. SET 1 to enable.
// IMPACT_AMMO: original/current rounds, SET absolute 0..capacity. No
// reload, rearm or damage side effects. Choose one timing per rule.
// POINT_HIT is the projectile's direct target for nonpositive spread.
// AREA_HIT follows native spread eligibility, deduplicated per explosion.
// CONTACT follows each individual Take_Damage, before health is applied.
// layer=-1 if the target has no locomotor during a transition.
// position = impact (target position for CONTACT), projectile = actual
// projectile coordinates for POINT_HIT. Filter distance and houses in DLL.
enum { YR_B_POINT_HIT=1,YR_B_AREA_HIT=2,YR_B_CONTACT=3 };
// FIELD_AMMO is an alternative to SPREAD_AMMO. Positive spread only.
// QUERY: SET SPHERE or CYLINDER for a separate pre-damage pass independent
// of native damage caps. PASS preserves the native recipient path.
// Recipients use the selected kind, impact_ammo and the same absolute
// round bounds as IMPACT_AMMO. Filter layer and allegiance in the DLL.
// Ground/bridge first, tracked air second. First eligible occurrence
// wins. Aircraft in the air index have half effective distance.
enum { YR_B_FIELD_QUERY=0,YR_B_FIELD_SPHERE=1,YR_B_FIELD_CYLINDER=2 };
enum { YR_B_DIRECT=1,YR_B_SPLASH=2,YR_B_SPAWN_SHOT=3,YR_B_SPAWN_POINT=4,
    // TRIGGER_PLAN only. Immediate full detonation with explicit damage.
    // WARHEAD: index=warhead, distance=projectile index. WEAPON: index=
    // weapon, distance=0. Live source and matching house, or zero
    // source with explicit house (or {-2,-1,generation} for unowned).
    YR_B_FULL_WARHEAD=5,YR_B_FULL_WEAPON=6,
    // BEFORE_HIT only. target=original victim. ATTACK overrides its
    // mission against the original live source. SELL index=1 bypasses
    // sale policy only. PACK destination=playable cell in leptons.
    // Otherwise index=distance=0. Result 1 means accepted, not finished.
    YR_B_ORDER_ATTACK=7,YR_B_ORDER_SELL=8,YR_B_ORDER_PACK=9,
    // AFTER_IMPACT only. Inherit owner and impact cell. index=super slot,
    // distance=IGNORE_* mask. Return sampled/result 1 or native SW error.
    YR_B_IMPACT_FIRE=10,YR_B_IMPACT_STRIKE=11,
    // AFTER_SHOT only. source=original live firer, owner=original house.
    // Explicitly reset the native weapon stage and decay counter after
    // a successful shot. Leave target, index, damage and distance zero.
    YR_B_RESET_GATTLING=12,
    // BEFORE_HIT only. Contiguous choices with distance=N, N-1,...1
    // select one animation. Zero means create this entry unconditionally.
    // CRIT_ANIM damage: 0 impact, 1 affected target, 2 impact damage/25
    // band (full Crit protocol only). CHANCE_ANIM uses impact position.
    // CRIT_CONTEXT must end a BEGIN batch; vx is the captured effective probability.
    YR_B_CRIT_ANIM=13, YR_B_CHANCE_ANIM=14, YR_B_CRIT_CONTEXT=15 };
enum { YR_B_CRIT_SURFACE=0x10000, YR_B_CRIT_WATER=0x20000,
       YR_B_CRIT_STRANGE=0x40000, YR_B_CRIT_INTERCEPTED=0x80000, YR_B_CRIT_SHIELDED=0x100000,
       YR_B_CRIT_BEGIN=0x200000, YR_B_CRIT_FIREPOWER=0x400000,
       YR_B_CRIT_ONLY=0x800000, YR_B_CRIT_IN_APPLY=0x1000000,
       YR_B_CRIT_PROTOCOL=0x2000000, YR_B_CRIT_RECEIVE=0x4000000,
       // Parent eligibility was decided before editing the target. Critical
       // immunity, Crit.* filters and liveness still use the current state.
       YR_B_CRIT_PREQUALIFIED=0x8000000,
       // BEGIN: host-side shield or attach effects already open the gate.
       // PHASED_HIT negotiates the optional HIT_ORDERS substage. A provider
       // requests it in CRIT_CONTEXT.index and retains BEFORE_HIT for Crit.
       YR_B_BLAST_EFFECTS=0x10000000, YR_B_PHASED_HIT=0x20000000 };
enum { YR_B_CONTEXT_EFFECTS=1, YR_B_CONTEXT_ORDERS=2, YR_B_CONTEXT_TRACTION=4 };
// CRITICAL marks only DIRECT/SPLASH/FULL_WARHEAD returned by BEFORE_HIT.
// It negotiates the per-original-warhead recursion guard; ordinary payloads
// retain their existing nonrecursive behavior.
enum { YR_B_AT_PROVIDER=256, YR_B_CRITICAL=512 };
enum { YR_B_AFTER_SHOT=5,YR_B_AFTER_KILL,YR_B_AFTER_IMPACT,YR_B_AFTER_HIT,
    // First eligible hit per victim in a blast, before native damage.
    // position=victim, trigger_plan.distance=impact distance. With
    // REQUEST_ROLLS, dx bits 0 and 1 reuse the corresponding draws
    // for this listener and this blast only. Other draws are per victim.
    YR_B_BEFORE_HIT,
    // Once per committed cell launch. instance/type_index=super ID/type,
    // position=cell center (world), flags=PLAN_DIRECT for effect-only.
    // SPLASH, FULL_WARHEAD or FULL_WEAPON, optionally OR AT_PROVIDER.
    // Leave source, target and owner zero. Host chooses the first powered
    // in-range provider and rejects AT_PROVIDER when none is eligible.
    YR_B_AFTER_SUPER,
    // Ordered commands (including ReturnWarhead) before shield and AE.
    // Same payload, lifetime and shared sample channels as BEFORE_HIT.
    // With CRIT_RECEIVE these commands belong to a damage receipt.
    YR_B_HIT_ORDERS };
enum { YR_B_FROM_TRANSPORT=1,YR_B_FORCED_HIT=2 };
enum { YR_B_RESPONSE_RETALIATE=1,YR_B_RESPONSE_TAG,YR_B_RESPONSE_BASE,YR_B_RESPONSE_ALERT };
enum { YR_B_SEARCH_RANGE=1,YR_B_SEARCH_ZONE,YR_B_SEARCH_REQUEST,YR_B_SEARCH_BONUS,YR_B_SEARCH_FINAL,
    // RANGE_RAW: distance is the unclamped effective weapon range (leptons).
    YR_B_SEARCH_RANGE_RAW,
    // BONUS_REAL: native_score is the current double score; instance is
    // distance to last target in leptons, or -1. Reply value=1, vx=full score.
    YR_B_SEARCH_BONUS_REAL };
enum { YR_B_CONTROL_LINK=1,YR_B_CONTROL_MOVE,YR_B_CONTROL_UNLINK,
    YR_B_CONTROL_ACQUIRE,YR_B_CONTROL_RETURN_FIRE,YR_B_CONTROL_RESET,YR_B_CONTROL_LOST };
enum { YR_B_BUDGET_FULL=1,YR_B_BUDGET_PROBE,YR_B_BUDGET_COMMIT,YR_B_BUDGET_TRANSFER };
// SPAWN_POINT has no target reference. Preserve exact destination leptons
// for the initial flight and fuse, using a cell for native object identity.
// Both spawn modes accept {-2,-1,generation} for explicit unowned fire.
typedef struct YR_BParentV1 {
    uint32_t struct_size;
    int32_t instance,phase,ordinal;
    YR_BPointV1 destination;
} YR_BParentV1;
// Negotiated full-crit input view. This is a union sibling of trigger_plan,
// never an extension of that existing member. Its complete old prefix keeps
// all offsets; FIREPOWER authorizes reading the shot-time multiplier.
typedef struct YR_BCriticalPlanV1 {
    int32_t weapon,warhead,damage;
    uint32_t flags,count;
    const double* samples;
    const char *weapon_name,*warhead_name;
    YR_BHouseV1 victim_owner;
    int32_t distance,incoming;
    double firepower;
} YR_BCriticalPlanV1;
typedef struct YR_BPayloadV1 {
    uint32_t struct_size,action;
    YR_TechnoRefV1 source,target; // zero source allowed; DIRECT requires target
    YR_BHouseV1 owner; // zero defaults to the current source house
    YR_BPointV1 position,destination; // world leptons, used when target omitted
    int32_t index,damage,distance; // rules array: weapon for spawn, warhead otherwise
    double vx,vy,vz;
} YR_BPayloadV1;
// ORDNANCE: first valid SET/STOP supplies 1..32 independent actions.
// The array must remain valid until the next callback. Host copies it before
// execution and revalidates each action. No nested ordnance requests.
// RECEIPT: ordinal is zero based, status YR_SIM_*, result as for payload().
enum { YR_B_TRAVEL=1, YR_B_IMPACT, YR_B_ANIM_TICK, YR_B_ANIM_DIRECT, YR_B_MAX_ACTIONS=32, YR_B_MAX_PULSE=256 };
// VOLLEY replaces native airburst targeting before any child is launched.
// kind=YR_B_BURST, position=origin, ordnance.previous=resolved aim,
// destination=original target, weapon/warhead/damage are for the child,
// range=cluster count, impact=split flag. Use space.range + air_range,
// then filter by actual world coordinates. SET value=1 and 0..4096
// SPAWN_SHOT / SPAWN_POINT actions, borrowed until the next callback.
// Invalid batch shape preserves the native volley. Once accepted each
// action has its own RECEIPT (including expired targets), no native retry.
enum { YR_B_BURST=4, YR_B_MAX_VOLLEY=4096 };
// WORLD_HIT before projectile detonation. Query only required native
// categories via at(YR_TECHNO_*, zero-based slot, out) during this
// callback. Return selection in execution order (0..limit entries),
// borrowed until next callback. Empty replaces with no hits. PASS keeps
// native. Recheck registration and ownership before each effect.
enum { YR_B_WORLD_AREA=1,YR_B_WORLD_FULL=2 };
typedef struct YR_BWorldHitV1 {
    const char* warhead_name;
    int32_t warhead,weapon,damage,aircraft,buildings,infantry,units,limit;
    int32_t (__cdecl *at)(uint32_t,int32_t,YR_TechnoRefV1*);
} YR_BWorldHitV1;
typedef struct YR_BOrdnanceV1 {
    YR_BPointV1 previous,destination;
    int32_t weapon,warhead,damage,range,impact,forced,exhausted;
    int32_t ordinal,status,result;
} YR_BOrdnanceV1;
// CELL_PULSE requires tracking YR_REF_ANIM. Each listener starts at
// the ground list head. next returns 1 object, 0 end, -1 invalid cursor.
// A null techno means a non-unit object. Reply value 1 requests normal
// animation termination; count/actions follow ORDNANCE (zero also legal).
// Try YR_B_CELL_PULSE_DIRECT at subscribe, then ordinary CELL_PULSE only
// if registration failed. Both receive stage CELL_PULSE. Only an opted-in
// listener with kind=YR_B_ANIM_DIRECT can return 33..256 actions, all
// DIRECT. Invalid or oversized batches are rejected without partial hits.
// No change to the 32-action limit on other paths or to the cursor lifetime.
enum { YR_B_CELL_PULSE_DIRECT=0x20000|YR_B_CELL_PULSE };
typedef struct YR_BOccupantV1 {
    YR_TechnoRefV1 techno;
    int32_t height,immune_to_veins,vein_proof;
} YR_BOccupantV1;
typedef struct YR_BPulseV1 {
    int32_t overlay,frame,ramp,veins,vein_damage;
    void* context;
    int32_t (__cdecl *next)(void*,YR_BOccupantV1*);
} YR_BPulseV1;
enum { YR_B_INTERCEPT_CLAIM=1,YR_B_INTERCEPT_REARM,YR_B_INTERCEPT_REPLACE };
enum { YR_B_INTERCEPT_TRACK=1,YR_B_INTERCEPT_FINISH=2,YR_B_INTERCEPT_DAMAGE=4,YR_B_INTERCEPT_ADD=8 };
enum { YR_B_SPAWN_DISTANCE=1,YR_B_SPAWN_HEIGHT=2,YR_B_SPAWN_FACE=4 };
enum { YR_B_EDGE_FIXED=1,YR_B_EDGE_RANDOM,YR_B_EDGE_CLOSEST };
enum { YR_B_DEATH_EXPLODES=1,YR_B_DEATH_CARGO,YR_B_DEATH_CRUSHED,YR_B_DEATH_DESTROY_FX,
       YR_B_DEATH_FOUNDATION,YR_B_DEATH_GLOBAL_DAMAGE };
enum { YR_B_SHIELD_HIT=1,YR_B_SHIELD_RECOVER };
enum { YR_B_SHIELD_BIND=1,YR_B_SHIELD_REMOVE,YR_B_SHIELD_REBIND };
typedef struct YR_BShieldV1 {
    uint32_t struct_size;
    int32_t points,maximum,initial,due,armor,requires_power,offline;
    int32_t absorb,pass,discard,restart,heal,interval,respawn,delay;
    int32_t pierced,shatter,initialized;
    char name[128];
} YR_BShieldV1;
// Echo owner, tick and current world point. One adjacent step only.
// STEP stays at floor or bridge height. Tracked aircraft stay airborne.
// ARC uses world Z above ground or the deck, ending at that surface.
enum { YR_B_SHIFT_STEP=1,YR_B_SHIFT_ARC=2 };
typedef struct YR_BDisplaceV1 {
    uint32_t struct_size;
    int32_t tick;
    YR_BHouseV1 owner;
    YR_BPointV1 from,to;
} YR_BDisplaceV1;
typedef struct YR_BShiftProbeV1 {
    uint32_t struct_size;
    YR_BPointV1 from;
    int32_t facing,height,airborne,bridge,deck,ground,can_enter,controlled,falling;
} YR_BShiftProbeV1;
typedef struct YR_BJetV1 {
    uint32_t struct_size;
    int32_t turn,speed,height,deviation,no_wobbles;
    double climb,crash,accel,wobbles;
} YR_BJetV1;
typedef struct YR_BInterceptV1 {
    const YR_BFlightV1 *strike,*incoming;
    YR_BHouseV1 other;
    int32_t projectile;
    uint64_t generation;
    YR_BPointV1 position; // incoming position
    int32_t invisible; // strike projectile
    double spread; // cells
} YR_BInterceptV1;
typedef struct YR_BFieldRulesV1 {
    uint32_t struct_size;
    int32_t duration,interval,maximum,decay_delay,light_delay,red,green,blue;
    double factor,light,tint;
    const char* warhead_name;
} YR_BFieldRulesV1;
// Air tracker region sample. Coordinates are map cells. No fog test.
// Distinct refs at the same cell are distinct occupants.
typedef struct YR_BAirSampleV1 {
    uint32_t struct_size;
    YR_TechnoRefV1 actor;
    YR_BHouseV1 owner;
    int32_t x,y,allied,cloaked;
} YR_BAirSampleV1;
typedef struct YR_BFieldLightV1 {
    uint32_t struct_size;
    int32_t ambient,red,green,blue;
} YR_BFieldLightV1;
typedef struct YR_BFieldV1 {
    const char* weapon_name;
    const YR_BFieldRulesV1* defaults; // borrowed only during dispatch
    int32_t level,radius; // native level, whole cells
    uint64_t generation;
} YR_BFieldV1;
typedef struct YR_BMemberV1 {
    YR_TechnoRefV1 ref;
    YR_BHouseV1 owner;
    int32_t height,airborne,building,immune_to_radiation;
} YR_BMemberV1;
// One contribution from a sampled field tile. Pass the tile and deck
// used by members, including for multi-cell foundations. expected is
// the sampled victim owner. owner is the original credited house or
// {-1,-1,current generation} for neutral damage. Omit source to suppress
// unit credit. Dead or captured emitters fall back to house credit.
typedef struct YR_BFieldHitV1 {
    uint32_t struct_size,action; // DIRECT, SPLASH or FULL_WARHEAD
    YR_TechnoRefV1 source,target;
    YR_BHouseV1 owner,expected;
    YR_BPointV1 tile;
    int32_t deck,warhead,damage,projectile; // rules indices, projectile=-1 unless FULL
} YR_BFieldHitV1;
typedef struct YR_BSurfaceV1 {
    uint32_t struct_size;
    int32_t height,land,water,bridge,deck,overlay,data;
    YR_TechnoRefV1 building;
} YR_BSurfaceV1;
// ACTION and CONDITION: -1 fall through, 0 claim failure, 1 claim success.
// Text is a borrowed ASCIIZ string. raised is the triggering event number.
typedef struct YR_BDispatchV1 {
    int32_t space,number,raised,format,argument,extra,waypoint,x,y,width,height;
    const char* text;
} YR_BDispatchV1;
enum { YR_B_VIEW_GET=0,YR_B_VIEW_OWNER,YR_B_VIEW_REVEAL,YR_B_VIEW_COVER,
       YR_B_VIEW_ADD,YR_B_VIEW_REMOVE,YR_B_VIEW_REFRESH,YR_B_VIEW_RESET };
enum { YR_B_MAP_REVEAL=1,YR_B_MAP_RESHROUD,YR_B_MAP_SIGHT,YR_B_MAP_CELL,YR_B_MAP_REDUCE };
enum { YR_B_NEW_SYSTEM=1,YR_B_NEW_PARTICLE,YR_B_NEW_ANIM,YR_B_BIND_ANIM,YR_B_END_SYSTEM,YR_B_END_PARTICLE,
    YR_B_SET_INVOKER, YR_B_NEW_INVOKED_ANIM };
// SET_INVOKER: parent=animation, source=live invoker or zero to clear.
// NEW_INVOKED_ANIM: like NEW_ANIM with target=independent invoker.
// For animation_state, source=attached techno, target=live invoker.
typedef struct YR_BAttachmentV1 {
    uint32_t struct_size,operation;
    int32_t index;
    YR_BHouseV1 owner;
    YR_TechnoRefV1 source,target;
    YR_BPointV1 position,destination;
    const struct YR_ObjectRefV1* parent;
} YR_BAttachmentV1;
// Copies the native attachment graph one edge at a time. parent_kind is
// YR_REF_* for non-Techno parents, zero if absent. Find and validate each
// parent before use. Re-read after rebind, reparenting or a game transition.
typedef struct YR_BAttachmentStateV1 {
    uint32_t struct_size,parent_kind;
    int32_t parent_id,remaining,stage,retiring;
    YR_BHouseV1 owner;
    YR_TechnoRefV1 source,target;
    YR_BPointV1 position,destination;
    char type_name[64];
} YR_BAttachmentStateV1;
// kind 1..5 matches YR_REF_*; kind 6 uses techno, 7 house,
// 8/9 use current scenario generation and the weapon/warhead array index.
enum { YR_B_ORIGIN_TECHNO=6,YR_B_ORIGIN_HOUSE,YR_B_ORIGIN_WEAPON,YR_B_ORIGIN_WARHEAD };
enum { YR_B_DELAY=1,YR_B_SKIP_UNKNOWN=2,YR_B_REFRESH_ALL=4,YR_B_REFRESH_ATTACH=8,YR_B_SAME_SOURCE=16 };
typedef struct YR_BOriginV1 {
    uint32_t struct_size,kind;
    const struct YR_ObjectRefV1* object;
    YR_TechnoRefV1 techno;
    YR_BHouseV1 house;
    uint64_t generation;
    int32_t index;
} YR_BOriginV1;
// Historical IDs describe provenance only. Never use them as live handles.
// An expired or removed object does not invalidate the layer.
// Optional source predicate for detach_from. Historical IDs are valid
// only in the supplied generation. Zero denotes absent, -1 means any.
typedef struct YR_BLayerFilterV1 {
    uint32_t struct_size;
    int32_t source_kind,origin_id,invoker_id,house_id;
    uint64_t generation;
} YR_BLayerFilterV1;
typedef struct YR_BLayerV1 {
    uint32_t struct_size,count,source_kind,channel;
    int32_t invoker_id,house_id,origin_id,delay,recreate,applied;
    int64_t start,end;
    char name[64];
} YR_BLayerV1;
// Optional effect_layer output. Set base.struct_size to sizeof the complete
// buffer. Check returned size before using the tail. base.applied describes
// committed activation, not current availability. The projection never
// consumes a timer, event or charge. Multipliers are per rule, not totals.
enum { YR_B_WATCH_LAYER=1u<<23 };
typedef struct YR_BLayerPolicyV1 {
    const YR_BLayerV1* layer;
    int32_t health,maximum,ammo,mission,queued,land,sequence,has_destination;
    int32_t moving,harvesting,human,shots,hits;
} YR_BLayerPolicyV1;
enum { YR_B_UNKNOWN_LAYER=0,YR_B_WAIT_LAYER,YR_B_LIVE_LAYER,YR_B_OFFLINE_LAYER,
       YR_B_ENDED_LAYER,YR_B_RESTART_LAYER };
typedef struct YR_BLayerInfoV1 {
    YR_BLayerV1 base;
    int32_t state,duration,shots,hits;
    int64_t projected_start,projected_end;
    double firepower,armor,speed,rof,experience;
    int32_t cloak,disable_weapons;
} YR_BLayerInfoV1;
// Optional effect_layer output. Pass actual writable bytes via the root
// struct_size. Check returned size and known==1, otherwise no timing fact.
// A live layer with zero remaining frames is ready. Read only, no timer tick.
typedef struct YR_BLayerArmorV1 {
    YR_BLayerInfoV1 base;
    int32_t known,remaining;
} YR_BLayerArmorV1;
// Optional effect_layer output for identity-sensitive visuals. Zero means
// unknown. Refresh/transfer keep the serial, a replacement starts a new one.
typedef struct YR_BLayerIdentityV1 {
    YR_BLayerArmorV1 base;
    uint64_t serial;
} YR_BLayerIdentityV1;
enum { YR_B_INDEX_ADD=1,YR_B_INDEX_REMOVE,YR_B_INDEX_MOVE };
// Stable within a scenario and its saves. Creation order includes inactive
// and waiting layers. Refresh and transfer retain serial. A new instance
// never reuses a serial, even after removal. Never persist revision or
// recipient as a handle. REMOVE reports the departed identity. A stale
// recipient cannot be dereferenced. count/revision describe the new index.
typedef struct YR_BLayerRecordV1 {
    uint32_t struct_size,count;
    uint64_t serial,revision;
    YR_TechnoRefV1 recipient;
    int32_t state; // YR_B_*_LAYER, current state on lookup
    char name[64]; // NUL-terminated, owned by this record
} YR_BLayerRecordV1;
// LAYER_INPUT kind 1: after a weapon created its projectile. actor is
// the firer, target receives the effects, instance is the weapon ID,
// type_index the warhead ID. kind 2: enemy infiltration, building is
// both actor and target, owner is the victim, other is the infiltrator.
// origin IDs are fixed by the host. SET value=1 + edits. Provide actual
// effect IDs after expanding groups; each remove ID may occur once.
// Minimum gates cumulative removal, maximum=0 removes all eligible rows.
// Entries and names are provider-owned. Keep the returned batch immutable
// until COMMIT or the next battle callback, including during rule lookups.
// add_count + remove_count <= YR_EFFECT_MAX_ITEMS. self_owned must be 0.
// Duration -1 is permanent, 0 selects the rule. Delay/recreate -1 disable.
// COMMIT: status, applied and removed counts after the single atomic edit.
typedef struct YR_BLayerDropV1 { const char* name; uint32_t minimum,maximum; } YR_BLayerDropV1;
typedef struct YR_BLayerEditV1 {
    uint32_t struct_size,flags,add_count,remove_count;
    const YR_EffectItemV1* add;
    const YR_BLayerDropV1* remove;
} YR_BLayerEditV1;
// LAYER_CHANGE is emitted only on a committed activation or end. actor
// is the recipient; instance/position remain valid for a dying recipient.
// layer is a borrowed copy; layer.count is the active count of that type
// after this batch. first and last are per type, per batch. No preview.
// SET value=1, dx=animation index+1 (0 none), optional next_layer (1..63
// bytes) on EXPIRE/DISCARD/REMOVE, dy=duration (0 rule, -1 permanent).
// Neither the one-shot nor the successor inherits attachment to the body.
// A successor preserves source IDs and starts without recursive callbacks.
// RESULT reports actual animation ID and applied successor, or negative
// YR_SIM_* failure; zero means that output was not requested.
enum { YR_B_ACTIVATE_LAYER=1,YR_B_EXPIRE_LAYER,YR_B_DISCARD_LAYER,
       YR_B_REMOVE_LAYER,YR_B_DEATH_LAYER };
// CAMPAIGN kind 1 ranking, 2 briefing, 3 next mission. instance is
// 0..2 for easy, medium, hard and 3..6 for the four ranking text keys.
// Staging a text key copies at most 30 bytes before this callback returns.
// LOAD_SETTINGS: kind=640 or 800. read(scope,key) reads the current
// mission (0) or Defaults (1). SET value=1 writes absolute dx,dy.
// Optional successful asset names are copied, never retained.
typedef struct YR_BLoadV1 {
    const char *mission,*background,*palette;
    int32_t x,y;
    int32_t (__cdecl *read)(int32_t scope,const char* key,char* out,uint32_t capacity);
} YR_BLoadV1;
typedef struct YR_BLayoutV1 { const char *background,*palette; } YR_BLayoutV1;
typedef struct YR_BCampaignV1 {
    const char *mission,*briefing_key,*normal,*alternate,*text_key;
    int32_t retry;
    int32_t (__cdecl *flag)(int32_t global_scope,int32_t index,int32_t* out);
    int32_t (__cdecl *set_key)(const char*);
} YR_BCampaignV1;
enum { YR_B_AUDIO_PLAY=1,YR_B_AUDIO_PLAY_AT,YR_B_AUDIO_STOP,YR_B_AUDIO_LIVE,YR_B_AUDIO_VOLUME };
enum { YR_B_PIXEL=1,YR_B_LINE,YR_B_FILL };
typedef struct YR_BPrimitiveV1 {
    uint32_t shape,color; // RGB565. Coordinates are relative to tactical viewport.
    int32_t x,y,x2,y2;
} YR_BPrimitiveV1;
// MOTION / MOTION_PLAN original flags. A spawned rocket can already be
// rising vertically before the locomotor reports it as airborne.
enum { YR_B_MOTION_MISSILE=1 };
// MOTION is a local read-only observation at the already scheduled unit
// update. instance is the native ID, kind is the RTTI category. Discard
// history on removal, generation change, missed frames or type change.
// sample is valid only in this callback. FLH -32768..32767. Use flags
// bit 0 for turret-relative offsets, bit 1 to request drop-pod state.
// Never use viewer-specific values to make simulation decisions.
// MOTION_PLAN is the separate synchronized simulation opportunity. It
// exposes the same pose without viewer, selection or hover information.
// On removal forget history, replies are ignored. Otherwise SET value=1,
// emissions/count (1..32). Each row supplies either one resolved asset
// or 2..256 alternatives for one uniform scenario draw. The host copies
// every candidate before the first creation. No draw for malformed rows
// or singleton lists. Use ANIM_DRAW to apply local visibility afterwards.
// MOTION_RESULT returns one status per row, in order, with no retry.
typedef struct YR_BEmissionV1 {
    YR_BPointV1 position;
    uint32_t count;
    const int32_t* animations;
} YR_BEmissionV1;
// TRAIL_PLAN, kind PROJECTILE (committed path) or DEBRIS (VoxelAnim).
// Only DEBRIS supplies a borrowed rules ID and a removal notice. Bullets
// use RETIRE. The generation belongs to the scenario even without a house.
// Local hide/visibility and house_rgb must not influence animation plans.
typedef struct YR_BFreeTrailV1 {
    uint32_t struct_size;
    int32_t removed,invisible,house_rgb; // 0xRRGGBB, -1 if ownerless
    uint64_t generation;
    const char* type_name;
    YR_BPointV1 source;
    int32_t rebase; // managed trajectory relocated its origin this tick
} YR_BFreeTrailV1;
typedef struct YR_BMotionSampleV1 {
    uint32_t struct_size;
    YR_BPointV1 point;
    int32_t underground,drop_pod,observer,allied,sensed,shrouded,fog;
} YR_BMotionSampleV1;
// Optional local-presentation sample. Never supplied to a simulation motion
// plan. Advertise the full byte count and verify it before using house_rgb.
typedef struct YR_BMotionColorV1 {
    YR_BMotionSampleV1 base;
    int32_t house_rgb; // 0xRRGGBB or -1 if no color is available
} YR_BMotionColorV1;
typedef struct YR_BMotionV1 {
    const char* name;
    int32_t removed,mission,moving_order,cloaked,uncloaking,selected,hovered;
    int32_t airborne,spawn_owner,body,turret;
    int32_t (__cdecl *sample)(YR_BPointV1 flh,uint32_t flags,YR_BMotionSampleV1*);
} YR_BMotionV1;
typedef struct YR_BStampV1 {
    int32_t animation,frame,x,y,brightness,translucency;
} YR_BStampV1;
// One viewport worth of source pixels per provider and render pass.
// Tightly packed 0xAARRGGBB. The host never retains or exposes a surface.
typedef struct YR_BRasterV1 {
    uint32_t struct_size;
    int32_t x,y,width,height;
    uint32_t count;
    const uint32_t* pixels;
} YR_BRasterV1;
// Visible trail segments only. x/y are tactical pixels and z is the
// original world height in leptons. Borrowed for this call, no simulation.
typedef struct YR_BTrailSegmentV1 {
    uint32_t struct_size;
    YR_BPointV1 a,b;
    uint32_t rgb,thickness,opacity; // 0xRRGGBB, radius 1..4096, alpha 1..256
} YR_BTrailSegmentV1;
typedef struct YR_BRenderV1 {
    int32_t width,height,camera_x,camera_y;
    // Foreground only, immediately consumed. At most 4096 primitives/provider.
    int32_t (__cdecl *draw)(const YR_BPrimitiveV1*,uint32_t);
    // Screen-local indexed art, no simulated animation. Uses the same
    // budget. Translucency 0,25,50,75. Brightness 0..4000.
    int32_t (__cdecl *stamp)(const YR_BStampV1*,uint32_t);
    int32_t (__cdecl *project)(YR_BPointV1 world,YR_BPointV1* screen);
    int32_t (__cdecl *blend)(const YR_BRasterV1*);
    // YR_B_RENDER only. original is the available YR_BRenderV1 byte
    // count, zero on legacy hosts. Never inspect this tail on MARKER.
    // One primitive per segment. Returns the number of accepted segments.
    int32_t (__cdecl *lasers)(const YR_BTrailSegmentV1*,uint32_t);
} YR_BRenderV1;
// MARKER is local and synchronous, only for visible actors. position.x/y
// are tactical pixels. render is borrowed only within this callback.
// BEFORE accepts a hide mask (0..7). AFTER ignores replies.
// Per provider and pass, up to 128 primitives and 65536 blended pixels.
enum { YR_B_MARKER_BEFORE=1,YR_B_MARKER_AFTER };
enum { YR_B_MARKER_SELECTED=1,YR_B_MARKER_HOVER=2,YR_B_MARKER_NATIVE=4,
    YR_B_MARKER_OBSERVER=8,YR_B_MARKER_ALLY=16,YR_B_MARKER_OWN=32,YR_B_MARKER_DETAILS=64,YR_B_MARKER_BOUNDS=128 };
// To opt into the optional tail, subscribe to YR_B_MARKER_WITH_DETAILS.
// On an older host a zero handle allows retrying plain YR_B_MARKER.
// Both deliver YR_B_MARKER. Check DETAILS and each callback before use.
// measure uses PH_VALUE_* or SHIELD. portrait draws an authorized member
// at tactical pixel coordinates (60x48). seat=-1 for this object or a
// passenger, otherwise the current garrison index. Per provider and pass
// at most 32 reads and 22 portraits. Both return 1 on success only
// and expire when the callback returns. Never save either function.
// SHIELD index 0 reports HP/strength. Optional index 1 returns signed
// BracketDelta in current and 1 in maximum. Older hosts return 0.
enum { YR_B_MARKER_WITH_DETAILS=0x10000|YR_B_MARKER,YR_B_MARKER_SHIELD=19 };
typedef int32_t (__cdecl *YR_BMeasureV1)(int32_t kind,int32_t index,int32_t* current,int32_t* maximum);
typedef int32_t (__cdecl *YR_BPortraitV1)(const YR_TechnoRefV1*,int32_t seat,int32_t x,int32_t y);
enum { YR_B_HIDE_BAR=1,YR_B_HIDE_BOARD=2,YR_B_HIDE_PIPS=4 };
// BAR_LOCAL never overrides fog, disguise, the native hide mask or pips.
// SHOW: only when otherwise not drawing a bar. SET 1 requests a normal
// bar. FILL: before the native fill loop. original is the packed native
// fill. SET YR_BarFill(count,translucency) or PASS. Never change health.
enum { YR_B_BAR_SHOW=1,YR_B_BAR_FILL=2 };
typedef struct YR_BBarLocalV1 {
    int32_t strength,maximum,length; // length 0 for SHOW
    uint32_t flags; // YR_B_MARKER_* visibility/ownership flags
} YR_BBarLocalV1;
// Counts 0..length. Translucency applies only to the final filled cell.
// Low two bits encode 0/25/50/75 percent; invalid input cannot mean hide.
static inline int32_t YR_BarFill(int32_t count,int32_t translucency) {
    if (count<0 || count>0x1fffffff || translucency<0 || translucency>75 ||
        translucency%25 || (!count && translucency)) return -1;
    return count*4+translucency/25;
}
static inline int32_t YR_BarFillValid(int32_t value,int32_t length) {
    return length>0 && value>=0 && value/4<=length && (!value || value>=4);
}
// VISIBLE_ART: at most once per visible actor per tactical paint. No
// simulation writes. kind carries MARKER_SELECTED/HOVER/NATIVE/OBSERVER/
// ALLY/OWN bits. position and horizontal bounds are tactical pixels.
// The host supplies actual geometry only, never a selection-box estimate.
// weapon_slots bounds actor(ref,slot) queries; gaps are legal. Occupying
// fire uses occupy_range (leptons) instead of a slot. Check flags first.
enum { YR_B_ART_BOUNDS=1,YR_B_ART_VOXEL=2,YR_B_ART_OCCUPY=4 };
typedef struct YR_BLocalShapeV1 {
    uint32_t struct_size;
    int32_t x,y,frame; // centered tactical pixels, nonnegative frame modulo frame count
    char image[64],palette[64]; // terminated SHP and PAL basenames, no paths
} YR_BLocalShapeV1;
typedef struct YR_BVisibleArtV1 {
    uint32_t struct_size,flags;
    int32_t left,right; // [left,right), only with BOUNDS
    int32_t weapon_slots,occupy_range;
    // Synchronous, provider-scoped. Up to 128 requests per pass. Return
    // 1 on submission, 0 if invalid, unavailable or exhausted. No fallback
    // palette. Neither side retains pointers past this callback.
    int32_t (__cdecl *stamp)(const YR_BLocalShapeV1*);
} YR_BVisibleArtV1;
// Optional presentation only. One complete run, ordered frame indices, or
// a normalized single frame (0..10000). Names and arrays are borrowed.
enum { YR_B_MARKER_SPRITES=256, YR_B_MARKER_GLYPHS=21 };
typedef struct YR_BMarkerRunV1 {
    uint32_t struct_size, count;
    char image[64],palette[64];
    int32_t x,y,step_x,step_y,align,above,ratio;
    int32_t frames[YR_B_MARKER_GLYPHS];
} YR_BMarkerRunV1;
typedef struct YR_BMarkerV1 {
    const YR_BRenderV1* render;
    uint32_t flags;
    int32_t strength,maximum,offset;
    YR_BMeasureV1 measure;
    YR_BPortraitV1 portrait;
    // Optional tail, valid only with BOUNDS. Native selection prism in tactical pixels.
    int32_t left,top,right,bottom;
    // Only when SPRITES is set during AFTER. Building bracket points are
    // top, left top, left bottom, bottom, right bottom, right top.
    int32_t (__cdecl *sprites)(const YR_BMarkerRunV1*);
    const YR_BPointV1* brackets; // Six borrowed points, buildings only.
} YR_BMarkerV1;
enum { YR_B_AI_QUERY=0,YR_B_AI_START,YR_B_AI_RESUME,YR_B_AI_PAUSE,YR_B_AI_CANCEL,
       YR_B_AI_PLACE,YR_B_AI_NODE,YR_B_AI_ATTEMPTS,YR_B_AI_PREPARED,YR_B_AI_SELL };
// AI_SELL requires a YR_BSaleV1 prefix, base.struct_size=sizeof(YR_BSaleV1).
// subject, owner, type index and expected_id must match a live AI defense.
// 1 acknowledges submission, not completed demolition.
// LAND_SITE follows SITE for conventional land structures and requires
// native placement validation. AI_PREPARED is a read-only AI_NODE query.
// result=1 when this node is ready for an independent defensive line.
// The caller handles the current_id=-2 terminator.
typedef struct YR_BProductionV1 {
    uint32_t struct_size,action;
    YR_BHouseV1 owner;
    int32_t kind,index; // YR_TECHNO_* and index. NODE/ATTEMPTS: building type and node ordinal.
    int32_t x,y,expected_id,attempts;
} YR_BProductionV1;
typedef struct YR_BSaleV1 {
    YR_BProductionV1 base;
    YR_TechnoRefV1 subject;
} YR_BSaleV1;
typedef struct YR_BProductionStateV1 {
    uint32_t struct_size;
    int32_t credits,power,drain,difficulty,nodes,naval,build_category,price;
    int32_t current_id,progress,suspended,finished,placed,x,y,attempts,result;
} YR_BProductionStateV1;
enum { YR_B_SHARED=0,YR_B_MAIN,YR_B_INDEPENDENT,YR_B_BARRACKS,YR_B_AIRFIELD };
enum { YR_B_TEST_BUILD=1, YR_B_TEST_SITE=2 };
typedef struct YR_BFactoryV1 {
    uint32_t struct_size;
    int32_t level,cost,can_build,legal,adjacent,power,drain;
    int32_t output,usage,present,outstanding,pending,progress,suspended,finished;
    int32_t current_id,current_kind,current_type,pending_kind,pending_type;
} YR_BFactoryV1;
// LINE_CHECK is before Factory::Set changes the queue. For AI owners
// only. 0 defers the operation. LINE_CHANGE is notification only.
// instance=factory ID. kind/type_index are proposed product for CHECK,
// operation for CHANGE is in line.reason. Never retain an array ordinal.
enum { YR_B_ASSIGNED=1,YR_B_CANCELLED,YR_B_CONSUMED,YR_B_EXITED,
       YR_B_DETACHED,YR_B_FACTORY_GONE,YR_B_REPLACED };
typedef struct YR_BLineV1 {
    uint32_t struct_size;
    int32_t total,id,reason,product,kind,index,outstanding,progress,pending,suspended,finished;
    YR_BHouseV1 owner;
} YR_BLineV1;
// TINT: original/current and accepted return are packed RGB565. The four
// palette entries are raw 0xRRGGBB bytes, -1 for missing/out of bounds.
// flags identify current effects. Tint never overrides shroud visibility.
enum { YR_B_IRON=1,YR_B_FORCE=2,YR_B_BERSERK=4,YR_B_AIRSTRIKE=8 };
typedef struct YR_BTintV1 {
    int32_t iron,force,berserk,airstrike;
    uint32_t flags;
} YR_BTintV1;
// COLORIZE is local, including units without an active native tint.
// kind identifies the final draw. Respond with packed RGB565 (original
// to preserve) and dx = additive lighting in thousandths, -4000..4000.
// Indexed vehicle parts are tinted together at composition.
enum { YR_B_COLOR_SHP=1,YR_B_COLOR_VOXEL,YR_B_COLOR_TURRET,YR_B_COLOR_VEHICLE,YR_B_COLOR_ATTACHMENT };
typedef struct YR_BColorV1 {
    YR_BTintV1 effects;
    int32_t brightness,observer,player_slot,owner_slot,allied;
} YR_BColorV1;
// MAP_IMPACT: one synchronous decision per explosion, before cell effects.
// type_index=warhead, position=leptons. For one synchronized sample return
// STOP with value=YR_B_REQUEST_ROLLS and no map_change. The same listener
// is called again with current=YR_B_ROLLS_READY and map_impact.roll.
// SET 1 with a map_change valid until the next callback. -1 keeps each
// native field. ore is levels per spread cell (0 suppresses native ore
// loss). crate is a native type index. Lighting uses percentages 0..400.
// A direct single-target hit has no area ore pass.
typedef struct YR_BMapChangeV1 {
    uint32_t struct_size;
    int32_t ore,crate,ambient,red,green,blue;
} YR_BMapChangeV1;
typedef struct YR_BEventV1 {
    uint32_t struct_size,stage;
    int32_t tick,instance,kind,type_index; // instance ID, current scenario only
    // Projectile, weapon, warhead and system type identifiers
    // use Fetch_ID. Particle type_index is -1, use data.scene.type_name.
    // Other type_index values use their native type array.
    YR_BHouseV1 owner;
    YR_TechnoRefV1 actor,target;
    YR_BPointV1 position; // world leptons; screen pixels for DRAW, cells for map actions
    int32_t original,current; // immutable native value and current reduction
    union {
        struct { int32_t low,high,a,b; double x,y; } unit_rule;
        struct { int32_t requested,available,price,purifiers,balance;
                 double multiplier,bonus,stock; } harvest;
        YR_BFlightV1 flight; // CREATE..RETIRE
        // ANIM_POLICY only. Flags qualify the historical invoker house and
        // finite, nonnegative multiplier. Neither may be guessed from owner.
        // The host matches stage=max(delay-1,1) with overflow-safe math and
        // owns accumulator, first-hit firepower, attribution and lifetime.
        struct {
            const char* type_name;
            YR_BHouseV1 invoker_house;
            double damage,firepower;
            int32_t stage,delay,loop_start,loop_end,end;
            uint32_t flags;
        } anim_policy;
        struct {
            int32_t credits; // actual refund, >=0
            int32_t (__cdecl *weapon_rof)(int32_t ordinal); // only with kind=YR_B_GRIND_ROF
        } grind_result;
        struct { const char* type_name; int32_t facing,falling; } shift;
        struct { const char* type_name; const char* native_name; } shield_profile;
        YR_BFieldV1 field;
        YR_BInterceptV1 intercept;
        YR_BLayerPolicyV1 layer_policy;
        const YR_BLayerRecordV1* ordered_layer;
        struct {
            const char* type_name;
            int32_t range,only_enemy,controlled,tracked,limit;
        } descent;
        struct {
            const YR_BShieldV1* before;
            const char* warhead_name;
            int32_t raw,distance,points,due,hull;
        } shield_plan;
        struct { const char* type_name; int32_t default_edge; } edge;
        struct { const char* type_name; YR_BPointV1 focus; int32_t flight_level; } air_spawn;
        struct { const char* type_name; int32_t maximum,water,emp; } fall;
        struct {
            const char *type_name,*warhead_name;
            int32_t mission,queued,maximum,passengers,building,weapon;
            double modifier;
        } death;
        struct { const char* weapon_name; int32_t charge,stage,gattling; } shot_damage;
        struct { const char* warhead_name; const YR_BJetV1* defaults; } jet;
        struct {
            const char* name;
            int32_t aircraft,buildings,infantry,units;
            int32_t (__cdecl *at)(uint32_t,int32_t,YR_TechnoRefV1*);
            int32_t (__cdecl *eligible)(int32_t x,int32_t y);
        } pick;
        struct { const YR_BLayerV1* layer; int32_t first,last,cloaked,animation,successor; } change;
        struct { const char* name; YR_BHouseV1 other; int32_t status,applied,removed; } edit;
        struct {
            const char *type_name,*weapon_name;
            int32_t mission,queued,human,team,firing,navigating,focus_kind,context;
            int32_t estimated,health,controlled;
            int32_t rearm,burst;
            const char* projectile_name; // borrowed, null for no projectile
        } order_policy;
        struct {
            const char* type_name;
            YR_BPointV1 origin;
            int32_t mission,queued,full_control,airborne,goal_kind;
            int32_t range; // effective native guard range, leptons; positive on new hosts
        } route;
        struct {
            const char *type_name,*weapon_name;
            int32_t mission,status,ammo,burst,rof,range,ordinal,total;
            uint32_t flags;
        } run;
        YR_BKillV1 kill;
        struct { const YR_BKillV1* details; YR_BHouseV1 viewer; const char* type_name; int32_t observer; } local_loss;
        YR_BTintV1 tint;
        YR_BColorV1 color;
        YR_BAlertV1 alert;
        // RELOAD_DURATION: original is the positive native delay after
        // applying the pip increment. kind=1 only for an explicit empty
        // reload. rank=0 rookie, 1 veteran, 2 elite. SET/STOP 1..INT32_MAX.
        struct { int32_t rounds,capacity,rank; } reload;
        struct {
            YR_BPointV1 projectile,location;
            YR_BHouseV1 recipient;
            int32_t warhead,damage,distance,capacity,airborne,layer;
            float spread;
            // Optional within the V1 union. Zero on earlier hosts.
            uint32_t flags; // YR_B_CRIT_PREQUALIFIED: original target passed POLICY_EFFECTS
        } impact_ammo;
        // GUARD_MODE: after native gunner area guard eligibility. SET
        // 0 to downgrade to guard. mode is the current gunner weapon.
        struct { int32_t mode,human,passengers; } guard;
        // FALLBACK: 0 forces primary before ordinary native secondary
        // decisions, 1 retains the native choice. Explicit and low ammo
        // overrides have priority. kind=target RTTI, layer=-1 unknown.
        struct { int32_t primary,secondary,projectile,aa,airborne,layer,
            rounds,cost,available; } fallback;
        // SPLIT_TARGETS uses flight, type_index=parent projectile type.
        // SET 1 uses parent AA eligibility, 2 uses the child weapon
        // including AAOnly. 0 preserves native filtering. Before RNG.
        YR_BCombatV1 combat; // targeting, damage, EFFECT
        YR_BPlanV1 plan; // NODE..ORDER_RESULT
        struct { YR_BHouseV1 subject,viewer; const char* type_name; const char* country;
            int32_t relation; } audience;
        // INVOKER observes explicit assignment (including clear), with
        // owner=origin house and target=invoker. Keep any historical
        // attribution in simulation module state until DESTROY. Reference
        // expiry clears the live target without erasing that attribution.
        // ANCHOR at attachment: 0 preserve offset, 1 object origin, 2 floor.
        // ANIM_DAMAGE sets amount; ANIM_HIT selects credit after a positive tick.
        // scene.frame=stage, layer=end, resource=damage weapon ID or -1.
        // HIT bits 1 use invoker, 2 fallback to attached techno, 4 fallback
        // to building for building anims, 8 preserve explicit house on weapon.
        // HIT reply.owner optionally replaces the house on both paths.
        // Requires a current house key and implies bit 8.
        // KEEP_ANIM=1 preserves a temporarily hidden attachment only.
        // EXTEND_FRAME=1 permits a clipped local draw beyond the usual
        // screen margin. position.x/y in pixels. Both use scene.type_name.
        // All seven stages: actor=attached techno, target=invoker.
        // ANIM_DRAW local only: value=2 hide or 1 apply. dx=tile spacing
        // 0 native or 1..32767, dy=1 align center, count=0 native or
        // 1..4 opaque/25/50/75% (non-Translucent only). Borrowed name.
        // kind bits 1 parent in limbo, 2 hidden, 4 AltPalette. For a
        // house remap pass reply.owner and vz=0 unlit or 1 lit. SPRITE
        // may still override the converter with an explicit scheme/file.
        struct { const char* name; YR_BHouseV1 parent_owner,viewer;
            int32_t stage,frames,level,cloaked,sensed,tiled,observer,allied,invoker_allied,translucent;
        } anim_draw;
        YR_BSceneV1 scene; // presentation (except KEY), SPAWN..DESTROY
        struct { const char* name; int32_t first,second,enemy; } trigger;
        struct { const char* name; } drop;
        struct { const char* actual_name; const char* requested_name; int32_t requested; } match;
        struct { int32_t human,remaining; } scan;
        // SCAN_DELAY after native jitter, SET the final countdown. No
        // new RNG draw. base preserves the existing combat prefix.
        struct { YR_BCombatV1 base; uint8_t human,area,attack_move; int8_t jitter;
            int32_t mission,normal_delay,guard_delay; } cycle;
        struct { YR_BHouseV1 viewer; int32_t relation,side,observer,automatic;
            const char* name; int32_t fps,threshold; } notice;
        struct { int32_t delay,occupied,slots; YR_BPointV1 render; } sparkle;
        // INFANTRY_RATE: once per firing decision, before the shot.
        // reason=-1 absent, 0 ready, 2 facing, 3 rearm, 4 rotating.
        // SET -1/0/+1 to decay/hold/advance one native step. Positive
        // requires an enabled, undeployed gun and one of those four
        // fire statuses. No references survive the callback.
        struct { int32_t weapon,reason,stage,stages,value,deployed,locked,can_rise; } rate;
        // WATER_SEQUENCE only in water or beach off bridge. SET 0
        // keeps native mapping, 1 retains land, 2 selects wet attack
        // for secondary standing/prone fire. Missing sequence falls
        // back to available source. weapon=-1 for non-firing actions.
        struct { int32_t land,action,mapped,weapon,source_count,
            mapped_count,wet_count; } water;
        struct { float distance; int32_t minimum,range,weapon,default_radius; } dispersion;
        struct { YR_TechnoRefV1 initial; int32_t weapon,warhead,armor,legal;
                 int32_t shield,building,ordinal,limit; double versus; } fragment;
        struct { int32_t active,strength,sinking,autocreate,entering,draining,bunker,locomotor; } recruit;
        struct { int32_t amount,warhead,armor,distance; } signed_damage;
        YR_BActionV1 action; // team and map
        YR_BLoadV1 load;
        YR_BCampaignV1 campaign;
        YR_BRenderV1 render;
    YR_BMotionV1 motion;
    YR_BFreeTrailV1 trail;
    struct { int32_t ordinal,animation,created,status; } emission;
        YR_BDispatchV1 dispatch;
        YR_BLineV1 line;
        YR_BQueueV1 queue; // QUEUE_*, SURVIVE, SALE
        YR_BStepV1 step; // STEP
        YR_BChainResultV1 successor;
        struct { YR_BSuperV1 state; uint32_t count; const double* samples; } rolls;
        YR_BSuperV1 super_state; // LAUNCH_CHECK, LAUNCH_RESULT
    struct { YR_BSuperV1 state; int32_t tech_level; } eligibility; // SW_ELIGIBLE
    struct { int32_t delta; } dependency;
    struct { int32_t iq,minimum,campaign; } super_cycle;
        struct { int32_t site_type,slot,weapon,self,linked; } cannon; // kind=YR_B_PULSE_*
        YR_BPictureV1 picture; // VOXEL..SPRITE
        YR_BPictureViewV1 picture_view;
        YR_BSHPViewV1 shp_view;
        YR_BUnitArtV1 unit_art;
        YR_BBadgeInputV1 badge;
        // SEQUENCE_RATE: accepted Do_Action only, after wet/air mapping.
        // kind is the final DoType. original is its raw delay. Reply with
        // nonnegative raw ticks (0 still), dx=0 inherit normalization,
        // 1 raw, 2 normalize by synchronized game speed. PASS preserves both.
        struct { int32_t normalized,game_speed,frames; } sequence_rate;
        YR_BOrdnanceV1 ordnance;
        YR_BCriticalPlanV1 critical_plan;
        YR_BWorldHitV1 world_hit;
        struct {
            int32_t weapon,warhead,damage; // Fetch_ID or -1, signed amount
            uint32_t flags,count;
            const double* samples;
            const char *weapon_name,*warhead_name;
            YR_BHouseV1 victim_owner;
            int32_t distance,incoming; // direction -1 when unavailable
        } trigger_plan;
        struct {
            const char *type_name,*weapon_name;
            int32_t mission,configured,slot,reverse_slot;
            int32_t bearing,primary,secondary,distance;
            int32_t in_range,reverse_error; // -1 not queried, -2 unarmed
            union {
                struct { int32_t zone,target_zone; };
                double native_score; // BONUS_REAL only; same ABI bytes
            };
            int32_t turret,building;
        } search;
        struct {
            YR_TechnoRefV1 previous;
            YR_BHouseV1 original_owner;
            int32_t count,capacity,infinite,next_capacity,next_infinite,berserk;
            const char* next_name;
        } control;
        YR_BPulseV1 pulse;
        YR_BPathV1 path; // PATH, OBSTACLE
        YR_BInputV1 input; // KEY
        struct { const char* mission; const char* text_key; int32_t x,y; } briefing;
        struct {
            const char* warhead;
            YR_BHouseV1 victim;
            double verses;
            int32_t amount,distance,health,maximum,source_health,source_maximum;
            int32_t armor,projectile;
            uint8_t relation,rank,self,berserk,neutral,asleep,affects_enemies,harmless;
            int32_t incoming,facing;
        } hit_policy;
        // HIT_RELEASE / HIT_CHANGE only. Same prefix through amount.
        // Old hosts zero the unused distance word. No union growth.
        struct {
            const char* warhead;
            YR_BHouseV1 victim;
            double verses;
            int32_t amount;
            uint32_t flags; // YR_B_CRIT_PREQUALIFIED
        } hit_transfer;
        YR_BPageV1 page;
        YR_BMarkerV1 marker;
        YR_BBarLocalV1 bar_local;
        const YR_BVisibleArtV1* visible_art;
        YR_BScheduleV1 schedule;
        struct { const uint16_t* text; int32_t ticks,scheme,locked; } ui_text;
        struct {
            const char* warhead;
            double roll;
            int32_t damage,crate_count,ambient,red,green,blue;
        } map_impact;
        YR_BClickTestV1 click;
        struct { const char *primary,*candidate; int32_t primary_mode,candidate_mode; } type_match;
        // SETTLED_SHIELD only. original remains the actual nonnegative loss.
        // When the full member is present, display is the signed shield hit
        // after damage limits, before available HP. Zero suppresses the label
        // (e.g. forced break). A repair can have original=0 and display<0.
        // Older hosts leave struct_size zero. Fall back to positive loss.
        struct { uint32_t struct_size; int32_t display; } shield_settled;
    } data;
} YR_BEventV1;
// SET passes a checked scalar to the next listener. STOP accepts and ends.
// Observation stages ignore all replies. FLIGHT/COLLISION, ATTRIBUTION and KEY accept
// the first valid choice only. Never throw, mutate host state or re-enter.
// IMPACT_STYLE (simulation), type_index=warhead ID, scene.type_name
// borrowed warhead name. instance=bullet, resource=damage, frame=land,
// layer=flags, palette/brightness=min/max debris, facing=voxel type count.
// Use kind HIT_ART for animation, FRAGMENTS for debris and WATER_ART
// for Combat_Anim callers choosing a single splash. Lists are borrowed
// until the next callback. All animation indices refer to current assets.
// HIT_ART mode KEEP overrides z only. z_adjust=0 uses the asset default,
// INT32_MIN uses native depth. scatter_min/max in leptons, -1/-1 to
// inherit native displacement. A caller may suppress interval ticks.
// FRAGMENTS supports OMIT, PICK (one animation per fragment) or VOXELS
// (ordered native type slots, min/max inclusive, repeat=0 stops after
// one pass). Only a validated plan uses inclusive total min and max.
enum { YR_B_HIT_ART=1,YR_B_FRAGMENTS,YR_B_WATER_ART };
enum { YR_B_ART_KEEP=0,YR_B_ART_OMIT,YR_B_ART_PICK,YR_B_ART_ALL,YR_B_ART_DAMAGE,YR_B_ART_VOXELS };
enum { YR_B_WET_CELL=1,YR_B_SURFACE_SHIP=2,YR_B_NATIVE_SPLASH=4,YR_B_INVISIBLE_SHOT=8,
    YR_B_CONVENTIONAL=16,YR_B_ART_CAP=256 };
typedef struct YR_BFragmentRangeV1 { int32_t slot,minimum,maximum; } YR_BFragmentRangeV1;
typedef struct YR_BImpactStyleV1 {
    uint32_t struct_size,mode,count,repeat;
    int32_t z_adjust,scatter_min,scatter_max,damage_step;
    const int32_t* animations;
    const YR_BFragmentRangeV1* ranges;
} YR_BImpactStyleV1;
// DEBRIS_IMPACT (simulation) and EXTRA_SHADOW (presentation) identify
// kind ANIMATION or DEBRIS by type_index and scene.type_name. For impacts,
// position is the landing point, scene.resource=damage, frame=warhead,
// layer bit 0=exposed water, bit 1=meteor. Borrowed animation lists expire
// at next callback. Empty list suppresses that effect. Wake samples one,
// splash uses last unless RANDOM_SPLASH. FULL_BLAST needs a simple bullet
// asset index. EXTRA_SHADOW: SET 0 hides, 1 retains the native ground copy.
enum { YR_B_EXPLODE_WATER=1,YR_B_FULL_BLAST=2,YR_B_RANDOM_SPLASH=4 };
typedef struct YR_BLandingV1 {
    uint32_t struct_size,flags,wake_count,splash_count;
    int32_t projectile;
    const int32_t* wakes;
    const int32_t* splashes;
} YR_BLandingV1;
// FLIGHT_RULES: optional, read-only profile by projectile type_index.
// Borrowed until next callback, no pointers or catalog ordinals saved in shots.
// Segment counts and timers are simulation ticks. Distances are leptons.
enum { YR_B_FLOW_MAX=32 };
typedef struct YR_BFlightRulesV1 {
    uint32_t struct_size;
    int32_t pass,local,warhead,damage,delay,initial;
    double attenuation,edge;
    int32_t radius,interval,lost,houses,sync,silent;
    int32_t cycles,start,range,separate,suicide,force,fromFirer;
    int32_t weapons,groups;
    int32_t weapon[YR_B_FLOW_MAX],burst[YR_B_FLOW_MAX],count[YR_B_FLOW_MAX],wait[YR_B_FLOW_MAX];
    int32_t atTarget,skipHeight,head,segments,minimum,maximum,firepower;
    int32_t turnCount,turnAnim[YR_B_FLOW_MAX];
    int32_t barriers,retarget,location,tendency,holistic,marginal,repeat,face;
    YR_BPointV1 offset;
    // Bombard launch corrections. Lead is bounded in simulation frames.
    YR_BPointV1 aim_offset,rotation_axis;
    int32_t bombard,lead,lead_max,mirror,inaccurate;
    double height,fall,gravity,fan;
    int32_t interceptable,house_mask[YR_B_FLOW_MAX];
    char armor[96];
} YR_BFlightRulesV1;
// Optional tail for Bombard. A provider with this prefix supplies the
// unshifted fraction and random half-width, both expressed as ratios.
typedef struct YR_BBombardRulesV1 {
    YR_BFlightRulesV1 base;
    double percent,shift;
} YR_BBombardRulesV1;
// Optional FLIGHT_RULES tail for a managed physical projectile stopped
// by a vehicle or building. Positive radius in leptons, inclusive in 3D.
// Zero, a shorter prefix or an invalid radius keeps the clipped endpoint.
typedef struct YR_BContactRulesV1 {
    YR_BBombardRulesV1 bombard;
    int32_t target_snap_distance;
} YR_BContactRulesV1;

typedef struct YR_BExtraRowV1 { int32_t warhead,damage,full; double chance; } YR_BExtraRowV1;
typedef struct YR_BExtraPlanV1 {
    uint32_t struct_size,rows,weight_rows,rolls;
    const YR_BExtraRowV1* entries; // rows 1..32; chance=-1 skips the draw
    const uint32_t* weights; // row-major weight_rows * rows, 0..INT32_MAX
    const double* roll_chances; // rolls 0..32; empty means one weighted roll
    int32_t projectile; // host dummy projectile for full detonations
} YR_BExtraPlanV1;
typedef struct YR_BReplyV1 {
    uint32_t struct_size;
    int32_t value;
    double vx,vy,vz; // FLIGHT: VELOCITY only
    union {
        const YR_BFlightRulesV1* flight_rules;
        const YR_BExtraPlanV1* extra_warheads;
        const YR_TechnoRefV1* selection; // KEY: valid until next callback
        const YR_BPayloadV1* actions; // ORDNANCE: same lifetime
        const YR_BRangeV1* ranges; // INITIAL/PATH: same lifetime
        const YR_BJetV1* jet; // JET_PROFILE, borrowed until next callback
        const struct YR_ObjectRefV1* projectiles; // INTERCEPT_AREA, same lifetime
        const YR_BShadowLayerV1* layers;
        const YR_BSuccessorV1* successors;
        const YR_BLayoutV1* layout;
        const char* palette_file;
        const char* shape_file;
        const char* next_layer;
        const YR_BLayerEditV1* edits;
        const YR_BEmissionV1* emissions;
        const YR_BNoticeV1* notice;
        const YR_BPointV1* offsets; // SPARKLES only
        const YR_BSowV1* sow;
        const YR_BBadgeV1* badge;
        const YR_BImpactStyleV1* impact_style;
        const YR_BLandingV1* landing;
        const YR_BMapChangeV1* map_change;
        const int32_t* animations; // RANK_EFFECT, borrowed until next callback
        int32_t impact_damage; // TERMINAL only
        int32_t air_delay; // AIR_RUN only
        const YR_BFuseV1* fuses; // FUSE: same lifetime, up to 4096 entries
        const char* shield_name; // NUL within 128 bytes, borrowed until next callback
        const YR_BDisplaceV1* displace; // borrowed until next callback
        const YR_BFieldLightV1* field_light; // borrowed until next callback
        const uint16_t* tip_text; // TOOLTIP: borrowed until next callback, no NUL
    };
    uint32_t count; // 0 consumes the key without changing selection
    YR_TechnoRefV1 target; // FLIGHT/RETARGET: checked live techno
    YR_BHouseV1 owner; // ATTRIBUTION / ANIM_HIT: checked damage owner
    int32_t dx,dy; // BRIEFING relative pixel offsets, each within +/-4096
} YR_BReplyV1;
typedef int32_t (__cdecl *YR_BCallbackV1)(void*,const YR_BEventV1*,YR_BReplyV1*);
typedef struct YR_BEventsV1 {
    uint32_t struct_size;
    // Connect only. Ascending (priority, stable nonzero provider key).
    // One registration per (stage,key). Zero indicates failure. Unsubscribe
    // during disconnect. No mutation from callbacks or live simulation.
    uint64_t (__cdecl *subscribe)(uint32_t stage,int32_t priority,uint64_t key,YR_BCallbackV1,void*);
    int32_t (__cdecl *unsubscribe)(uint64_t handle);
    // Pure. Failure returns zero without changing outputs. Width/height
    // are exclusive allocation bounds. Host still checks playable cells.
    int32_t (__cdecl *decode_cell)(int32_t format,int32_t packed,int32_t width,int32_t height,YR_BPointV1*);
    int32_t (__cdecl *decode_seat)(int32_t encoded,int32_t* slot);
    int32_t (__cdecl *waypoint_id)(const char* letters,uint32_t length,int32_t* index);
} YR_BEventsV1;

// I006. Obtain yr.b.events v1 from the service registry. Register during
// connect and unsubscribe during disconnect. The provider owns the binding
// and context until unsubscribe. Borrowed refs, pure simulation callbacks.
// Each provider sees the prior result, ordered by priority then provider key.
typedef double (__cdecl *YR_CalculateExtraThreatV1)(void*,const YR_TechnoRefV1*,
    const YR_TechnoRefV1*,double);
typedef struct YR_ExtraThreatBindingV1 {
    uint32_t struct_size;
    YR_CalculateExtraThreatV1 calculate;
    void* context;
} YR_ExtraThreatBindingV1;
static inline int32_t __cdecl YR_ExtraThreatDispatch(void* opaque,const YR_BEventV1* event,YR_BReplyV1* reply) {
    const YR_ExtraThreatBindingV1* b=(const YR_ExtraThreatBindingV1*)opaque;
    if (!b || b->struct_size<sizeof(*b) || !b->calculate || !event || event->struct_size<sizeof(*event) ||
        event->stage!=YR_B_EXTRA_THREAT || !reply || reply->struct_size<sizeof(*reply)) return YR_B_PASS;
    reply->vx=b->calculate(b->context,&event->actor,&event->target,event->data.search.native_score);
    reply->value=1;
    return YR_B_SET;
}
static inline uint64_t RegisterCalculateExtraThreatCallback(const YR_BEventsV1* events,
    int32_t priority,uint64_t provider,YR_ExtraThreatBindingV1* binding) {
    if (!events || events->struct_size<sizeof(*events) || !events->subscribe || !events->unsubscribe ||
        !binding || binding->struct_size<sizeof(*binding) || !binding->calculate) return 0;
    return events->subscribe(YR_B_EXTRA_THREAT,priority,provider,YR_ExtraThreatDispatch,binding);
}
static inline int32_t UnregisterCalculateExtraThreatCallback(const YR_BEventsV1* events,uint64_t handle) {
    return events && events->struct_size>=sizeof(*events) && events->unsubscribe &&
        handle ? events->unsubscribe(handle) : 0;
}
enum { YR_B_GRANTED=1, YR_B_AT_LIMIT=2 };
enum { YR_B_VOC_TYPE=100 };
// One AI actor, no enumeration. Optional probes depend on a live target.
// IDs are scenario-local. -1 means absent. Non-Techno orders retain their
// object ID but are never silently restored as a null Techno.
enum { YR_B_PROBE_WEAPON=1, YR_B_PROBE_RANGE=2, YR_B_PROBE_ZONE=4, YR_B_PROBE_ENTRY=8, YR_B_PROBE_BRIDGE=16 };
enum { YR_B_REDIRECT=1,YR_B_RESTORE_FOCUS,YR_B_STAND_DOWN,YR_B_ENGAGE,YR_B_CAPTURE,YR_B_OCCUPY,YR_B_REPAIR_BRIDGE };
typedef struct YR_BTacticsV1 {
    uint32_t struct_size;
    YR_BHouseV1 owner,opponent;
    int32_t tick,unit_id,opponent_id,current,queued,started,target_id,destination_id;
    int32_t team,script,line,step_done,focus_id,mission_target_id;
    YR_TechnoRefV1 focus,mission_target;
    int32_t recruited_allowed,initiated,transported,controlled,disabled;
    int32_t same_zone,capture,occupy,occupants,capacity;
    int32_t slot,damage,spawner,weapon_valid;
    YR_BCandidateV1 weapon;
} YR_BTacticsV1;
// Optional longer output for tactics. Initialize base.struct_size to
// sizeof(YR_BTacticsDetailV1). Older hosts return just the base prefix.
// script is the activation ID, renewed even for same-line script calls.
typedef struct YR_BTacticsDetailV1 {
    YR_BTacticsV1 base;
    int32_t script_type,team_created;
} YR_BTacticsDetailV1;
// Optional extension of Detail. All IDs are snapshots, not handles.
// action=-1 if the script cursor has reached its end. Site flags are only
// present with PROBE_ENTRY and a building target.
enum { YR_B_TEAM_REFORM=1, YR_B_TEAM_REGROUP=2, YR_B_TEAM_SUSPENDED=4,
    YR_B_TEAM_LEAVING=8, YR_B_TEAM_SUICIDE=16, YR_B_TEAM_FOREIGN=32 };
enum { YR_B_SITE_PLACED=1, YR_B_SITE_POWERED=2, YR_B_SITE_DISABLED=4,
    YR_B_SITE_EMP=8, YR_B_SITE_WARP=16, YR_B_SITE_SELLING=32, YR_B_SITE_DISCOVERED=64,
    YR_B_SITE_BUNKER=128, YR_B_SITE_RESERVED=256, YR_B_SITE_LINKED_ACTOR=512,
    YR_B_SITE_BRIDGE_HUT=1024, YR_B_SITE_CAN_REPAIR=2048 };
typedef struct YR_BResponderV1 {
    YR_BTacticsDetailV1 detail;
    int32_t team_type,action,argument,team_size;
    uint32_t team_flags,site_flags;
    YR_TechnoRefV1 first_member,next_member;
} YR_BResponderV1;
// Optional longer tactics output. Request via base.detail.base.struct_size.
// The caller must check the returned size before using the appended fields.
typedef struct YR_BRouteFactsV1 {
    YR_BResponderV1 base;
    int32_t attack_move,airborne,type_index;
    YR_BPointV1 origin;
} YR_BRouteFactsV1;
typedef struct YR_BRoutePressureV1 {
    YR_BRouteFactsV1 base;
    int32_t pressure;
} YR_BRoutePressureV1;
// Single candidate facts for a simulated projectile, in world leptons.
// Target position is the native origin, not the center of its footprint.
// weapon_index=-1 if the shot has no weapon. warhead_index is mandatory.
typedef struct YR_BTargetFactsV1 {
    uint32_t struct_size;
    YR_BHouseV1 owner;
    YR_BPointV1 origin;
    int32_t legal,warping,air,allied,disguised,cloaked,sensed;
    int32_t width,height,armor,damage100,range,air_bonus;
} YR_BTargetFactsV1;
// Optional target_facts output. Pass capacity in base.struct_size and check
// the returned size before reading the tail. No inference from damage100.
typedef struct YR_BTargetDetailsV1 {
    YR_BTargetFactsV1 base;
    uint32_t verses_nonzero; // exact nonzero versus the specified target
    uint32_t protection; // 0, YR_B_IRON or YR_B_FORCE
} YR_BTargetDetailsV1;
typedef struct YR_BApproachV1 {
    uint32_t struct_size;
    int32_t movement,speed,source_zone,destination_zone;
    int32_t clear,found;
    YR_BPointV1 position; // selected cell center including bridge height
} YR_BApproachV1;
// Live simulation snapshot, valid for the issuing tick only. Not a wire
// format. Read again after a payload, capture, conversion or load.
typedef struct YR_BMagazineV1 {
    uint32_t struct_size;
    YR_TechnoRefV1 actor,target;
    YR_BHouseV1 owner;
    YR_BPointV1 position;
    int32_t tick,type_index,rounds,capacity,rearm,reload;
    int32_t berserk,disabled;
} YR_BMagazineV1;
enum { YR_B_START_RELOAD=1, YR_B_RESET_REARM=2 };
typedef struct YR_BPrerequisiteV1 {
    uint32_t struct_size;
    int32_t tech_level,owned,active,virtual_count,building_requirement;
} YR_BPrerequisiteV1;
typedef struct YR_BHarvestV1 {
    uint32_t struct_size;
    YR_TechnoRefV1 actor;
    YR_BHouseV1 owner;
    int32_t x,y,ore,levels;
    double multiplier;
    int32_t taken,credits;
} YR_BHarvestV1;
typedef struct YR_BOperationsV1 {
    uint32_t struct_size;
    // Simulation token only. Direct virtual building delivery never launches,
    // grants, charges or increments a superweapon. AT_LIMIT consumes nothing
    // here; caller decides protocol consumption. Revoke returns actual count.
    int32_t (__cdecl *deliver)(uint64_t token,YR_BHouseV1 owner,int32_t type,int32_t group);
    int32_t (__cdecl *revoke)(uint64_t token,YR_BHouseV1 owner,int32_t type,int32_t group,int32_t count);
    int32_t (__cdecl *resolve_seat)(int32_t encoded,YR_BHouseV1* owner);
    // Same authorization and error codes as YR_EffectCommandsV1. Optional
    // invoker and origin are independent. The native layer tracks invoker.
    // {-1,-1,current_generation} is an explicitly absent owner.
    // Owner and source IDs are retained on the native layer. EFFECT also
    // reports source kind in kind and historical object ID in instance.
    // has_delay=0 suppresses initial wait only. skip_unknown=1 skips missing
    // definitions; invalid inputs still reject the entire batch.
    int32_t (__cdecl *attach)(uint64_t token,const YR_TechnoRefV1* target,
        YR_BHouseV1 owner,const YR_TechnoRefV1* invoker,const YR_TechnoRefV1* origin,
        int32_t has_delay,int32_t skip_unknown,const YR_EffectItemV1* items,uint32_t count,int32_t* applied);
    // DAMAGE/DAMAGED instance is the attached bomb ID or -1.
    // Requires an active target and the expected attached bomb ID. No area scan.
    int32_t (__cdecl *detonate_attached)(uint64_t token,const YR_TechnoRefV1* target,int32_t bomb_id);
    // Optional extensions after the original 48 bytes. Output struct_size must
    // be initialized by the caller. Query at slot -1 for actor facts only.
    int32_t (__cdecl *actor)(const YR_TechnoRefV1*,int32_t slot,YR_BActorV1*);
    // INSPECT requires no token. For FIRE use current cell coordinates.
    // FIRE and STRIKE option bits skip inhibitor and/or designator only.
    // STRIKE executes a map effect without grant, cost, charge or shot count.
    // LAUNCH_RESULT value: 0 rejected, 1 selected, 2 deferred, 3 activated, 4 ended.
    // GRANT option bits 1=one time, 2=on hold. CHARGE is a percentage.
    // 1 success, 0 denied, negative reason. Inspect again for resulting state.
    int32_t (__cdecl *super_action)(uint64_t,YR_BHouseV1,int32_t index,int32_t action,
        int32_t option,int32_t cell_x,int32_t cell_y,YR_BSuperV1*);
    // Simulation batch only. 1 accepted, negative YR_SIM_* on failure.
    // Result is the native damage outcome, or new projectile ID for SPAWN_SHOT.
    int32_t (__cdecl *payload)(uint64_t,const YR_BPayloadV1*,int32_t* result);
    // Read a tracked projectile using yr.simulation.references, including after bind.
    int32_t (__cdecl *projectile)(const struct YR_ObjectRefV1*,YR_BEventV1*);
    // Connect only, same ordering/unsubscribe as subscribe(KEY). No raw OS handles.
    uint64_t (__cdecl *bind_key)(uint32_t key,uint32_t modifiers,int32_t priority,
        uint64_t provider,YR_BCallbackV1,void*);
    // Observer-only VIEW input callback. Local overrides never change simulation.
    // owner is in/out. slot -1 restores full view. Flush once after a batch.
    int32_t (__cdecl *view)(uint32_t mode,YR_BHouseV1* owner,int32_t x,int32_t y,int32_t radius);
    // Separate synchronized sight operations. Cells, radius 0..40.
    // Native SIGHT / REDUCE clamp values above 10 to 10.
    int32_t (__cdecl *sight)(uint64_t,YR_BHouseV1 owner,uint32_t mode,int32_t x,int32_t y,int32_t radius);
    // Object IDs returned for creates. Resolve via yr.simulation.references.
    // Removal marks for the native owner update, never frees a borrowed pointer.
    int32_t (__cdecl *attachment)(uint64_t,const YR_BAttachmentV1*,int32_t* instance);
    int32_t (__cdecl *attach_from)(uint64_t,const YR_TechnoRefV1* target,YR_BHouseV1 owner,
        const YR_TechnoRefV1* invoker,const YR_BOriginV1*,uint32_t flags,
        const YR_EffectItemV1*,uint32_t count,int32_t* applied);
    // -1 reads count only. Index is valid until the next recipient mutation.
    int32_t (__cdecl *effect_layer)(const YR_TechnoRefV1*,int32_t index,YR_BLayerV1*);
    int32_t (__cdecl *waypoint)(int32_t id,YR_BPointV1* cell);
    // RENDER or VIEW callback only. Sound handles are scoped to provider
    // and released at disconnect or scenario reset. Volume is 0..16384.
    int32_t (__cdecl *audio)(uint32_t op,int32_t voc,YR_BPointV1 position,int32_t volume,uint64_t* handle);
    // QUERY and NODE are read only. All edits require the current simulation
    // token and an AI house. expected_id must match the current product;
    // for ATTEMPTS it is the exact old attempt count, x/y the expected cell.
    // Single order per call, no automatic retry. result carries the native code.
    int32_t (__cdecl *production)(uint64_t,const YR_BProductionV1*,YR_BProductionStateV1*);
    // Read one world point. height and bridge deck are absolute leptons.
    int32_t (__cdecl *surface)(uint64_t generation,YR_BPointV1,YR_BSurfaceV1*);
    int32_t (__cdecl *attachment_state)(const struct YR_ObjectRefV1*,YR_BAttachmentStateV1*);
    // bomb: token zero allowed in FUSE only. shorten_fuse: simulation
    // token required, expected lease must still match, 1 changed, 0 already due.
    int32_t (__cdecl *bomb)(uint64_t,const YR_TechnoRefV1*,YR_BBombV1*);
    int32_t (__cdecl *shorten_fuse)(uint64_t,const YR_BFuseV1*);
    int32_t (__cdecl *candidate)(int32_t slot,int32_t check_range,YR_BCandidateV1*);
    // VIEW callback only. slot -1 selects current perspective. shade 0..2
    // is the current local view before any display-only FOG adjustment.
    int32_t (__cdecl *view_state)(int32_t slot,int32_t x,int32_t y,YR_BViewStateV1*);
    // QUERY only. Supply a live owned producer for non-shared lanes.
    // ordinal -1 for totals. TEST_SITE tests native placement at x,y.
    // Optional tests are skipped unless requested. No queue pointer escapes.
    int32_t (__cdecl *factory)(const YR_BProductionV1*,const YR_TechnoRefV1* producer,
        uint32_t lane,int32_t ordinal,uint32_t tests,YR_BFactoryV1*);
    // Active scenario only. YR_TYPE_* or YR_B_VOC_TYPE (presentation only).
    // Provide a name or a Fetch_ID (weapon, warhead, projectile).
    // Returns native index for this generation, -1 on failure.
    // Default FULL_WARHEAD projectile: asset(generation, YR_TYPE_BULLET,
    // "<none>", -1). Pass the returned ordinal in distance. Zero is valid.
    // On failure skip this command. Never invent an index or use SPLASH.
    int32_t (__cdecl *asset)(uint64_t generation,int32_t kind,const char* name,int32_t id);
    // Null owner explicitly clears ownership. A key {-1,-1,generation}
    // resumes tracking the live firer. Does not change the firing object.
    int32_t (__cdecl *set_firer_owner)(uint64_t,const struct YR_ObjectRefV1*,const YR_BHouseV1* owner);
    // Ordinal -1 reads total only. One sample, no iterator or persistent pointer.
    int32_t (__cdecl *line)(uint64_t generation,int32_t ordinal,YR_BLineV1*);
    // As yr.effect.commands.detach, with an additional source predicate.
    // Delayed recreation follows the original layer. No passenger removal.
    int32_t (__cdecl *detach_from)(uint64_t,const YR_TechnoRefV1*,const YR_BLayerFilterV1*,
        int32_t filter,const char* const* ids,uint32_t count,int32_t* affected);
    // slot -1 selects natively. PROBE_RANGE requires PROBE_WEAPON.
    // capture=1 capture, 2 damage first. -1 means not probed.
    // PROBE_BRIDGE requires ENTRY and YR_BResponderV1. Query only for a
    // specific bridge engineer job. REPAIR_BRIDGE rechecks the hut before
    // ordering CAPTURE. Native arrival handles both rail and road repairs.
    // OCCUPY uses native infantry capture or vehicle bunker admission.
    // A positive order result is not arrival. For bunkers, occupants=1
    // and the host's linked holder confirm arrival after native docking.
    int32_t (__cdecl *tactics)(const YR_TechnoRefV1*,const YR_TechnoRefV1*,
        uint32_t probes,int32_t slot,YR_BTacticsV1*);
    // Current tick only. Compare the supplied snapshot before writing.
    // REDIRECT changes both team targets. RESTORE_FOCUS uses the two
    // supplied previous refs (nullable). STAND_DOWN clears solo orders.
    // Returns 1 applied, 2 queued, YR_SIM_DENIED (0) or a negative error on failure.
    int32_t (__cdecl *direct)(uint64_t,uint32_t mode,const YR_TechnoRefV1* actor,
        const YR_BTacticsV1* expected,const YR_TechnoRefV1* target,const YR_TechnoRefV1* previous_mission_target);
    int32_t (__cdecl *target_facts)(YR_BHouseV1 viewer,const YR_TechnoRefV1* firer,
        const YR_TechnoRefV1* target,int32_t weapon_index,int32_t warhead_index,YR_BTargetFactsV1*);
    // INITIAL or CREATE of a payload shot. Parent instance is -1 for a
    // token submission. Copy the link before the next callback.
    int32_t (__cdecl *parent)(int32_t child,YR_BParentV1*);
    // Unplaced plant at a proposed center (world leptons). Queries the same
    // active sources and virtual grants as the native grid. Outputs neutral
    // scale/bonus when no enhancer rule applies. Never places a building.
    int32_t (__cdecl *grid)(YR_BHouseV1 owner,int32_t plant,YR_BPointV1 center,double* scale,int64_t* bonus);
    // Supply exactly one live Techno or tracked object. -1 means center.
    // Nonnegative weapon slot selects the current firing coordinate of a
    // Techno. Copy before the next update. Expired endpoints return 0.
    int32_t (__cdecl *endpoint)(const YR_TechnoRefV1*,const struct YR_ObjectRefV1*,
        int32_t slot,YR_BPointV1* out);
    // RENDER only. Nonempty CSF label (1..31 bytes). No format arguments.
    // scheme=-1 uses local player. measure!=0 only measures. Local screen
    // positions and output pixel width/height. Missing/invalid returns 0.
    int32_t (__cdecl *caption)(const char* label,int32_t scheme,int32_t x,int32_t y,
        int32_t measure,int32_t* width,int32_t* height);
    // One ground movement query, destination in map cells. layer=0/1
    // ground/bridge. search=0 is constant time. search=1 additionally
    // invokes native Nearby_Location (bounded rings, no path guarantee).
    int32_t (__cdecl *approach)(const YR_TechnoRefV1*,int32_t x,int32_t y,
        int32_t layer,int32_t search,YR_BApproachV1*);
    // Optional RENDER-only remap. Same limits and shared budget as stamp.
    // Owner must be current. Returns the actual number of accepted rows.
    int32_t (__cdecl *stamp_owner)(YR_BHouseV1,const YR_BStampV1*,uint32_t);
    // Both require an authorized simulation token. Check table size through
    // the used pointer. Return YR_SIM_SAMPLED on success, DENIED without
    // authority, BAD_ARGUMENT for malformed input, EXPIRED after a change,
    // REJECTED for unavailable actors or no change. Absolute rounds must
    // be 0..capacity. START_RELOAD requests the native empty-magazine
    // countdown (not aircraft). RESET_REARM clears the firing delay.
    // No implicit payload or rules decisions. Use payload before changing
    // ammo if needed, then revalidate the actor and snapshot.
    int32_t (__cdecl *magazine)(uint64_t,const YR_TechnoRefV1*,YR_BMagazineV1*);
    int32_t (__cdecl *set_ammo)(uint64_t,const YR_BMagazineV1*,int32_t rounds,uint32_t flags);
    // Token only. Execute a single forced explosion via a transient native
    // projectile. Pass SPLASH with live source, position, warhead index and
    // damage. Optional owner must match the current source. Use current=1
    // and zero target to borrow its current target (including cells) now,
    // or current=0 for an explicit optional techno. projectile is a rules
    // index, single cluster without splits, airburst or shrapnel. SAMPLED
    // means dispatched, not positive damage. Re-resolve actors afterwards.
    int32_t (__cdecl *detonate)(uint64_t,const YR_BPayloadV1*,int32_t projectile,int32_t current);
    // Read one YR_TECHNO_* type, including during SW_ELIGIBLE. Owned
    // includes tracked unscored and temporarily removed units. Active is
    // the native active count. Virtual and the native upgrade-aware
    // requirement are separate and zero for non-buildings. Returns 1,
    // EXPIRED or BAD_ARGUMENT without modifying output on failure.
    int32_t (__cdecl *prerequisite)(YR_BHouseV1,int32_t kind,int32_t index,YR_BPrerequisiteV1*);
    // Single authorized tile. levels=0 takes all remaining ore. Output
    // fields taken and credits are written only on successful settlement.
    int32_t (__cdecl *harvest_cell)(uint64_t token,YR_BHarvestV1* io);
    // Simulation tick only. Pass the synchronized actor, target and
    // their expected owners. RELEASE clears only a matching attack.
    // Establish control on SAMPLED only, after synchronous TARGET_WRITE.
    // Track changes in the DLL and persist only saved actor references.
    int32_t (__cdecl *override_target)(uint64_t token,uint32_t operation,
        const YR_TechnoRefV1* actor,YR_BHouseV1 owner,const YR_TechnoRefV1* target,YR_BHouseV1 other);
    // One world tile, deck=0 ground or 1 bridge. Returns total live
    // members in occupancy order, copying the first capacity records.
    // Use stride >= sizeof(YR_BMemberV1). Null buffer for capacity=0.
    // Negative on error. Re-resolve before each subsequent mutation.
    int32_t (__cdecl *members)(uint64_t generation,YR_BPointV1 position,int32_t deck,
        YR_BMemberV1* records,uint32_t capacity,uint32_t stride);
    // Tick only. An idle firer may acquire one tracked projectile.
    // release=1 clears only the exact matching attack. Revalidate both
    // owners, including slot=-1,id=-1 for a projectile with no owner.
    int32_t (__cdecl *intercept)(uint64_t token,const YR_TechnoRefV1* actor,YR_BHouseV1 owner,
        const struct YR_ObjectRefV1* projectile,YR_BHouseV1 other,int32_t release);
    // Per-unit read-only projections. No timer/registration changes.
    // shield: optional rules-array warhead index (-1 omits overrides).
    // step: native entry check for one world point, not a reservation.
    // Return 1, 0 if unavailable, or a negative YR_SIM_* error.
    int32_t (__cdecl *shield)(const YR_TechnoRefV1*,int32_t warhead,YR_BShieldV1*);
    int32_t (__cdecl *step)(const YR_TechnoRefV1*,YR_BHouseV1 owner,YR_BPointV1,YR_BShiftProbeV1*);
    // Authorized simulation tick only. Recheck membership and immunity
    // on every hit. On SAMPLED write the native direct/area result or
    // zero for full detonation. Keep output intact on failure.
    int32_t (__cdecl *field_hit)(uint64_t token,const YR_BFieldHitV1*,int32_t* result);
    // SW_PICK only, 20 x 20 native regions (x+20*y). ordinal=-1
    // returns region length. Otherwise return 1 for a live airborne
    // occupant, 0 if no longer airborne, negative on error. Region -1
    // resolves sample.actor directly (e.g. a supplemental descent ref).
    int32_t (__cdecl *air_sample)(YR_BHouseV1 viewer,int32_t region,int32_t ordinal,
        YR_BAirSampleV1* sample);
    // Authorized tick. Recompute one changed tile's local lighting from
    // native lights and current provider deltas. Never reports rendering
    // availability. Refresh at field creation, light decay and removal.
    int32_t (__cdecl *refresh_light)(uint64_t token,uint64_t generation,int32_t x,int32_t y);
    // Optional, during synchronized battle callbacks only. Requires the full
    // registered and advertised prefix. On success target is a current bullet
    // reference or zero, multiplier is the native damage factor (256 = unity).
    // Failure leaves both outputs unchanged. Never retain a resolved pointer.
    int32_t (__cdecl *projectile_link)(const struct YR_ObjectRefV1* key,struct YR_ObjectRefV1* target,int32_t* multiplier);
    // Optional connect-only declaration. Subscribe to RULE_LAYER first.
    // One immutable value per kind per subscription, included in the
    // simulation manifest. Returns 1 on success. Unsubscribe retires all.
    int32_t (__cdecl *set_layer)(uint64_t subscription,int32_t kind,int32_t value);
} YR_BOperationsV1;
// yr.b.operations ABI 1, optional offline tail. Caller owns output and
// sets struct_size. -1 queries count/revision only. Otherwise read one
// zero-based ordinal in increasing creation order. 1 succeeds, 0 declines.
// A structural revision invalidates every ordinal. Queries are read-only
// on the simulation thread. No pointer survives a call. On restore rebuild
// only after references resolve. Unsubscribe and discard handles on teardown.
typedef struct YR_BOrderedLayersV1 {
    YR_BOperationsV1 base;
    int32_t (__cdecl *ordered_layer)(int32_t ordinal,YR_BLayerRecordV1* out);
} YR_BOrderedLayersV1;
// Optional ABI 1 full Crit protocol, after ordered layers so old tail offsets remain stable.
// Querying this complete registered prefix also negotiates BEGIN, critical_plan,
// CRITICAL payloads and deferred impact art defined above.
// Synchronized battle callback only. Resolve the current firer's active AE
// leases for this original warhead after veteran chance scaling. No RNG or
// mutation; result = base * product(max(multiplier,0)) + sum(extraChance).
// Values are intentionally not clamped to [0,1]. Returns 1 on success; 0
// leaves output unchanged. Missing/short tail preserves the original chance.
typedef struct YR_BCritOperationsV1 {
    YR_BOrderedLayersV1 base;
    int32_t (__cdecl *crit_chance)(const YR_TechnoRefV1* firer,int32_t warhead,
        double base_chance,double* result);
    // Configure only, bound to this TRIGGER_PLAN subscription. Modes 1:
    // detonation, 2: ReceiveDamage, 4: needs shot firepower snapshots; zero clears a type. warhead=-1 clears
    // this subscription's previous catalog on reset. Unsubscribe revokes it.
    int32_t (__cdecl *set_critical_rule)(uint64_t subscription,int32_t warhead,uint32_t modes);
    // Current synchronous TRIGGER_PLAN callback only. Returns the chance
    // captured at this blast's BEGIN (field 0), or the current event source's
    // complete firepower multiplier (field 1). 0 leaves output unchanged.
    int32_t (__cdecl *critical_context)(int32_t field,double* result);
} YR_BCritOperationsV1;

#pragma pack(pop)
#ifdef __cplusplus
}
#endif

// Wreck rules (DELIVERY): 10 returns candidate count after water/air and
// SuppressWreckage gates; scene.resource is the native warhead ID. Host samples
// scene.palette exactly once, then 12/13 return replacement kind/type ordinal,
// 16 returns signed HP (original=max strength), 17 flags: inactive=1, mark-up=2,
// exchange locomotor=4. 21 selects owner: 0 victim, 1 killer (victim fallback),
// 4 civilian side, 5 Special, 6 Neutral. 22 returns ActivateWreckage on nonzero
// received damage. The host persists the copied plan and wreck flag, never a
// provider reference. 11 and 18 remain optional notifications; no provider
// state is required. A consumed wall or upgrade yields no live target.
// SMUDGE_STAMP kind=8 returns SmudgeUpdateTime ticks; the
// host persists generation frame/stage and owns synchronized removal after 4 stages.
