// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <dxgi1_2.h>
#ifdef YR_ZEP_BENCHMARK
#include "vxl_benchmark.h"
#endif

namespace YR::Display {

inline bool UnsupportedFlip(HRESULT result) noexcept
{
    return result == DXGI_ERROR_INVALID_CALL || result == DXGI_ERROR_UNSUPPORTED ||
        result == E_INVALIDARG || result == E_NOTIMPL || result == E_NOINTERFACE;
}

// The probe submits a real frame if accepted. Never follow a successful
// Present1 (including DXGI status codes) with a second Present.
inline HRESULT SubmitSwapChain(IDXGISwapChain& chain, IDXGISwapChain1* probe) noexcept
{
#ifdef YR_ZEP_BENCHMARK
    const UINT interval = VxlBench::Uncapped() ? 0u : 1u;
#else
    constexpr UINT interval = 1;
#endif
    const DXGI_PRESENT_PARAMETERS parameters{};
    const HRESULT result = probe ? probe->Present1(interval, DXGI_PRESENT_DO_NOT_WAIT, &parameters)
                                 : chain.Present(interval, 0);
#ifdef YR_ZEP_BENCHMARK
    if (!interval && result == S_OK) YR_VXL_ADD(uncapped_present, 1);
#endif
    return result;
}

} // namespace YR::Display
