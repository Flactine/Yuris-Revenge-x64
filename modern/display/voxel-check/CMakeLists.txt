# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.24)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(yr_dx11_voxel_projection_check LANGUAGES CXX)
    set(YR_LEGACY_HEADERS "" CACHE PATH "Generated legacy-headers directory from an x64 game build")
    enable_testing()
else()
    set(YR_LEGACY_HEADERS "${legacy_headers}")
endif()

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Use a Windows x64 toolchain.")
endif()

if(NOT EXISTS "${YR_LEGACY_HEADERS}/voxlib.h")
    message(FATAL_ERROR "Set YR_LEGACY_HEADERS to the generated header directory of an x64 build.")
endif()

add_executable(yr_dx11_voxel_projection_check
    dx11_voxel_projection_check.cpp
    ../dx11_sprite_raster.cpp
    ../dx11_voxel_raster.cpp
    ../../voxel_raster.cpp)
target_include_directories(yr_dx11_voxel_projection_check PRIVATE
    .. ../.. "${YR_LEGACY_HEADERS}")
target_compile_features(yr_dx11_voxel_projection_check PRIVATE cxx_std_20)
target_compile_definitions(yr_dx11_voxel_projection_check PRIVATE
    WIN32_LEAN_AND_MEAN NDEBUG YR_MODERN_BUILD NO_BLOWFISH_DLL YR_DX11_VOXEL_CHECK)
target_compile_options(yr_dx11_voxel_projection_check PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/Zc:strictStrings->)
target_link_libraries(yr_dx11_voxel_projection_check PRIVATE d3d11 dxgi d3dcompiler)

add_test(NAME voxel_projection_warp COMMAND yr_dx11_voxel_projection_check warp)
add_test(NAME voxel_projection_hardware COMMAND yr_dx11_voxel_projection_check hardware)
set_tests_properties(voxel_projection_hardware PROPERTIES SKIP_RETURN_CODE 77)
