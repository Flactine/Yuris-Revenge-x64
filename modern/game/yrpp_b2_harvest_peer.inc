// SPDX-License-Identifier: GPL-3.0-or-later
// Test DLL only. No borrowed pointer survives the arming call.
static YR_BHarvestV1 sample24{};
static int32_t result24;
static bool pending24;
static int32_t __cdecl HarvestProbe(YR_BHarvestV1* request,int32_t arm) {
    if (arm) {
        sample24=*request;
        result24=0;
        pending24=true;
        return 1;
    }
    *request=sample24;
    return result24;
}
