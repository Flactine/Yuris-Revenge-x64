// SPDX-License-Identifier: GPL-3.0-or-later
#include "bootstrap.h"
#include <windows.h>

namespace {
YR_BootstrapNamesV1 names{};
int32_t __cdecl Start(const YR_ExtensionHostV1*, void** state) {
    names.struct_size = sizeof(names);
    names.flags = YR_NAMES_FALLBACK_MD;
    names.window_title[0] = 0x66d9;
    strcpy_s(names.suffix, "wod");
    strcpy_s(names.files[YR_NAME_AI], "CustomAI.ini");
    *state = &names;
    return 0;
}
void __cdecl Stop(void*) { names = {}; }
int32_t __cdecl Publish(void*, const YR_ServicesV1* registry) {
    wchar_t test[8]{};
    GetEnvironmentVariableW(L"YR_TEST_BOOTSTRAP", test, 8);
    if (*test == '2') --names.struct_size;
    if (*test == '3') memset(names.suffix, 'A', sizeof(names.suffix));
    return registry->publish(registry->context, YR_BOOTSTRAP_NAMES_SERVICE, 1, &names,
        *test == '4' ? sizeof(names)-1 : sizeof(names));
}
const YR_ExtensionApiV1 api{sizeof(api), 1, Start, Stop, nullptr};
const YR_ServiceHooksV1 hooks{sizeof(hooks), 1, Publish, nullptr, nullptr};
}
extern "C" __declspec(dllexport) const YR_ExtensionApiV1* __cdecl YR_Extension_Bootstrap(uint32_t v) {
    return v == 1 ? &api : nullptr;
}
extern "C" __declspec(dllexport) const YR_ServiceHooksV1* __cdecl YR_Extension_Services(uint32_t v) {
    return v == 1 ? &hooks : nullptr;
}
