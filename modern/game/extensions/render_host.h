// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension_host.h"
#include "render_api.h"

namespace GameExtensions::Rendering {
const YR_RenderDeviceV1* Device() noexcept;
const YR_RenderPassV1* Passes() noexcept;
bool Lifecycle(Module::Stage stage) noexcept;
} // namespace GameExtensions::Rendering
