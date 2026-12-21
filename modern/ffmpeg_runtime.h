// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <windows.h>
#include <delayimp.h>
#include <libavformat/version_major.h>
#include <libavcodec/version_major.h>
#include <libavutil/version.h>

// Emit delay descriptors only for the codecs actually used by this object.
// Derive the names from the same shared SDK that supplied the import libs.
#define YR_CODEC_STRING_I(n) #n
#define YR_CODEC_STRING(n) YR_CODEC_STRING_I(n)
#define YR_CODEC_NAME(name, major) name "-" YR_CODEC_STRING(major) ".dll"
#define YR_AVUTIL YR_CODEC_NAME("avutil",LIBAVUTIL_VERSION_MAJOR)
#define YR_AVCODEC YR_CODEC_NAME("avcodec",LIBAVCODEC_VERSION_MAJOR)
#define YR_AVFORMAT YR_CODEC_NAME("avformat",LIBAVFORMAT_VERSION_MAJOR)
#pragma comment(lib,"delayimp.lib")

namespace YR::Media {
inline bool ResolveImports(const char* name) noexcept
{
    // Only handle the delay helper's missing module / export exceptions.
    // Decoder errors and faults in third-party code must not be swallowed.
    __try {
        return SUCCEEDED(__HrLoadAllImportsForDll(name));
    } __except ((GetExceptionCode()==VcppException(ERROR_SEVERITY_ERROR,ERROR_MOD_NOT_FOUND) ||
                 GetExceptionCode()==VcppException(ERROR_SEVERITY_ERROR,ERROR_PROC_NOT_FOUND))
                 ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        return false;
    }
}

inline bool CommonCodecs() noexcept
{
    // Complete the import table before any FFmpeg object is constructed:
    // even the cleanup paths call into the DLLs.
    static const bool ready=ResolveImports(YR_AVUTIL) && ResolveImports(YR_AVCODEC)
        && ResolveImports(YR_AVFORMAT);
    return ready;
}
}
