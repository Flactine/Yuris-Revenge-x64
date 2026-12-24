// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace ObjectLinks {
// Called only after pointer resolution and before the swizzle commit.
bool ValidateTransport() noexcept;
}
