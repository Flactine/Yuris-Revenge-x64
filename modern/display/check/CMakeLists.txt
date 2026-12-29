# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.25)
project(yr_dx11_presenter_check LANGUAGES CXX)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Use a Windows x64 toolchain.")
endif()

enable_testing()
# Compile each fixed host entry once per worker. Shader and device objects
# are still created for every test, including simulated device changes.
option(YR_CHECK_CACHE_DXBC "Reuse identical host bytecode within a standalone check" ON)
if(YR_CHECK_CACHE_DXBC)
    add_compile_definitions(YR_CHECK_CACHE_DXBC)
endif()

# No Direct3D import library. The CPU path must start without any DirectX runtime.
add_executable(yr_cpu_presenter_check cpu_presenter_check.cpp ../cpu_frame.cpp)
target_compile_features(yr_cpu_presenter_check PRIVATE cxx_std_20)
target_compile_definitions(yr_cpu_presenter_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX YR_CPU_PRESENTER_CHECK)
target_link_libraries(yr_cpu_presenter_check PRIVATE user32 gdi32)
add_test(NAME cpu_frame_layout COMMAND yr_cpu_presenter_check layout)
add_test(NAME cpu_present_dx9 COMMAND yr_cpu_presenter_check dx9)
add_test(NAME cpu_present_gdi COMMAND yr_cpu_presenter_check gdi)
set_tests_properties(cpu_present_dx9 PROPERTIES SKIP_RETURN_CODE 77)

