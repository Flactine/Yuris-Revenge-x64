// SPDX-License-Identifier: GPL-3.0-or-later
#include "raster_program.h"

namespace YR::Display {

std::span<const unsigned char> RasterBytecode(std::string_view entry)
{
#include "yr_raster_bytecode.inc"
    return {};
}

} // namespace YR::Display
