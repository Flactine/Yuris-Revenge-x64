// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace SaveFormat {
// Native object images are specific to this x64 layout, not portable saves.
// Scheduled lists store their remaining delays. Campaigns now include game options.
// Radar saves the recall ring and growth queues store only live indices.
// Mandatory versioned simulation rules stream alongside CONTENTS.
// Version 22 persists the live path graph and mixed-type target selection order.
inline constexpr int Version = 22;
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
inline constexpr unsigned int Layout = 0x64000035;
inline constexpr bool Accepts(int version, unsigned int layout)
{
	return version == Version && layout == Layout;
}
}