add_executable(yr_dx11_smaa_check dx11_smaa_check.cpp)
target_compile_features(yr_dx11_smaa_check PRIVATE cxx_std_20)
target_compile_definitions(yr_dx11_smaa_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(yr_dx11_smaa_check PRIVATE d3d11 dxgi d3dcompiler)
add_test(NAME dx11_smaa_warp COMMAND yr_dx11_smaa_check warp)
add_test(NAME dx11_smaa_hardware COMMAND yr_dx11_smaa_check hardware)
set_tests_properties(dx11_smaa_hardware PROPERTIES SKIP_RETURN_CODE 77)
add_executable(yr_render_budget_check render_budget_check.cpp
    ../dx11_frame_renderer.cpp ../dx11_sprite_raster.cpp ../dx11_voxel_raster.cpp ../../spotlight_brighten.cpp)
target_compile_features(yr_render_budget_check PRIVATE cxx_std_20)
target_compile_definitions(yr_render_budget_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(yr_render_budget_check PRIVATE d3d11 dxgi d3dcompiler)
add_test(NAME render_budget_policy COMMAND yr_render_budget_check)
add_test(NAME render_budget_hardware COMMAND yr_render_budget_check hardware)
add_test(NAME render_budget_warp COMMAND yr_render_budget_check warp)
set_tests_properties(render_budget_hardware render_budget_warp PROPERTIES SKIP_RETURN_CODE 77)
add_executable(yr_dx11_presenter_check
    dx11_presenter_check.cpp
    ../dx11_presenter.cpp
    ../dx11_frame_renderer.cpp
    ../dx11_sprite_raster.cpp
    ../dx11_voxel_raster.cpp
    ../../spotlight_brighten.cpp)
target_compile_features(yr_dx11_presenter_check PRIVATE cxx_std_20)
target_compile_definitions(yr_dx11_presenter_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(yr_dx11_presenter_check PRIVATE d3d11 dxgi d3dcompiler user32)

add_test(NAME dx11_warp COMMAND yr_dx11_presenter_check warp)
add_test(NAME dx11_hardware COMMAND yr_dx11_presenter_check hardware)
set_tests_properties(dx11_hardware PROPERTIES SKIP_RETURN_CODE 77)

add_executable(yr_dx11_scene_planes_check dx11_scene_planes_check.cpp
    ../dx11_sprite_raster.cpp ../dx11_voxel_raster.cpp ../../spotlight_brighten.cpp)
target_compile_features(yr_dx11_scene_planes_check PRIVATE cxx_std_20)
target_compile_definitions(yr_dx11_scene_planes_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(yr_dx11_scene_planes_check PRIVATE d3d11 dxgi d3dcompiler)
add_test(NAME dx11_scene_planes_warp COMMAND yr_dx11_scene_planes_check warp)
add_test(NAME dx11_scene_planes_hardware COMMAND yr_dx11_scene_planes_check hardware)
set_tests_properties(dx11_scene_planes_hardware PROPERTIES SKIP_RETURN_CODE 77)

add_executable(yr_dx11_rgb888_scene_check dx11_rgb888_scene_check.cpp
    ../dx11_frame_renderer.cpp ../dx11_sprite_raster.cpp ../dx11_voxel_raster.cpp ../../spotlight_brighten.cpp)
target_compile_features(yr_dx11_rgb888_scene_check PRIVATE cxx_std_20)
target_compile_definitions(yr_dx11_rgb888_scene_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(yr_dx11_rgb888_scene_check PRIVATE d3d11 dxgi d3dcompiler)
add_test(NAME dx11_rgb888_scene_warp COMMAND yr_dx11_rgb888_scene_check warp)
add_test(NAME dx11_rgb888_scene_hardware COMMAND yr_dx11_rgb888_scene_check hardware)
set_tests_properties(dx11_rgb888_scene_hardware PROPERTIES SKIP_RETURN_CODE 77)

add_executable(yr_dx11_cursor_check dx11_cursor_check.cpp ../dx11_frame_renderer.cpp)
target_compile_features(yr_dx11_cursor_check PRIVATE cxx_std_20)
target_compile_definitions(yr_dx11_cursor_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(yr_dx11_cursor_check PRIVATE d3d11 dxgi d3dcompiler)
add_test(NAME dx11_cursor_warp COMMAND yr_dx11_cursor_check warp)
add_test(NAME dx11_cursor_hardware COMMAND yr_dx11_cursor_check hardware)
set_tests_properties(dx11_cursor_hardware PROPERTIES SKIP_RETURN_CODE 77)

add_executable(yr_dx11_bloom_check dx11_bloom_check.cpp)
target_compile_features(yr_dx11_bloom_check PRIVATE cxx_std_20)
target_compile_definitions(yr_dx11_bloom_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(yr_dx11_bloom_check PRIVATE d3d11 dxgi d3dcompiler)
add_test(NAME dx11_bloom_warp COMMAND yr_dx11_bloom_check warp)
add_test(NAME dx11_bloom_hardware COMMAND yr_dx11_bloom_check hardware)
set_tests_properties(dx11_bloom_hardware PROPERTIES SKIP_RETURN_CODE 77)

add_executable(yr_dx11_emission_check dx11_emission_check.cpp
    ../dx11_sprite_raster.cpp ../dx11_voxel_raster.cpp ../../spotlight_brighten.cpp)
target_compile_features(yr_dx11_emission_check PRIVATE cxx_std_20)
target_compile_definitions(yr_dx11_emission_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(yr_dx11_emission_check PRIVATE d3d11 dxgi d3dcompiler)
add_test(NAME dx11_emission_warp COMMAND yr_dx11_emission_check warp)
add_test(NAME dx11_emission_hardware COMMAND yr_dx11_emission_check hardware)
set_tests_properties(dx11_emission_hardware PROPERTIES SKIP_RETURN_CODE 77)

add_executable(yr_dx11_bloom_composite_check dx11_bloom_composite_check.cpp ../dx11_frame_renderer.cpp)
target_compile_features(yr_dx11_bloom_composite_check PRIVATE cxx_std_20)
target_compile_definitions(yr_dx11_bloom_composite_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(yr_dx11_bloom_composite_check PRIVATE d3d11 dxgi d3dcompiler)
add_test(NAME dx11_bloom_composite_warp COMMAND yr_dx11_bloom_composite_check warp)
add_test(NAME dx11_bloom_composite_hardware COMMAND yr_dx11_bloom_composite_check hardware)
set_tests_properties(dx11_bloom_composite_hardware PROPERTIES SKIP_RETURN_CODE 77)

add_executable(yr_dx11_hdr_bloom_check dx11_hdr_bloom_check.cpp
    ../dx11_frame_renderer.cpp ../dx11_sprite_raster.cpp ../dx11_voxel_raster.cpp ../../spotlight_brighten.cpp)
target_compile_features(yr_dx11_hdr_bloom_check PRIVATE cxx_std_20)
target_compile_definitions(yr_dx11_hdr_bloom_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(yr_dx11_hdr_bloom_check PRIVATE d3d11 dxgi d3dcompiler)
add_test(NAME dx11_hdr_bloom_warp COMMAND yr_dx11_hdr_bloom_check warp)
add_test(NAME dx11_hdr_bloom_hardware COMMAND yr_dx11_hdr_bloom_check hardware)
set_tests_properties(dx11_hdr_bloom_hardware PROPERTIES SKIP_RETURN_CODE 77)

add_executable(yr_dx11_render_pass_check dx11_render_pass_check.cpp
    ../dx11_sprite_raster.cpp ../dx11_voxel_raster.cpp ../../spotlight_brighten.cpp)
target_compile_features(yr_dx11_render_pass_check PRIVATE cxx_std_20)
target_compile_definitions(yr_dx11_render_pass_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(yr_dx11_render_pass_check PRIVATE d3d11 dxgi d3dcompiler)
add_test(NAME dx11_render_pass_warp COMMAND yr_dx11_render_pass_check warp)
add_test(NAME dx11_render_pass_hardware COMMAND yr_dx11_render_pass_check hardware)
set_tests_properties(dx11_render_pass_hardware PROPERTIES SKIP_RETURN_CODE 77)
add_executable(yr_dx11_water_check dx11_water_check.cpp
    ../dx11_frame_renderer.cpp ../dx11_sprite_raster.cpp ../dx11_voxel_raster.cpp ../../spotlight_brighten.cpp)
target_compile_features(yr_dx11_water_check PRIVATE cxx_std_20)
target_compile_definitions(yr_dx11_water_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(yr_dx11_water_check PRIVATE d3d11 dxgi d3dcompiler)
add_test(NAME dx11_water_warp COMMAND yr_dx11_water_check warp)
add_test(NAME dx11_water_hardware COMMAND yr_dx11_water_check hardware)
set_tests_properties(dx11_water_hardware PROPERTIES SKIP_RETURN_CODE 77)
foreach(kind IN ITEMS building combat bright)
    add_test(NAME dx11_hdr_${kind}_warp COMMAND yr_dx11_hdr_bloom_check warp ${kind})
    add_test(NAME dx11_hdr_${kind}_hardware COMMAND yr_dx11_hdr_bloom_check hardware ${kind})
    set_tests_properties(dx11_hdr_${kind}_hardware PROPERTIES SKIP_RETURN_CODE 77)
endforeach()

# Supply the pinned TibSun code directory to compare against the engine blitter.
if(TIBSUN_CODE_DIR)
    get_filename_component(repo "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
    if(NOT EXISTS "${TIBSUN_CODE_DIR}/always.h")
        message(FATAL_ERROR "Set TIBSUN_CODE_DIR to the pinned TibSun code directory.")
    endif()

    set(headers "${CMAKE_CURRENT_BINARY_DIR}/legacy-headers")
    file(GLOB_RECURSE legacy_headers CONFIGURE_DEPENDS RELATIVE "${TIBSUN_CODE_DIR}"
        "${TIBSUN_CODE_DIR}/*.h" "${TIBSUN_CODE_DIR}/*.hh" "${TIBSUN_CODE_DIR}/*.hpp" "${TIBSUN_CODE_DIR}/*.inl")
    foreach(header IN LISTS legacy_headers)
        if(NOT EXISTS "${repo}/include/${header}" AND NOT header STREQUAL "always.h")
            configure_file("${TIBSUN_CODE_DIR}/${header}" "${headers}/${header}" COPYONLY)
        endif()
    endforeach()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${TIBSUN_CODE_DIR}/always.h")
    file(READ "${TIBSUN_CODE_DIR}/always.h" always)
    string(REPLACE "#define override" "// Native C++ override" always "${always}")
    file(CONFIGURE OUTPUT "${headers}/always.h" CONTENT "${always}" @ONLY)

    add_executable(yr_dx11_clipped_sprite_check dx11_clipped_sprite_check.cpp
        ../dx11_sprite_raster.cpp ../dx11_voxel_raster.cpp
        "${repo}/src/abuffer.cpp" "${repo}/src/alphalighting.cpp" "${repo}/src/blit.cpp"
        "${repo}/src/buff.cpp" "${repo}/src/xsurface.cpp" "${repo}/src/zbuffer.cpp")
    target_compile_features(yr_dx11_clipped_sprite_check PRIVATE cxx_std_20)
    target_compile_definitions(yr_dx11_clipped_sprite_check PRIVATE
        WIN32 YR_MODERN_BUILD NDEBUG _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS)
    target_include_directories(yr_dx11_clipped_sprite_check PRIVATE "${repo}/include" "${headers}" "${repo}/modern")
    target_compile_options(yr_dx11_clipped_sprite_check PRIVATE /Gy /Zc:inline /Zc:strictStrings-)
    target_link_options(yr_dx11_clipped_sprite_check PRIVATE /OPT:REF)
    target_link_libraries(yr_dx11_clipped_sprite_check PRIVATE d3d11 d3dcompiler)

    add_test(NAME dx11_clipped_sprite_warp COMMAND yr_dx11_clipped_sprite_check warp)
    add_test(NAME dx11_clipped_sprite_hardware COMMAND yr_dx11_clipped_sprite_check hardware)
    set_tests_properties(dx11_clipped_sprite_hardware PROPERTIES SKIP_RETURN_CODE 77)
endif()
