// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

namespace NetworkProtocol {
// Bump the revision when the x64 event format or deterministic rules change.
// 82: only legal unassisted landings offer damage adjustments.
// Unbridged beaches and water share the water flag.
// 86: deterministic layer identities, ordered observation and restore.
// 87: simulation retirement subscriptions and per-house threshold policy.
// 8D: scenario variable creation and bounded module state across all providers.
// 8E: default projectile, extended animation pulses, collection and ground contact.
// 8F: carrier death release, forced weapon precedence and AI target eligibility.
// 90 is reserved for a separate preview.
// 91: explicit map team delay and valid automatic repair destinations.
// 92: expansion orders, reinforcement cleanup and team target sampling.
// 93: last-stand sales, scripted chrono selection and linked recharge timers.
// 94: fall back to the firing house for a missing infantry animation victim.
// 95: retire the owned script when a live team disbands.
// 96: stationary infantry respect weapon range on guard and retaliation.
// 97: mark initial riders, clear transport state on exit and recheck fast boarding after radio.
// 98: reserve newly freed nearby refineries and keep the archived cell on teleport rescan.
// 99: apply campaign build-attempt policy and configured base-node proximity.
// 9A: apply the existing area policy before single-target effects.
// 9B: combine those rules with large-map, fog and group movement changes.
// A0: combine counter exchange, orders, gift deadlines, burst ownership and transfer rules.
// A1: opt-in counter events and shared settings in native replay manifests.
// Parking dispatch, typed campaign references and sampled weapon impacts.
// A5: ground infantry receive a door destination even without a rally point.
// A6: independent garrison shots use the issuing house's seat targets.
// A8: named player slots, expanded random choices and ordered palette handshake.
// A9: require completed airport producers and resolve blocked Jumpjet exits by footprint.
// AA: building rally opt-in and vertical Jumpjet launches at airport exits.
// AF: country-specific protocol selections and attached animation lifetimes.
// B0: apply registered armor precedence to inherited damage and targeting.
// B1: per-layer damage reactions, conditional modifiers and discard edges.
// B2: preserve active pursuits and synchronize AdvancedDrive motion and power transitions.
// B3: synchronize trail animation emissions for projectiles and voxel debris.
// B4: align production, movement, damage and inclusive debris rolls with Phobos fixes.
// B5: synchronize passenger reload, hover command distribution, sales and power modifiers.
// B6: AI placement defers activation until the construction mission completes.
// B7: jumpjet approach speed, carryall alignment, attachment and bridge release.
// B8: multiplayer starting budgets and units use country rosters.
// BE: projectile search order, lifetime and proximity before dispersion.
// BF: player placement buildup and disperse child geometry, firepower and neutral fallback.
// C0: simulated child velocity, synchronized launch draws and firing effects.
// C1: fragment eligibility, split target facts and airburst cell order.
// C2: airport veteran awards, superweapon impacts and ground-locked artillery.
// C3 integrates the ECS worktree (its experimental B7-BC numbers overlapped
// mainline). Includes 32 country slots, team and production deadlines,
// ordered deaths and trigger dispatch, and effect synchronization.
// C4: expansion and supplemental AI orders filter faction and prerequisites
// before comparing costs. Old peers can enqueue different buildings.
// C5: repair target acquisition and escort, projectile contact snapping,
// vehicle directional armor and directional superweapon orders.
// C6: spawn yard override, independent factory orders, garrison dispatch,
// infiltration, attachment targeting, boarding and projectile resolution.
// C7: player auto-repair, self effects after in-place conversion, and
// matching underwater attack orders to the selected unit's weapon.
// C8: armed repair buildings acquire damaged allies out to weapon range.
// C9: moving units unlink their original cell and bridge layer before
// changing occupancy. This can affect the outcome of a path search.
// CA: aircraft plans, garrison targeting and immediate passenger transfers.
// CB: Jumpjet infantry leave barracks for the selected exit or rally point.
// CC: shield clocks, per-target receipt effects and independent AE armor rolls.
inline constexpr std::int32_t Version = 0x640700CC;

inline constexpr bool Matches_Build(std::uint32_t build)
{
    return build == static_cast<std::uint32_t>(Version);
}
}
int Channel_Version(void);
