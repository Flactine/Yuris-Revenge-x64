// SPDX-License-Identifier: GPL-3.0-or-later
#include "spawn_process.h"
#include <string>

using namespace YR::Spawn;

static_assert(FirstAllowedProcessor(0) == 0);
static_assert(FirstAllowedProcessor((DWORD_PTR{1} << 57) | 8) == 8);
static_assert(FirstAllowedProcessor(DWORD_PTR{1} << 63) == (DWORD_PTR{1} << 63));

// Exercise the actual interprocess lock without touching a running game.
static bool CheckPeer(const std::wstring& id)
{
    wchar_t path[32768];
    const auto size = GetModuleFileNameW(nullptr, path, _countof(path));
    if (!size || size >= _countof(path)) return false;
    std::wstring command = L"\"" + std::wstring(path) + L"\" " + id;
    STARTUPINFOW startup{sizeof(startup)};
    PROCESS_INFORMATION peer{};
    if (!CreateProcessW(path, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                        nullptr, nullptr, &startup, &peer)) return false;
    CloseHandle(peer.hThread);
    DWORD code = 1;
    const bool ok = WaitForSingleObject(peer.hProcess, 10000) == WAIT_OBJECT_0 &&
        GetExitCodeProcess(peer.hProcess, &code) && code == 0;
    CloseHandle(peer.hProcess);
    return ok;
}

int wmain(int argc, wchar_t** argv)
{
    const std::wstring id = argc == 2 ? argv[1] : std::to_wstring(GetCurrentProcessId());
    const auto lock = L"yr-spawn-check-game-" + id;
    const auto marker = L"yr-spawn-check-marker-" + id;
    HANDLE app{}, autoplay{};
    auto claim = [&](bool skip) {
        return ClaimInstance(skip, app, autoplay, lock.c_str(), marker.c_str());
    };
    OutputOwner owner;
    if (argc == 2) {
        if (owner.Claim(L".") || owner.Claim(L".\\.")) return 11;
        if (claim(false) != InstanceResult::AlreadyRunning || app || autoplay) return 1;
        if (claim(true) != InstanceResult::Ready || app || autoplay) return 2;
        return 0;
    }

    if (!owner.Claim() || !owner.Claim()) return 12;
    if (claim(true) != InstanceResult::Ready || app || autoplay) return 3;
    HANDLE collision = CreateEventW(nullptr, TRUE, FALSE, marker.c_str());
    if (!collision || claim(false) != InstanceResult::Error || app || autoplay) return 4;
    CloseHandle(collision);
    if (claim(false) != InstanceResult::Ready || !app || !autoplay) return 5;
    if (!CheckPeer(id)) return 6;
    CloseHandle(app);
    CloseHandle(autoplay);
    app = autoplay = nullptr;
    if (claim(false) != InstanceResult::Ready) return 7;
    CloseHandle(app);
    CloseHandle(autoplay);

    // Alter only this test process, after the peer has exited.
    DWORD_PTR before{}, after{}, system{};
    const auto process = GetCurrentProcess();
    if (!GetProcessAffinityMask(process, &before, &system) || !ApplyAffinity(false) ||
        !GetProcessAffinityMask(process, &after, &system) || after != before) return 8;
    if (!before) return ApplyAffinity(true) ? 9 : 0;
    if (!ApplyAffinity(true) || !GetProcessAffinityMask(process, &after, &system) ||
        after != FirstAllowedProcessor(before)) return 10;
    return 0;
}
