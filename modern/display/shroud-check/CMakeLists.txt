# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.25)
project(yr_dx11_shroud_mask_check LANGUAGES CXX)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Use a Windows x64 toolchain.")
endif()

get_filename_component(repo "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
set(YR_X64_REFERENCE_BUILD "${repo}/build/DX11-08-verify/ffmpeg" CACHE PATH "Existing Release x64 core and headers")
set(core "${YR_X64_REFERENCE_BUILD}/Release/yr_modern_core.lib")
set(headers "${YR_X64_REFERENCE_BUILD}/legacy-headers")
if(NOT EXISTS "${core}" OR NOT EXISTS "${headers}/always.h")
    message(FATAL_ERROR "Set YR_X64_REFERENCE_BUILD to an existing Release x64 build.")
endif()

enable_testing()
add_executable(yr_dx11_shroud_mask_check dx11_shroud_mask_check.cpp
    ../dx11_shroud_mask.cpp ../../shroud_blit.cpp)
add_executable(yr_shroud_blit_check ../../shroud_blit_check.cpp ../../shroud_blit.cpp)
foreach(target IN ITEMS yr_dx11_shroud_mask_check yr_shroud_blit_check)
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_compile_definitions(${target} PRIVATE
        WIN32 YR_MODERN_BUILD _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS)
    target_include_directories(${target} PRIVATE "${headers}" "${repo}/modern")
    target_compile_options(${target} PRIVATE /Zc:strictStrings-)
    target_link_libraries(${target} PRIVATE "${core}")
endforeach()
target_compile_definitions(yr_dx11_shroud_mask_check PRIVATE YR_DX11_SHROUD_CHECK)
target_link_libraries(yr_dx11_shroud_mask_check PRIVATE d3d11 d3dcompiler)

add_library(yr_dx11_shroud_call_sites OBJECT EXCLUDE_FROM_ALL
    "${repo}/src/cell.cpp" "${repo}/src/tactical.cpp" "${repo}/modern/game/shroud.cpp")
target_compile_features(yr_dx11_shroud_call_sites PRIVATE cxx_std_20)
target_compile_definitions(yr_dx11_shroud_call_sites PRIVATE WIN32 _WINDOWS YR_MODERN_BUILD
    YR_X64_DX11 _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS NO_BLOWFISH_DLL)
target_include_directories(yr_dx11_shroud_call_sites PRIVATE "${headers}"
    "${headers}/vqalib" "${repo}/src/resources" "${repo}/modern")
target_compile_options(yr_dx11_shroud_call_sites PRIVATE /Zc:strictStrings-)

add_test(NAME shroud_blit_cpu COMMAND yr_shroud_blit_check)
add_test(NAME dx11_shroud_mask_warp COMMAND yr_dx11_shroud_mask_check warp)
add_test(NAME dx11_shroud_mask_hardware COMMAND yr_dx11_shroud_mask_check hardware)
set_tests_properties(dx11_shroud_mask_hardware PROPERTIES SKIP_RETURN_CODE 77)
