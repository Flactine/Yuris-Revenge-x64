// SPDX-License-Identifier: GPL-3.0-or-later
#include "extension_host.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <initializer_list>

namespace {

void Require(bool condition, const char* message)
{
    if (condition) return;
    std::fprintf(stderr, "Native extension check: %s\n", message);
    std::exit(EXIT_FAILURE);
}

struct Log {
    std::array<std::array<char, 128>, 10> Messages{};
    size_t Count = 0;

    static void __cdecl Write(void* context, const char* message)
    {
        auto& log = *static_cast<Log*>(context);
        Require(log.Count < log.Messages.size(), "too many log messages");
        auto& entry = log.Messages[log.Count++];
        std::snprintf(entry.data(), entry.size(), "%s", message);
    }

    void Expect(std::initializer_list<const char*> messages) const
    {
        Require(Count == messages.size(), "unexpected number of log messages");
        size_t index = 0;
        for (const auto* expected : messages) {
            Require(std::strcmp(Messages[index++].data(), expected) == 0, expected);
        }
    }
};

} // namespace

int wmain(int argc, wchar_t** argv)
{
    Require(argc == 5, "expected sample, short-table, rejected-start and short-V2 DLL paths");
    const auto sample = std::filesystem::absolute(argv[1]);
    const auto short_table = std::filesystem::absolute(argv[2]);
    const auto rejected_start = std::filesystem::absolute(argv[3]);
    const auto short_v2 = std::filesystem::absolute(argv[4]);
    Log log;
    GameExtensions::Module module(&Log::Write, &log);

    Require(_wputenv_s(L"YR_X64_EXTENSION", L"") == 0, "clear extension setting");
    module.Load_Configured();
    module.After_Logic(0);
    module.Stop();
    log.Expect({});

    Require(module.Load(L"relative.dll") != nullptr, "reject relative paths");
    Require(module.Load(short_table.c_str()) != nullptr, "reject a short ABI table");
    Require(!GetModuleHandleW(short_table.c_str()), "release the incompatible library");
    Require(module.Load(short_v2.c_str()) != nullptr, "reject malformed V2 without falling back");
    Require(!GetModuleHandleW(short_v2.c_str()), "release malformed V2 library");
    Require(module.Load(rejected_start.c_str()) != nullptr, "reject failed initialization");
    Require(!GetModuleHandleW(rejected_start.c_str()), "release the rejected library");
    module.After_Logic(1);
    module.Stop();
    log.Expect({});

    Require(_wputenv_s(L"YR_X64_EXTENSION", sample.c_str()) == 0, "set extension path");
    module.Load_Configured();
    Require(GetModuleHandleW(sample.c_str()) != nullptr, "load the configured library");
    module.After_Logic(0);
    Require(module.Load(sample.c_str()) != nullptr, "keep the active extension on a second load");
    module.After_Logic(17);
    module.Stop();
    Require(!GetModuleHandleW(sample.c_str()), "unload the library after stopping");
    module.After_Logic(18);
    module.Stop();
    log.Expect({"sample extension started", "Native extension loaded", "sample extension observed frame 0",
        "sample extension observed frame 17", "sample extension stopped"});

    Require(module.Load(sample.c_str()) == nullptr, "load again after shutdown");
    module.Stop();
    log.Expect({"sample extension started", "Native extension loaded", "sample extension observed frame 0",
        "sample extension observed frame 17", "sample extension stopped", "sample extension started",
        "sample extension stopped"});
    std::puts("x64 native extension configuration, ABI, frames and unload passed");
    return EXIT_SUCCESS;
}
