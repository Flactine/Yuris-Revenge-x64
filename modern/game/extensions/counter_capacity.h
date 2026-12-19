// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
namespace counter_capacity {
template<class Read> double current(Read read) {
    double value=0.;
    return read(value) && std::isfinite(value) ? (std::max)(0.,value) : 0.;
}
}
