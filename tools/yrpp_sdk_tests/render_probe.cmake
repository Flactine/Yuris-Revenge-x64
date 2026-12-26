# SPDX-License-Identifier: GPL-3.0-or-later
# Offline compiler from the Windows SDK. Neither the game nor the example
# DLL needs to load a shader compiler. The same example builds in the SDK ZIP.
function(yr_render_example headers)
    set(base "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
    set(out "${CMAKE_CURRENT_BINARY_DIR}/render-example/$<CONFIG>")
    find_program(YR_FXC NAMES fxc.exe
        HINTS "$ENV{WindowsSdkVerBinPath}/x64"
              "[HKEY_LOCAL_MACHINE/SOFTWARE/Microsoft/Windows Kits/Installed Roots;KitsRoot10]/bin/${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}/x64"
        REQUIRED)
    add_custom_command(OUTPUT "${out}/render_example.inc"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${out}"
        COMMAND "${YR_FXC}" /nologo /Ges /O3 /T cs_5_0 /E Main /I "${headers}" /Vn WorldExample
                /Fh "${out}/render_example.inc" "${base}/render_example.hlsl"
        DEPENDS "${base}/render_example.hlsl" "${headers}/render_pass.inc"
        VERBATIM)
    add_custom_target(yr_render_example_code DEPENDS "${out}/render_example.inc")
    foreach(name IN LISTS ARGN)
        add_library(${name} MODULE "${base}/render_example.cpp")
        target_compile_features(${name} PRIVATE cxx_std_20)
        target_include_directories(${name} PRIVATE "${out}" "${headers}")
        add_dependencies(${name} yr_render_example_code)
    endforeach()
endfunction()
