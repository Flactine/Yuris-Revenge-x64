// SPDX-License-Identifier: GPL-3.0-or-later
#include "raster_program.h"
#include "smaa_shader.h"
#include "display_program.h"
#include "dx11_bloom.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

int wmain(int argc, wchar_t** argv)
{
    using namespace YR::Display;
    const bool verify = argc == 3 && std::wstring_view(argv[1]) == L"--verify";
    if (!verify && argc != 2) return 2;
    const std::filesystem::path file(argv[verify ? 2 : 1]);
    auto temporary = file;
    temporary += L".tmp";
    std::ofstream out;
    std::string image;
    if (verify) {
        std::ifstream input(file, std::ios::binary | std::ios::ate);
        const auto size = input.tellg();
        if (size <= 0) return 1;
        image.resize(static_cast<size_t>(size));
        if (!input.seekg(0).read(image.data(), size)) return 1;
    } else {
        out.open(temporary);
        if (!out) return 1;
    }
    const auto emit = [&](const char* entry, auto compile) {
        Microsoft::WRL::ComPtr<ID3DBlob> code;
        if (!compile(entry, &code)) return false;
        // Verify the linked bytes against the source compiler, independently
        // of the generated include and the linker-selected object files.
        if (verify) {
            if (image.find(static_cast<const char*>(code->GetBufferPointer()), 0,
                    code->GetBufferSize()) != std::string::npos) return true;
            std::fprintf(stderr, "Missing or stale shader in game executable: %s\n", entry);
            return false;
        }
        // Millions of separate byte initializers exhaust the compiler's commit
        // budget on small machines. Pack 8 per literal and expose only the
        // original byte count, including for a partial last word.
        static_assert(std::endian::native == std::endian::little);
        out << "if (entry == \"" << entry << "\") {\nstatic constexpr unsigned long long data[] = {\n";
        const auto* bytes = static_cast<const unsigned char*>(code->GetBufferPointer());
        const auto size = code->GetBufferSize();
        out << std::hex;
        for (size_t i = 0; i < size; i += sizeof(std::uint64_t)) {
            std::uint64_t word{};
            std::memcpy(&word, bytes + i, (std::min)(sizeof(word), size - i));
            out << "0x" << word << "ULL,";
            if (i % 64 == 56) out << '\n';
        }
        out << std::dec << "\n};\nreturn {reinterpret_cast<const unsigned char*>(data), "
            << size << "};\n}\n";
        return out.good();
    };
    for (const auto* name : {"RasterMotion", "RasterMotion888", "KeepMotionVoxels", "Rasterize", "Rasterize888", "RasterizeFine", "RasterizeFine888", "RasterizeTerrain", "RasterizeTerrain888", "RasterizeHud888", "RasterizeVehicles", "RasterizeVehicles888", "RasterizeMixed", "RasterizeMixed888",
                            "RasterizeHud", "RasterizeSprites", "RasterizeSprites888", "RasterizeBlends", "RasterizeBlends888", "CaptureWarp", "CaptureWarp888", "OrderedRLE", "OrderedRLE888", "Chrono", "Chrono888", "RasterAntialias", "RasterAntialias888", "ProjectWaterContacts"})
        if (!emit(name, CompileSpriteProgram)) return 1;
    for (const auto* name : {"Project", "ProjectGroup", "ProjectDepth", "ResolveDepth", "Compose", "ComposeBaked", "ComposeShadow", "ComposeBakedShadow", "ComposeBatch"})
        if (!emit(name, CompileVoxelProgram)) return 1;
    for (const auto* name : {"Detect", "Search", "Blend"})
        if (!emit(name, CompileSmaaProgram)) return 1;
    if (!emit("Bloom", Dx11Bloom::Compile)) return 1;
    constexpr Programs::Program programs[]{
#define YR_PROGRAM(name, ...) Programs::name,
#include "display_programs.inc"
#undef YR_PROGRAM
    };
    for (const auto& program : programs) {
        if (!emit(program.key, [&](const char*, ID3DBlob** code) {
                return SUCCEEDED(program.Compile(code));
            })) return 1;
    }
    if (verify) return 0;
    out.close();
    if (!out) return 1;
    std::filesystem::rename(temporary, file);
    return 0;
}
