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
inline constexpr int Version = 55;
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
inline constexpr unsigned int Layout = 0x64000058;
inline constexpr bool Accepts(int version, unsigned int layout)
{
	return version == Version && layout == Layout;
}
}
