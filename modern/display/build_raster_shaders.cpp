// SPDX-License-Identifier: GPL-3.0-or-later
#include "raster_program.h"
#include "smaa_shader.h"

#include <filesystem>
#include <fstream>

int wmain(int argc, wchar_t** argv)
{
    using namespace YR::Display;
    if (argc != 2) return 2;
    const std::filesystem::path file(argv[1]);
    auto temporary = file;
    temporary += L".tmp";
    std::ofstream out(temporary);
    if (!out) return 1;
    out << "#pragma once\n#include <span>\n#include <string_view>\n"
           "namespace YR::Display {\n"
           "inline std::span<const unsigned char> RasterBytecode(std::string_view entry) {\n";
    const auto emit = [&](const char* entry, auto compile) {
        Microsoft::WRL::ComPtr<ID3DBlob> code;
        if (!compile(entry, &code)) return false;
        out << "if (entry == \"" << entry << "\") {\nstatic constexpr unsigned char data[] = {\n";
        const auto* bytes = static_cast<const unsigned char*>(code->GetBufferPointer());
        for (size_t i = 0; i < code->GetBufferSize(); ++i) {
            out << unsigned(bytes[i]) << ',';
            if (i % 32 == 31) out << '\n';
        }
        out << "\n};\nreturn data;\n}\n";
        return out.good();
    };
    for (const auto* name : {"Rasterize", "RasterizeFine", "CaptureWarp", "OrderedRLE", "Chrono", "RasterAntialias"})
        if (!emit(name, CompileSpriteProgram)) return 1;
    for (const auto* name : {"Project", "ProjectDepth", "Compose"})
        if (!emit(name, CompileVoxelProgram)) return 1;
    for (const auto* name : {"Detect", "Search", "Blend"})
        if (!emit(name, CompileSmaaProgram)) return 1;
    out << "return {};\n}\n}\n";
    out.close();
    if (!out) return 1;
    std::filesystem::rename(temporary, file);
    return 0;
}
