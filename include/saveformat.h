// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace SaveFormat {
// Native object images are specific to this x64 layout, not portable saves.
// Scheduled lists store their remaining delays. Campaigns now include game options.
// Radar saves the recall ring and growth queues store only live indices.
// Mandatory versioned simulation rules stream alongside CONTENTS.
// Version 22 persists the live path graph and mixed-type target selection order.
// Weapon power reservations are serialized with their owner.
// Per-owner counters and unit effect records have independent lifetimes.
// Respawn bars retain their original per-slot duration through a save.
// Hidden deliveries retain their per-group order across saves.
// AI placement-first orders retain their unbilled search start or accepted target.
// Visible fogged buildings carry frozen indexed turret and barrel images.
// Gattling rate-down delay is saved with the per-object observation stream.
// Combined production, combat and animation source state.
// Construction facing and an opaque presentation slot owned by the building service.
// Mandatory module state stream with exact schemas, queue and variables.
// Extended attachment origins and sparse waypoints. No partial legacy reads.
// Negotiated module manifest, sender sequences and source-aware pending events.
// Includes sparse spatial claims and the deterministic module mutation stamp.
// Suspended movement adds a pair of typed references only for stopped actors.
// Debris trailer phase now starts at the recorded first eligible update.
// Offline upgrade selection persists the last committed catalog position.
// Offline upgrade batches persist sampled state and pending catalog bits.
// Delayed weapon rounds retain both original houses.
// Campaign trigger owners and typed house operands retain their exact identity.
// AdvancedDrive movement, braking and hover state.
// Registry-sized house statistics.
// Radiation retains unapplied decay steps. Waves store sampled grid coordinates, not pointers.
// Last-seen building art and depth origin survive construction, sale and a reload.
// Merge these changes with the projectile state from mainline format 105.
// Separate ship and airport production orders, garrison jobs and interceptable projectile health.
// The effective player building repair option now survives a save.
// Counter field ownership, converted slot bindings and pending grants.
// Shield identity, previous carrier health and six independent clocks.
inline constexpr int Version = 111;
// Deconstruction phases 3 and 4 carry a settled invoice through a save.
// Signed map variables, including the campaign restart checkpoint.
// Scripted packing phases and timed team orders require the new map service set.
// Buildings own a second factory reference. Offline waiting orders use a separate stream.
// Team script deadlines and return stacks, script groups and chrono selectors.
// Independent infantry and aircraft factories and category-tagged orders.
// Team combat state, house enemy override and target lists.
// Mobile producers own a factory reference, including while transported.
// Raid team handoff and AI trigger conditions.
// Compiled trigger graphs and the synchronized AI route selection.
// Independent construction orders use the fourth product token category.
// House map orders persist forced enemy, radar mode and team delay.
// The offline policy stream now stores mission timer presentation.
// Techno images include per-object drop crate overrides.
// The map policy stream includes banner types, instances and animation clocks.
// Compiled build limit groups and their extra-limit providers.
// The policy header records global rules alongside the type rule summary.
// The policy stream records warhead kill suppression and its loaded types.
// The policy stream records the global attack-move weapon check rule.
// The policy stream records optional approach-target stopping rules.
// The policy stream records Berzerk target house filtering.
// The policy stream records land-only random crate placement.
// The policy stream records scatter-free base healing from crates.
// The policy stream records crate vehicle caps and free MCV thresholds.
// The policy stream records burst weapons firing without inter-shot delays.
// The policy stream records EMP and temporal timer pauses.
// Saved warheads include acquisition and retaliation flags derived from Verses.
// The global policy word records building waypoint planning.
// Unit policy values record the random crate reroll chance.
// The global policy word records recursive adjacent wall damage.
// Unit and building policy values record engineer repair limits.
// Weapon, warhead and type policy flags record passenger, self-damage and base-center rules.
// Policy flags also record full-range auto-targeting and explicit aircraft loaner values.
// Type policy flags record own-position targeting and gattling rate-down resets.
// Building policy flags record powered-only factory plant and ore purifier bonuses.
// Building policy flags record an explicit Cloning.Powered=false override.
// Building policy values record a power plant output factor.
// Animation type images include the selective Bloom emission strength.
// Animation images retain per-instance Bright inheritance and authored emission overrides.
// Named repair cursor defaults distinguish the sidebar wrench from the engineer reticle.
// Animation images distinguish combat effects from ordinary animation sources.
// Core delivery orders distinguish manual control, deployment and recovery.
// Paid core orders retain their original producer ID and blocked-exit retry state.
// Building timers, transfer state and drain source, plus house drain remainder.
// Carry, dive, firing pose, cumulative effects, pending rewards and terrain.
// Attached effects, reflected projectiles, mission and environmental state.
// Shield timers, independent slot ownership and protocol grants.
// Directional sorties, capture timers, terrain transitions and extension counters.
// Spectator sight tables, sonar and lift transitions.
// Pending hub deadlines and their display durations share the host lifetime.
// Larger house threat grids and full-width subzone IDs.
// Interception approach, pass geometry and manual target mode.
// Selected building forms, upgrade batches and AI expansion reservations.
// Fixed deployment sites survive intermediate route nodes independently of moves.
// BuildingClass retains a facing and an opaque, aligned 64-bit presentation slot.
// Module stream carries private and replicated messages under independent bounds.
// Explicit projectile owner slot and persistent house identity.
// Team and script IDs now identify live instances and script activations.
// Standalone AI factory ownership is a persisted provider key.
// Counted mobile team members retain their original task-force row.
// Animation anchors and the swizzled invoking techno.
// Base type sight and the layered ExtraSight rule.
// Custom terrain offsets are stored as canonical coordinates.
// Vehicle movement may retain its swizzled attack target.
// Canonical tile animation name independent of the mutable type slot.
// Module input retains the selected actor's stable ID and kind across loads.
// Surface occupancy now excludes submerged hulls and their track reservations.
// A stopped foot object retains swizzled destination and target until speed returns.
// VoxelAnimClass::Unused1 now holds the first trailer frame (-1 until started).
// Rules retain art image aliasing and techno types retain numbered weapon selection.
// Transported units retain the original house until a committed exit.
// Hidden update roles and the three independent rules persist with the logic layer.
// House keep-alive totals include scenario category defaults. Older raw
// totals would be decremented under a different predicate after loading.
// PluginOrder.cursor now distinguishes catalog rotation from explicit windows.
// Per-host pending selections are distinct from the legacy single window.
// The default projectile participates in the type vector and object ID sequence.
// Unified AE stores a serial link in each per-recipient observation lease.
// Ground vehicle parking dispatch, independent of formation facing.
// Independent incoming airstrike links and shared target chains.
// Warhead armor slots persist declared damage and targeting flags.
// Persist per-lease combat and discard state.
// Vehicle-specific pursuit, continuous drive and hover state.
// Optional simulation module state includes synchronized free trail anchors.
// A building animation holds a swizzled parent reference. The rearm flag records the last shot.
// Also persist deploy-fire cooldown, launch ownership and logical paradrop state.
// RulesClass, TechnoTypeClass and BuildingTypeClass now retain Phobos per-map and per-type choices.
// Outstanding protocol rewards can have independent, linked retry cursors.
// House trackers now serialize owned per-type arrays after the native image.
// A fog draw record uses one byte of its former padding for the surface selection.
// House build lanes, garrison dispatch and BulletClass::Flow have new simulation fields.
// RulesClass::PlayerAutoRepair occupies a former alignment byte.
// Conditional counter work on TechnoType and versioned counter ledgers.
inline constexpr unsigned int Layout = 0x6400009F;
inline constexpr bool Accepts(int version, unsigned int layout)
{
	return version == Version && layout == Layout;
}
}
