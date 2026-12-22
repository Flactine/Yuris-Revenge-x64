// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "bank_probe.h"
#include <cstdio>
#include "globals.h"
#include "astar.h"
namespace PathBench {
inline std::FILE* output{};
inline bool unrestricted{}, baseline{};
inline void Route(const char* phase, int id, Cell from, Cell to, const PathStruct* path) {
    if (!output || !path) return;
    std::fprintf(output,"%s,%d,%d,%d,%d,%d,%d,",phase,Frame,id,from.X,from.Y,to.X,to.Y);
    for (int i=0;i<path->Length && i<2000 && path->Command[i]!=FACING_NONE;++i)
        std::fprintf(output,"%d",int(path->Command[i]));
    std::fputc('\n',output);
}
}
