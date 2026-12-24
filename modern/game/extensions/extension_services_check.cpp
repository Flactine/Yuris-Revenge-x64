// SPDX-License-Identifier: GPL-3.0-or-later
#include "extension_host.h"
#include "../ui_controls.h"
#include <cstdio>
#include <cstdlib>
#include <string>

namespace {
void Require(bool ok, const char* message)
{
    if (ok) return;
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(EXIT_FAILURE);
}

void __cdecl Record(void* context, const char* message)
{
    auto& log = *static_cast<std::string*>(context);
    log += message;
    log += ';';
}

YR_LocalCallbackV1 notify{};
void* recipient{};
uint32_t channels{};
bool Bind(uint32_t mask,YR_LocalCallbackV1 sink,void* user) {
    if (recipient && user!=recipient) return false;
    notify=sink;
    recipient=mask?user:nullptr;
    channels=mask;
    return true;
}
void Send(uint32_t channel) {
    Require(notify && recipient,"event sink connected");
    const YR_LocalNoticeV1 n{sizeof(n),channel};
    notify(recipient,&n);
}
void Configure(const wchar_t* primary, const wchar_t* companions)
{
    Require(!_wputenv_s(L"YR_X64_EXTENSION", primary) &&
        !_wputenv_s(L"YR_X64_EXTENSIONS", companions), "set environment");
}
} // namespace

int wmain(int argc, wchar_t** argv)
{
    Require(argc == 4, "three DLL paths");
    const auto a = argv[1], b = argv[2], bad = argv[3];
    const std::wstring both = std::wstring(a) + L";" + b;
    const std::wstring duplicate = std::wstring(b) + L";" + bad;
    std::string log;
    GameExtensions::Module group(Record, &log, nullptr, [](const YR_ControlSkinV1&){ return false; },Bind);
    auto present = [&](const char* name) { return group.FindService(name, 1, sizeof(void*)) != nullptr; };
    auto expect = [&](const char* text) {
        if (log != text) std::fprintf(stderr, "logged %s\nexpected %s\n", log.c_str(), text);
        Require(log == text, "lifecycle order");
        log.clear();
    };

    Require(!group.Load(a) && present("sample.primary"), "single DLL publishes");
    Require(group.Widgets() && group.Widgets()->Count()==1, "one control owner");
    Require(channels==(YR_NOTICE_SESSION|YR_NOTICE_OBJECT),"subscription categories");
    Send(YR_NOTICE_OBJECT);
    Send(YR_NOTICE_MAP);
    auto active = group.ServiceRevision();
    group.After_Logic(10);
    group.Stop();
    Require(!present("sample.primary") && group.ServiceRevision() != active, "revoke standalone");
    Require(!notify && !recipient && !channels,"events disconnected before unload");
    expect("A+;A publish;A alone;A object;A solo;A disconnect;A-;");

    for (bool combined : {false, true}) {
        Configure(combined ? L"" : a, combined ? both.c_str() : b);
        group.Load_Configured();
        Require(present("sample.primary") && present("sample.secondary"), "both registered");
        const auto& buttons=group.Widgets()->DrawList(100,100);
        Require(buttons.size()==2 && buttons[0]->owner!=buttons[1]->owner &&
            !buttons[0]->owner->api.close(buttons[0]->owner,buttons[1]->id), "isolated control owners");
        Require(!group.FindService("sample.secondary", 2, 1) &&
            !group.FindService("sample.secondary", 1, sizeof(void*) + 1), "reject incompatible service");
        Require(channels==7,"combined subscriptions");
        Send(YR_NOTICE_SESSION);
        Send(YR_NOTICE_OBJECT);
        Send(YR_NOTICE_MAP);
        active = group.ServiceRevision();
        Require(group.Load(a) && group.ServiceRevision() == active, "refuse replacement while active");
        group.After_Logic(10);
        group.Stop();
        group.Stop();
        group.After_Logic(11);
        Require(!present("sample.secondary") && !GetModuleHandleW(b) && !GetModuleHandleW(a),
            "no stale service or DLL references");
        expect("A+;B+;A publish;B publish;A bound;B bound;Native extension loaded;A session;B session;A object;B map;A called;B called;"
            "B disconnect;A disconnect;B-;A-;");
    }

    Configure(a, bad);
    group.Load_Configured();
    Require(present("sample.primary") && !present("sample.secondary") && !GetModuleHandleW(bad),
        "rollback failed connect and restore primary");
    Require(group.Widgets() && group.Widgets()->Count()==1, "discard failed group controls");
    Require(channels==(YR_NOTICE_SESSION|YR_NOTICE_OBJECT),"failed group leaves no event subscriptions");
    group.After_Logic(20);
    group.Stop();
    expect("A+;B+;A publish;B publish;A bound;B bound;B disconnect;A disconnect;B-;A-;"
        "Native extension service connection failed;Native extension group rolled back; retrying primary only;"
        "A+;A publish;A alone;Native extension loaded;A solo;A disconnect;A-;");

    Configure(a, duplicate.c_str());
    group.Load_Configured();
    Require(present("sample.primary") && !present("sample.secondary") &&
        log.find("registration failed") != std::string::npos, "reject duplicate name/version");
    group.Stop();
    log.clear();
    Configure(a, a);
    group.Load_Configured();
    Require(present("sample.primary") && log.find("Duplicate native extension DLL") != std::string::npos,
        "reject duplicate module before second start");
    group.Stop();
    Require(!GetModuleHandleW(a), "release duplicate handle");
    Configure(L"relative.dll", b);
    group.Load_Configured();
    Require(!present("sample.secondary") && !GetModuleHandleW(b), "no activation after primary failure");
    std::puts("PASS service discovery, two-way callbacks, rollback and reverse shutdown");
}
