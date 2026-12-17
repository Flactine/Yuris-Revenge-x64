// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <objidl.h>

namespace NativeSave {

// Validate complete compressed blocks and rewind on success. The scenario
// reader still validates the records inside those blocks as it loads them.
HRESULT ValidateCompressedContents(IStream *stream, bool allowParallel = true);

}
