# The full game is an explicit target while platform migrations remain in flight.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    return()
endif()

enable_language(RC)
# The retail Blowfish COM DLL is x86. Use the built-in implementation in this x64 directory.
add_compile_definitions(NO_BLOWFISH_DLL)
target_sources(yr_modern_core PRIVATE
    extensions/extension_host.cpp frame_trace.cpp frame_trace_capture.cpp ime.cpp)
file(GLOB_RECURSE game_sources CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/src/*.cpp")
# Standalone x64 does not use the legacy launcher protocol.
list(REMOVE_ITEM game_sources "${PROJECT_SOURCE_DIR}/src/copyprotection.cpp")
# These complete translation units already have native implementations in the core.
list(REMOVE_ITEM game_sources
    "${PROJECT_SOURCE_DIR}/src/getcpu.cpp"
    "${PROJECT_SOURCE_DIR}/src/mpu.cpp"
    "${PROJECT_SOURCE_DIR}/src/lcw.cpp"
    "${PROJECT_SOURCE_DIR}/src/lcwuncmp.cpp")

add_executable(yr_game_x64 WIN32 EXCLUDE_FROM_ALL
    ${game_sources}
    ../audio/music_catalog.cpp
    battle_assets.cpp
    building_index.cpp
    production_index.cpp
    ares_radar_jam.cpp
    frame_cost.cpp
    performance_hud.cpp
    hotkey_settings.cpp
    hotkey_dialog.cpp
    ui_tutorial.cpp
    ui_tutorial_paint.cpp
    ui_tutorial_game.cpp
    sidebar_scale.cpp
    sidebar_modules.cpp
    battlefield_camera.cpp
    spawn.cpp
    spawn_config.cpp
    ../network/udp_interfaces.cpp
    spawn_dump.cpp
    spawn_statistics.cpp
    spawn_replay.cpp
    spawn_replay_reader.cpp
    spawn_playback.cpp
    spawn_network.cpp
    spawn_skirmish.cpp
    spawn_load.cpp
    ares_defence.cpp
    ares_sw.cpp
    ares_triggers.cpp
    campaign_refs.cpp
    ares_delivery.cpp
    ares_powers.cpp
    ares_prism.cpp
    ares_firestorm.cpp
    ares_foundation.cpp
    ares_drop.cpp
    ares_bounty.cpp
    ares_ore.cpp
    ares_payload.cpp
    ares_factories.cpp
    ares_income.cpp
    ares_requirements.cpp
    ares_armor.cpp
    ares_conversion.cpp
    ares_emp.cpp
    ares_hijack.cpp
    ares_status.cpp
    ares_ui.cpp
    extensions/extension_sidebar.cpp
    extensions/render_host.cpp
    seasonal_art.cpp
    extensions/rules_session.cpp
    extensions/phase3_rules.cpp
    extensions/rule_views.cpp
    extensions/production_lines.cpp
    extensions/airport_exit.cpp
    extensions/airport.cpp
    extensions/line_job.cpp
    extensions/core_delivery.cpp
    extensions/extension_ui.cpp
    extensions/yard_ui.cpp
    extensions/control_session.cpp
    extensions/counter_runtime.cpp
    extensions/unit_spawn.cpp
    extensions/techno_policy.cpp
    extensions/map_rules.cpp
    extensions/team_load.cpp
    extensions/script_lists.cpp
    extensions/team_chrono.cpp
    extensions/team_repair.cpp
    extensions/team_flow.cpp
    extensions/team_combat.cpp
    extensions/team_raid.cpp
    extensions/team_raid_orders.cpp
    extensions/ai_conditions.cpp
    extensions/condition_values.cpp
    extensions/tech_routes.cpp
    extensions/team_combat_orders.cpp
    extensions/team_masks.cpp
    extensions/team_orders.cpp
    extensions/map_actions.cpp
    extensions/map_events.cpp
    extensions/map_strike.cpp
    extensions/house_actions.cpp
    extensions/mission_actions.cpp
    extensions/drop_crate.cpp
    extensions/banners.cpp
    extensions/build_limits.cpp
    extensions/placing.cpp
    extensions/simulation_bridge.cpp
    extensions/yrpp_a.cpp extensions/yrpp_a_world.cpp extensions/yrpp_a_refs.cpp
    extensions/yrpp_b.cpp extensions/yrpp_b_native.cpp
    extensions/tooltip_ui.cpp
    extensions/cameo_order.cpp
    extensions/selected_display.cpp
    extensions/factory_overlay.cpp
    extensions/sw_sidebar.cpp
    ares_effects.cpp
    ares_weapon_options.cpp
    ares_special.cpp
    ares_operator.cpp
    ../display/dx11_frame_renderer.cpp
    ../display/dx11_presenter.cpp
    ../display/dx11_sprite_raster.cpp
    ../display/dx11_shroud_mask.cpp
    ../display/dx11_voxel_raster.cpp
    ../display/game_display.cpp
    ../display/cpu_frame.cpp
    ../display/cpu_presenter.cpp
    vector_font.cpp
    gpu_sprite_batch.cpp
    gpu_shroud.cpp
    endgame_shp.cpp
    shroud.cpp
    window_pixels.manifest
    "${PROJECT_SOURCE_DIR}/src/resources/gamemd.rc")
set_target_properties(yr_game_x64 PROPERTIES OUTPUT_NAME gamemd_x64)
# Regression fixtures replace selected translation units and supply their own
# entry point. Keep the generator's per-configuration paths, excluding the RC.
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/yr_game_x64-$<CONFIG>.objects"
    CONTENT "$<JOIN:$<FILTER:$<TARGET_OBJECTS:yr_game_x64>,INCLUDE,[.]obj$>,\n>\n")

# Compile the same SM4/SM5 programs as the standalone checks, once per build.
# Keep the tool out of the shipped game directory and isolate configurations.
add_executable(yr_build_raster_shaders EXCLUDE_FROM_ALL
    ../display/build_raster_shaders.cpp
    ../display/dx11_sprite_raster.cpp
    ../display/dx11_voxel_raster.cpp)
target_compile_features(yr_build_raster_shaders PRIVATE cxx_std_20)
target_compile_definitions(yr_build_raster_shaders PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
target_link_libraries(yr_build_raster_shaders PRIVATE d3d11 d3dcompiler)
set_target_properties(yr_build_raster_shaders PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/shader-tool")
set(raster_dir "${CMAKE_CURRENT_BINARY_DIR}/raster/$<CONFIG>")
# Keep one definition for sprites, voxels and SMAA. An inline lookup in a
# generated header lets a partial relink silently select an older shader set.
set(raster_code "${raster_dir}/yr_raster_bytecode.inc")
add_custom_command(OUTPUT "${raster_code}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${raster_dir}"
    COMMAND yr_build_raster_shaders "${raster_code}"
    DEPENDS yr_build_raster_shaders
    VERBATIM)
add_custom_target(yr_raster_code DEPENDS "${raster_code}")
function(yr_use_game_raster target)
    add_dependencies(${target} yr_raster_code)
    target_sources(${target} PRIVATE ../display/yr_raster_bytecode.cpp)
    target_include_directories(${target} PRIVATE "${raster_dir}")
    target_compile_definitions(${target} PRIVATE YR_PRECOMPILED_RASTER)
endfunction()
yr_use_game_raster(yr_game_x64)
option(YR_PATH_BENCHMARK "Enable offline bank crossing diagnostics" OFF)
if(YR_PATH_BENCHMARK)
    set_property(SOURCE "${PROJECT_SOURCE_DIR}/src/astar.cpp" "${PROJECT_SOURCE_DIR}/src/mainloop.cpp"
        "${PROJECT_SOURCE_DIR}/src/foot.cpp" "${PROJECT_SOURCE_DIR}/src/cell.cpp"
        "${PROJECT_SOURCE_DIR}/src/scenario.cpp" "${PROJECT_SOURCE_DIR}/src/map.cpp"
        "${PROJECT_SOURCE_DIR}/src/drive.cpp"
        "${PROJECT_SOURCE_DIR}/src/unit.cpp" "${PROJECT_SOURCE_DIR}/src/display.cpp"
        APPEND PROPERTY COMPILE_DEFINITIONS YR_PATH_BENCHMARK)
endif()
option(YR_ZEP_BENCHMARK "Compile the offline ZEP and tank pose benchmark driver" OFF)
if(YR_ZEP_BENCHMARK)
    target_compile_definitions(yr_game_x64 PRIVATE YR_ZEP_BENCHMARK)
endif()
# Refresh the revision on incremental builds, but only write on change.
set(yr_revision "${CMAKE_CURRENT_BINARY_DIR}/generated/yr_crash_revision.h")
add_custom_target(yr_crash_revision
    COMMAND "${CMAKE_COMMAND}" "-DROOT=${PROJECT_SOURCE_DIR}" "-DOUTPUT=${yr_revision}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/crash_revision.cmake"
    BYPRODUCTS "${yr_revision}" VERBATIM)
add_dependencies(yr_modern_core yr_crash_revision)
target_include_directories(yr_modern_core PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")

# DIA stays on the build host. Index before verifying the final EXE.
option(YR_CRASH_INDEX "Embed Release crash locations using the Visual Studio DIA SDK" ON)
if(YR_CRASH_INDEX)
    find_path(yr_dia_root NAMES include/dia2.h
        HINTS "${CMAKE_GENERATOR_INSTANCE}/DIA SDK" "$ENV{VSINSTALLDIR}/DIA SDK"
        NO_DEFAULT_PATH REQUIRED)
    set(yr_dia "${yr_dia_root}/bin/amd64/msdia140.dll")
    set(yr_dia "${yr_dia}" PARENT_SCOPE)
    add_executable(yr_build_crash_index EXCLUDE_FROM_ALL build_crash_index.cpp)
    target_compile_features(yr_build_crash_index PRIVATE cxx_std_17)
    target_include_directories(yr_build_crash_index PRIVATE "${yr_dia_root}/include")
    target_link_libraries(yr_build_crash_index PRIVATE ole32 oleaut32)
    add_dependencies(yr_game_x64 yr_build_crash_index)
    add_custom_command(TARGET yr_game_x64 POST_BUILD
        COMMAND "$<TARGET_FILE:yr_build_crash_index>" "${yr_dia}" "$<TARGET_FILE:yr_game_x64>"
            "$<TARGET_PDB_FILE:yr_game_x64>" "$<CONFIG>"
        COMMENT "Indexing native crash locations" VERBATIM)
endif()
# Check the player binary even in builds with tests disabled. An eager
# import can abort the loader before WindowData can select its legacy path.
if(MSVC)
    set(yr_check_game_imports "${CMAKE_COMMAND}" "-DLINKER=${CMAKE_LINKER}"
        "-DIMAGE=$<TARGET_FILE:yr_game_x64>" "-DMEDIA=$<BOOL:${FFmpeg_ROOT}>"
        "-DSTATIC_MEDIA=${yr_static_media}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/check_game_imports.cmake")
    get_filename_component(yr_linker_name "${CMAKE_LINKER}" NAME_WE)
    string(TOLOWER "${yr_linker_name}" yr_linker_name)
    if(yr_linker_name STREQUAL "link")
        add_custom_command(TARGET yr_game_x64 POST_BUILD
            COMMAND ${yr_check_game_imports}
            COMMENT "Checking game startup imports for legacy Windows" VERBATIM)
    endif()
endif()
add_custom_command(TARGET yr_game_x64 POST_BUILD
    COMMAND powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass
        -File "${PROJECT_SOURCE_DIR}/tools/verify-game-x64.ps1"
        -ExecutablePath "$<TARGET_FILE:yr_game_x64>" -ShaderTool "$<TARGET_FILE:yr_build_raster_shaders>"
        -StaticMedia "${yr_static_media}"
        -RevisionFile "${yr_revision}" -Symbols "$<TARGET_PDB_FILE:yr_game_x64>"
        -Indexed "$<IF:$<AND:$<BOOL:${YR_CRASH_INDEX}>,$<CONFIG:Release,RelWithDebInfo>>,ON,OFF>"
    COMMENT "Verifying embedded game shaders and window DPI policy"
    VERBATIM)
set(YR_GAME_DATA_DIR "" CACHE PATH "Installed Yuri's Revenge game data for Visual Studio debugging")
if(YR_GAME_DATA_DIR)
    if(NOT IS_DIRECTORY "${YR_GAME_DATA_DIR}")
        message(FATAL_ERROR "YR_GAME_DATA_DIR must point to an existing game directory.")
    endif()
    set_target_properties(yr_game_x64 PROPERTIES
        EXCLUDE_FROM_ALL FALSE
        VS_DEBUGGER_WORKING_DIRECTORY "${YR_GAME_DATA_DIR}"
        VS_DEBUGGER_ENVIRONMENT "YR_X64_GAME_DIR=${YR_GAME_DATA_DIR}\nYR_X64_STARTUP_TRACE=$<TARGET_FILE_DIR:yr_game_x64>/yr-x64-debug.log")
    if(FFmpeg_ROOT AND NOT yr_static_media)
        set_property(TARGET yr_game_x64 APPEND_STRING PROPERTY VS_DEBUGGER_ENVIRONMENT
            "\nPATH=${FFmpeg_ROOT}/bin;%PATH%")
    endif()
endif()
target_compile_features(yr_game_x64 PRIVATE cxx_std_20)
if(MSVC)
    set_source_files_properties(hotkey_settings.cpp hotkey_dialog.cpp ui_tutorial.cpp ui_tutorial_paint.cpp
        ui_tutorial_check.cpp PROPERTIES COMPILE_OPTIONS "/utf-8")
endif()
target_compile_definitions(yr_game_x64 PRIVATE
    WIN32 YR_MODERN_BUILD YR_X64_DX11 _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS)
if(FFmpeg_ROOT)
    target_compile_definitions(yr_game_x64 PRIVATE YR_HAVE_AUDIO_OGG)
    yr_delay_media(yr_game_x64 avutil avcodec avformat swscale swresample)
endif()
target_compile_options(yr_game_x64 PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/Zc:strictStrings->")
# Keep matching symbols on the build machine for postmortem debugging.
# Keep optimized builds debuggable without shipping absolute PDB paths.
if(MSVC)
    foreach(engine_target IN ITEMS yr_modern_core yr_game_x64)
        target_compile_options(${engine_target} PRIVATE "$<$<AND:$<CONFIG:Release>,$<COMPILE_LANGUAGE:CXX>>:/Z7>")
    endforeach()
    target_link_options(yr_game_x64 PRIVATE
        "$<$<CONFIG:Release>:/DEBUG:FULL;/INCREMENTAL:NO;/OPT:REF;/OPT:ICF>"
        "$<$<CONFIG:Release,RelWithDebInfo>:/PDBALTPATH:$<TARGET_PDB_FILE_NAME:yr_game_x64>>")
endif()
# Bound CL fan-out independently of project-level /m. Ninja already schedules
# individual source files. Do not pass compiler options to RC or SDK clients.
if(CMAKE_GENERATOR MATCHES "^Visual Studio" AND CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    set(YR_X64_COMPILE_JOBS "6" CACHE STRING "MSVC processes per engine project (1 disables /MP)")
    if(NOT YR_X64_COMPILE_JOBS MATCHES "^[1-9][0-9]*$" OR YR_X64_COMPILE_JOBS GREATER 64)
        message(FATAL_ERROR "YR_X64_COMPILE_JOBS must be between 1 and 64")
    endif()
    if(YR_X64_COMPILE_JOBS GREATER 1)
        foreach(engine_target IN ITEMS yr_modern_core yr_game_x64)
            target_compile_options(${engine_target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/MP${YR_X64_COMPILE_JOBS}>")
        endforeach()
    endif()
endif()
target_include_directories(yr_game_x64 PRIVATE
    "${legacy_headers}" "${legacy_headers}/vqalib" "${PROJECT_SOURCE_DIR}/src/resources")
target_link_libraries(yr_game_x64 PRIVATE yr_modern_core
    kernel32 user32 gdi32 winmm ole32 oleaut32 uuid comsuppw comctl32
    shell32 advapi32 version ws2_32 wsock32 iphlpapi dxguid dsound imm32
    dwrite)

set(YR_PHOBOS_DIR "" CACHE PATH "Opt in to a joint build with this Phobos checkout")
if(YR_PHOBOS_DIR AND EXISTS "${YR_PHOBOS_DIR}/CMakeLists.txt")
    add_subdirectory("${YR_PHOBOS_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/phobos")
endif()

if(BUILD_TESTING)
    add_executable(yr_ui_tutorial_check ui_tutorial_check.cpp ui_tutorial.cpp ui_tutorial_paint.cpp
        ../display/cpu_frame.cpp)
    target_include_directories(yr_ui_tutorial_check PRIVATE "${PROJECT_SOURCE_DIR}/modern")
    target_compile_definitions(yr_ui_tutorial_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
    target_compile_features(yr_ui_tutorial_check PRIVATE cxx_std_20)
    target_link_libraries(yr_ui_tutorial_check PRIVATE user32 gdi32 comctl32)
    add_test(NAME yr_ui_tutorial COMMAND yr_ui_tutorial_check "${CMAKE_CURRENT_SOURCE_DIR}/examples/UITutorial.ini")
    add_executable(yr_shield_check shield_check.cpp)
    target_compile_features(yr_shield_check PRIVATE cxx_std_20)
    add_test(NAME yr_shield_check COMMAND yr_shield_check)
    add_executable(yr_protocol_tree_check extensions/protocol_tree_check.cpp)
    target_compile_features(yr_protocol_tree_check PRIVATE cxx_std_20)
    add_test(NAME yr_protocol_tree COMMAND yr_protocol_tree_check)
    # Exercise the same shadow, water and localized HDR fixtures with
    # embedded DXBC as well as the standalone source-compiled programs.
    function(yr_add_scene_check name fixture)
        set(check yr_game_${name}_check)
        add_executable(${check} ../display/check/${fixture}_check.cpp
            ../display/dx11_frame_renderer.cpp ../display/dx11_sprite_raster.cpp
            ../display/dx11_voxel_raster.cpp ../spotlight_brighten.cpp)
        yr_use_game_raster(${check})
        target_compile_features(${check} PRIVATE cxx_std_20)
        target_compile_definitions(${check} PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
        target_link_libraries(${check} PRIVATE d3d11 dxgi)
        foreach(driver IN ITEMS warp hardware)
            add_test(NAME yr_game_${name}_${driver} COMMAND ${check} ${driver})
        endforeach()
        set_tests_properties(yr_game_${name}_hardware PROPERTIES SKIP_RETURN_CODE 77)
    endfunction()
    yr_add_scene_check(render_pass dx11_render_pass)
    # d3dcompiler builds only the test provider. All host stages use the game's DXBC.
    target_link_libraries(yr_game_render_pass_check PRIVATE d3dcompiler)
    yr_add_scene_check(raster dx11_water)
    yr_add_scene_check(rgb888 dx11_rgb888_scene)
    yr_add_scene_check(budget render_budget)
    yr_add_scene_check(loading dx11_presenter)
    target_sources(yr_game_loading_check PRIVATE ../display/dx11_presenter.cpp)
    target_link_libraries(yr_game_loading_check PRIVATE user32)
    yr_add_scene_check(cursor dx11_cursor)
    add_executable(yr_game_menu_check ../display/menu-check/dx11_menu_check.cpp
        ../display/dx11_frame_renderer.cpp)
    yr_use_game_raster(yr_game_menu_check)
    target_compile_features(yr_game_menu_check PRIVATE cxx_std_20)
    target_compile_definitions(yr_game_menu_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(yr_game_menu_check PRIVATE d3d11 dxgi user32)
    add_test(NAME yr_game_menu_warp COMMAND yr_game_menu_check warp)
    add_test(NAME yr_game_menu_hardware COMMAND yr_game_menu_check hardware)
    set_tests_properties(yr_game_menu_hardware PROPERTIES SKIP_RETURN_CODE 77)
    if(FFmpeg_ROOT)
        # Synthetic decoder planes and the same embedded video shaders as the game.
        add_executable(yr_game_movie_check ../display/movie-check/movie_layer_check.cpp
            ../display/dx11_frame_renderer.cpp)
        yr_use_game_raster(yr_game_movie_check)
        target_compile_features(yr_game_movie_check PRIVATE cxx_std_20)
        target_compile_definitions(yr_game_movie_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
        target_include_directories(yr_game_movie_check SYSTEM PRIVATE "${bink_ffmpeg_include}")
        target_link_libraries(yr_game_movie_check PRIVATE "${bink_swscale}" "${bink_avutil}" d3d11 dxgi user32)
        if(yr_static_media)
            target_link_libraries(yr_game_movie_check PRIVATE bcrypt)
        endif()
        foreach(driver IN ITEMS warp hardware)
            add_test(NAME yr_game_movie_${driver} COMMAND yr_game_movie_check ${driver})
            set_tests_properties(yr_game_movie_${driver} PROPERTIES SKIP_RETURN_CODE 77)
            if(NOT yr_static_media)
                set_tests_properties(yr_game_movie_${driver} PROPERTIES
                    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${FFmpeg_ROOT}/bin")
            endif()
        endforeach()
    endif()
    add_executable(yr_counter_capacity_check extensions/counter_capacity_check.cpp)
    target_compile_features(yr_counter_capacity_check PRIVATE cxx_std_20)
    add_test(NAME yr_counter_capacity_check COMMAND yr_counter_capacity_check)
    add_executable(yr_platform_route_check extensions/platform_route_check.cpp)
    target_compile_features(yr_platform_route_check PRIVATE cxx_std_20)
    add_test(NAME yr_platform_route_check COMMAND yr_platform_route_check)
    yr_add_scene_check(hdr_bloom dx11_hdr_bloom)

    # Only the test executable compiles the unoptimized SMAA reference.
    add_executable(yr_game_smaa_check ../display/check/dx11_smaa_check.cpp)
    yr_use_game_raster(yr_game_smaa_check)
    target_compile_features(yr_game_smaa_check PRIVATE cxx_std_20)
    target_compile_definitions(yr_game_smaa_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(yr_game_smaa_check PRIVATE d3d11 dxgi d3dcompiler)
    add_test(NAME yr_game_smaa_warp COMMAND yr_game_smaa_check warp)
    add_test(NAME yr_game_smaa_hardware COMMAND yr_game_smaa_check hardware)
    set_tests_properties(yr_game_smaa_hardware PROPERTIES SKIP_RETURN_CODE 77)

    # Replay the voxel fixtures against the linked DXBC as well as the
    # independent source-compiled target in display/voxel-check.
    add_executable(yr_game_voxel_check ../display/voxel-check/dx11_voxel_projection_check.cpp
        ../display/dx11_sprite_raster.cpp ../display/dx11_voxel_raster.cpp ../voxel_raster.cpp)
    yr_use_game_raster(yr_game_voxel_check)
    target_include_directories(yr_game_voxel_check PRIVATE ../display .. "${legacy_headers}")
    target_compile_features(yr_game_voxel_check PRIVATE cxx_std_20)
    target_compile_definitions(yr_game_voxel_check PRIVATE WIN32_LEAN_AND_MEAN NDEBUG
        YR_MODERN_BUILD NO_BLOWFISH_DLL YR_DX11_VOXEL_CHECK)
    target_compile_options(yr_game_voxel_check PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/Zc:strictStrings->)
    target_link_libraries(yr_game_voxel_check PRIVATE d3d11 dxgi)
    add_test(NAME yr_game_voxel_warp COMMAND yr_game_voxel_check warp)
    add_test(NAME yr_game_voxel_hardware COMMAND yr_game_voxel_check hardware)
    set_tests_properties(yr_game_voxel_hardware PROPERTIES SKIP_RETURN_CODE 77)

    add_executable(yr_game_bloom_check ../display/check/dx11_bloom_check.cpp)
    yr_use_game_raster(yr_game_bloom_check)
    target_compile_features(yr_game_bloom_check PRIVATE cxx_std_20)
    target_compile_definitions(yr_game_bloom_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(yr_game_bloom_check PRIVATE d3d11 dxgi)
    add_test(NAME yr_game_bloom_warp COMMAND yr_game_bloom_check warp)
    add_test(NAME yr_game_bloom_hardware COMMAND yr_game_bloom_check hardware)
    set_tests_properties(yr_game_bloom_hardware PROPERTIES SKIP_RETURN_CODE 77)
    if(MSVC)
        add_test(NAME yr_game_imports_check COMMAND ${yr_check_game_imports})
    endif()
    add_test(NAME yr_regression_paths_check
        COMMAND powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass
            -File "${CMAKE_CURRENT_SOURCE_DIR}/check_regression_paths.ps1"
            -OutputDirectory "${CMAKE_CURRENT_BINARY_DIR}/regression paths/$<CONFIG>")
    foreach(key IN ITEMS 1 2)
        add_library(yrpp_b_peer${key} MODULE yrpp_b_peer.cpp)
        target_include_directories(yrpp_b_peer${key} PRIVATE extensions)
        target_compile_definitions(yrpp_b_peer${key} PRIVATE YR_PEER_KEY=${key})
        target_compile_features(yrpp_b_peer${key} PRIVATE cxx_std_20)
    endforeach()
    add_executable(yrpp_b_check yrpp_b_test.cpp extensions/yrpp_b.cpp)
    target_compile_features(yrpp_b_check PRIVATE cxx_std_20)
    target_link_libraries(yrpp_b_check PRIVATE yr_modern_core)
    add_dependencies(yrpp_b_check yrpp_b_peer1 yrpp_b_peer2)
    add_test(NAME yrpp_b_check COMMAND yrpp_b_check
        $<TARGET_FILE:yrpp_b_peer1> $<TARGET_FILE:yrpp_b_peer2>)
    add_library(yrpp_b_native_peer MODULE yrpp_b_native_peer.cpp)
    target_include_directories(yrpp_b_native_peer PRIVATE extensions)
    target_compile_features(yrpp_b_native_peer PRIVATE cxx_std_20)
    # The isolated battle fixture exercises persisted object references.
    # Joint tests use the peer above without opting into reference tracking.
    add_library(yrpp_b_refs_peer MODULE EXCLUDE_FROM_ALL yrpp_b_native_peer.cpp)
    target_include_directories(yrpp_b_refs_peer PRIVATE extensions)
    target_compile_features(yrpp_b_refs_peer PRIVATE cxx_std_20)
    target_compile_definitions(yrpp_b_refs_peer PRIVATE YR_B_PROBE_REFS)
    add_library(yrpp_a_peer MODULE yrpp_a_peer.cpp)
    target_include_directories(yrpp_a_peer PRIVATE extensions)
    target_compile_features(yrpp_a_peer PRIVATE cxx_std_20)
    add_executable(yrpp_sync_check ../network/check/spawn_handshake_check.cpp)
    target_compile_features(yrpp_sync_check PRIVATE cxx_std_20)
    add_test(NAME yrpp_sync_check COMMAND yrpp_sync_check)
    add_executable(yrpp_a_check yrpp_a_test.cpp)
    target_compile_features(yrpp_a_check PRIVATE cxx_std_20)
    add_test(NAME yrpp_a_check COMMAND yrpp_a_check)
    add_executable(yr_map_pack_check map_pack_check.cpp "${PROJECT_SOURCE_DIR}/src/map_pack.cpp")
    target_compile_definitions(yr_map_pack_check PRIVATE YR_MODERN_BUILD)
    target_link_libraries(yr_map_pack_check PRIVATE yr_modern_core)
    target_compile_features(yr_map_pack_check PRIVATE cxx_std_20)
    add_test(NAME yr_map_pack_check COMMAND yr_map_pack_check)
    add_executable(yr_hotkey_check hotkey_check.cpp)
    target_compile_features(yr_hotkey_check PRIVATE cxx_std_20)
    target_compile_definitions(yr_hotkey_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
    add_test(NAME yr_hotkey_check COMMAND yr_hotkey_check)
    foreach(check IN ITEMS view_cull light_grid ground_redraw anim_attachment team_production production_callbacks presentation_policy performance sidebar_scale battlefield_camera)
        add_executable(yr_${check}_check ${check}_check.cpp)
        target_compile_features(yr_${check}_check PRIVATE cxx_std_20)
        add_test(NAME yr_${check}_check COMMAND yr_${check}_check)
    endforeach()
    foreach(check IN ITEMS cpu_pair parallel_bins render_preparation world_frame_lifetime ecs_world approach_walk bank_path bank_tiles zone_graph)
        add_executable(yr_${check}_check ${check}_check.cpp)
        target_compile_features(yr_${check}_check PRIVATE cxx_std_20)
        target_compile_definitions(yr_${check}_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
        add_test(NAME yr_${check}_check COMMAND yr_${check}_check)
        set_tests_properties(yr_${check}_check PROPERTIES TIMEOUT 45)
    endforeach()
    # The ECS world check also compares intentionally reversed chunk completion.
    set_tests_properties(yr_ecs_world_check yr_zone_graph_check PROPERTIES ENVIRONMENT "YR_X64_ECS_WORKERS=3")
    # The simulation budget is read once per process. Run the same deterministic
    # kernels with no helpers as well as the shared-pool configuration.
    foreach(kernel IN ITEMS ecs_world zone_graph)
        add_test(NAME yr_${kernel}_serial_check COMMAND yr_${kernel}_check)
        set_tests_properties(yr_${kernel}_serial_check PROPERTIES TIMEOUT 45 ENVIRONMENT "YR_X64_ECS_WORKERS=0")
    endforeach()
    # Differential tests only. Benchmark modes remain explicit command-line options.
    add_executable(yr_cpu05c_check cpu05c_check.cpp ../../src/fastmath.cpp)
    target_link_libraries(yr_cpu05c_check PRIVATE yr_modern_core)
    add_executable(yr_ai_placement_check ai_placement_check.cpp ../../src/fastmath.cpp)
    target_link_libraries(yr_ai_placement_check PRIVATE yr_modern_core)
    # The fixture includes drv_dsnd.cpp so it can exercise the private decoder.
    add_executable(yr_audio_event_check ../audio_event_check.cpp ../../src/random.cpp)
    foreach(unit IN ITEMS auddev audchanl audattr audlevel audlists audsrc audtimer audmpool audcache audevent)
        target_sources(yr_audio_event_check PRIVATE "../../src/wpaudio/${unit}.cpp")
    endforeach()
    target_include_directories(yr_audio_event_check PRIVATE "${legacy_headers}/vqalib"
        "${PROJECT_SOURCE_DIR}/modern" "${PROJECT_SOURCE_DIR}/src/wpaudio")
    target_link_libraries(yr_audio_event_check PRIVATE dsound winmm)
    foreach(check IN ITEMS yr_cpu05c_check yr_ai_placement_check yr_audio_event_check)
        target_compile_features(${check} PRIVATE cxx_std_20)
        target_include_directories(${check} PRIVATE "${legacy_headers}")
        target_compile_definitions(${check} PRIVATE WIN32 YR_MODERN_BUILD NDEBUG
            _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS)
        target_compile_options(${check} PRIVATE /Gy /Zc:strictStrings-)
        target_link_options(${check} PRIVATE /OPT:REF /INCREMENTAL:NO)
        add_test(NAME ${check} COMMAND ${check})
    endforeach()
    # Invalid benchmark requests must never silently run the default regression.
    add_test(NAME yr_bins_missing_capture COMMAND yr_parallel_bins_check --replay)
    add_test(NAME yr_audio_bad_option COMMAND yr_audio_event_check --benhc)
    set_tests_properties(yr_bins_missing_capture yr_audio_bad_option PROPERTIES WILL_FAIL TRUE)
    target_sources(yr_performance_check PRIVATE frame_cost.cpp)
    add_test(NAME yr_performance_log_check COMMAND yr_performance_check --log)
    add_test(NAME yr_performance_local_check COMMAND yr_performance_check --local)
    add_test(NAME yr_performance_disabled_check COMMAND yr_performance_check --disabled)
    foreach(extension IN ITEMS sample short_table rejected_start short_v2)
        add_library(yr_extension_${extension} MODULE extensions/extension_sample.cpp)
        target_compile_features(yr_extension_${extension} PRIVATE cxx_std_20)
    endforeach()
    target_compile_definitions(yr_extension_short_table PRIVATE YR_EXTENSION_TEST_SHORT_TABLE)
    target_compile_definitions(yr_extension_rejected_start PRIVATE YR_EXTENSION_TEST_REJECT_START)
    target_compile_definitions(yr_extension_short_v2 PRIVATE YR_EXTENSION_TEST_SHORT_V2)
    include("${PROJECT_SOURCE_DIR}/tools/yrpp_sdk_tests/render_probe.cmake")
    yr_render_example("${CMAKE_CURRENT_SOURCE_DIR}/extensions"
        yr_render_example_a yr_render_example_b yr_render_failed_connect)
    target_compile_definitions(yr_render_example_b PRIVATE YR_RENDER_EXAMPLE_KEY=0x52454e4445523032ull)
    target_compile_definitions(yr_render_failed_connect PRIVATE YR_RENDER_TEST_FAIL_CONNECT)
    add_executable(yr_seasonal_frame_check seasonal_frame_check.cpp)
    target_link_libraries(yr_seasonal_frame_check PRIVATE yr_modern_core)
    add_test(NAME yr_seasonal_frame_check COMMAND yr_seasonal_frame_check)
    add_executable(yr_render_host_check extensions/render_host_check.cpp extensions/render_host.cpp)
    target_link_libraries(yr_render_host_check PRIVATE yr_modern_core)
    add_dependencies(yr_render_host_check yr_render_example_a yr_render_example_b yr_render_failed_connect)
    add_test(NAME yr_render_host_check COMMAND yr_render_host_check
        $<TARGET_FILE:yr_render_example_a> $<TARGET_FILE:yr_render_example_b> $<TARGET_FILE:yr_render_failed_connect>)
    add_executable(yr_extension_check extensions/extension_check.cpp)
    target_link_libraries(yr_extension_check PRIVATE yr_modern_core)
    add_dependencies(yr_extension_check yr_extension_sample yr_extension_short_table yr_extension_rejected_start yr_extension_short_v2)
    add_test(NAME yr_extension_check COMMAND yr_extension_check
        $<TARGET_FILE:yr_extension_sample>
        $<TARGET_FILE:yr_extension_short_table>
        $<TARGET_FILE:yr_extension_rejected_start>
        $<TARGET_FILE:yr_extension_short_v2>)

    add_library(yr_extension_not_plugin MODULE extensions/extension_not_plugin.cpp)
    add_library(yr_bootstrap_sample MODULE extensions/bootstrap_sample.cpp)
    add_executable(yr_extension_autoload_check extensions/extension_autoload_check.cpp)
    target_link_libraries(yr_extension_autoload_check PRIVATE yr_modern_core)
    add_dependencies(yr_extension_autoload_check yr_extension_sample yr_extension_short_table yr_extension_not_plugin yr_bootstrap_sample)
    add_test(NAME yr_extension_autoload_check COMMAND yr_extension_autoload_check
        $<TARGET_FILE:yr_extension_sample> $<TARGET_FILE:yr_extension_short_table>
        $<TARGET_FILE:yr_extension_not_plugin> $<TARGET_FILE:yr_bootstrap_sample>)

    foreach(role IN ITEMS primary secondary fail)
        add_library(yr_peer_${role} MODULE extensions/extension_peer.cpp)
        target_compile_features(yr_peer_${role} PRIVATE cxx_std_20)
        target_compile_definitions(yr_peer_${role} PRIVATE YR_PEER_${role})
    endforeach()
    add_executable(yr_extension_services_check extensions/extension_services_check.cpp)
    target_link_libraries(yr_extension_services_check PRIVATE yr_modern_core)
    add_dependencies(yr_extension_services_check yr_peer_primary yr_peer_secondary yr_peer_fail)
    add_test(NAME yr_extension_services_check COMMAND yr_extension_services_check
        $<TARGET_FILE:yr_peer_primary> $<TARGET_FILE:yr_peer_secondary> $<TARGET_FILE:yr_peer_fail>)
    set_tests_properties(yr_extension_check PROPERTIES ENVIRONMENT "YR_X64_EXTENSIONS=")

    add_executable(yr_blowfish_check blowfish_check.cpp
        "${PROJECT_SOURCE_DIR}/src/blowfish.cpp"
        "${PROJECT_SOURCE_DIR}/src/blowpipe.cpp"
        "${PROJECT_SOURCE_DIR}/src/blwstraw.cpp")
    target_compile_definitions(yr_blowfish_check PRIVATE WIN32 YR_MODERN_BUILD)
    target_compile_options(yr_blowfish_check PRIVATE /Zc:strictStrings-)
    target_include_directories(yr_blowfish_check PRIVATE "${legacy_headers}")
    target_link_libraries(yr_blowfish_check PRIVATE yr_modern_core)
    add_test(NAME yr_blowfish_check COMMAND yr_blowfish_check)

    add_executable(yr_palette_scale_check ../palette_scale_check.cpp)
    target_link_libraries(yr_palette_scale_check PRIVATE yr_modern_core)
    add_test(NAME yr_palette_scale_check COMMAND yr_palette_scale_check)
    add_executable(yr_ime_check ime_check.cpp)
    target_compile_features(yr_ime_check PRIVATE cxx_std_20)
    target_compile_definitions(yr_ime_check PRIVATE WIN32 YR_MODERN_BUILD)
    target_link_libraries(yr_ime_check PRIVATE yr_modern_core)
    add_test(NAME yr_ime_check COMMAND yr_ime_check)

    add_executable(yr_frame_trace_check frame_trace_check.cpp "${PROJECT_SOURCE_DIR}/src/random.cpp")
    target_compile_features(yr_frame_trace_check PRIVATE cxx_std_20)
    target_compile_definitions(yr_frame_trace_check PRIVATE WIN32 YR_MODERN_BUILD)
    target_include_directories(yr_frame_trace_check PRIVATE "${legacy_headers}")
    target_link_libraries(yr_frame_trace_check PRIVATE yr_modern_core)
    add_test(NAME yr_frame_trace_check COMMAND yr_frame_trace_check)

    add_executable(yr_pkey_check pkey_check.cpp
        "${PROJECT_SOURCE_DIR}/src/pk.cpp" "${PROJECT_SOURCE_DIR}/src/mpmath.cpp")
    target_compile_features(yr_pkey_check PRIVATE cxx_std_20)
    target_compile_definitions(yr_pkey_check PRIVATE WIN32 YR_MODERN_BUILD NDEBUG)
    target_include_directories(yr_pkey_check PRIVATE "${legacy_headers}")
    target_link_libraries(yr_pkey_check PRIVATE yr_modern_core)
    add_test(NAME yr_pkey_check COMMAND yr_pkey_check)
    set_tests_properties(yr_pkey_check PROPERTIES TIMEOUT 90)

    if(FFmpeg_ROOT)
        add_executable(yr_ogg_stream_check ../audio/ogg_stream_check.cpp)
        target_compile_features(yr_ogg_stream_check PRIVATE cxx_std_20)
        target_compile_definitions(yr_ogg_stream_check PRIVATE WIN32 YR_MODERN_BUILD NDEBUG)
        target_include_directories(yr_ogg_stream_check PRIVATE "${legacy_headers}")
        target_link_libraries(yr_ogg_stream_check PRIVATE yr_modern_core)
        yr_delay_media(yr_ogg_stream_check avutil avcodec avformat swresample)
        add_test(NAME yr_ogg_stream_check COMMAND yr_ogg_stream_check
            "${CMAKE_CURRENT_SOURCE_DIR}/../audio/ogg_stream_fixture.ogg")
        if(NOT yr_static_media)
            set_tests_properties(yr_ogg_stream_check PROPERTIES
                ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${FFmpeg_ROOT}/bin")
        endif()
    endif()
endif()

option(YR_ENABLE_GLB "Include GLB models in the x64 game" ON)
if(YR_ENABLE_GLB)
    foreach(unit objtype unit unittype techno aircraft bullet building builtype vanim vanimtype)
        set_property(SOURCE "${PROJECT_SOURCE_DIR}/src/${unit}.cpp" APPEND PROPERTY COMPILE_DEFINITIONS YR_UNIT_GLB)
    endforeach()
    set_property(SOURCE "../display/dx11_presenter.cpp" APPEND PROPERTY COMPILE_DEFINITIONS
        "$<$<STREQUAL:$<TARGET_PROPERTY:NAME>,yr_game_x64>:YR_UNIT_GLB>")
    add_subdirectory(glb)
else()
    # The native protocol tree uses the same bounded PNG decoder without
    # requiring the optional 3D renderer.
    target_sources(yr_game_x64 PRIVATE glb/texture.cpp)
    target_link_libraries(yr_game_x64 PRIVATE windowscodecs ole32)
endif()
