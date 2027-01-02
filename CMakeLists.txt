cmake_minimum_required(VERSION 3.24)
project(yr_modern LANGUAGES CXX)

if(NOT MSVC OR NOT WIN32)
    message(FATAL_ERROR "This port currently targets Windows with MSVC.")
endif()

set(TIBSUN_CODE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/reference/tibsun/code" CACHE PATH
    "Path to the OpenTS TibSun code directory used by ra2-decomp")
if(NOT EXISTS "${TIBSUN_CODE_DIR}/always.h")
    message(FATAL_ERROR "Set TIBSUN_CODE_DIR to the pinned TibSun checkout's code directory.")
endif()

# Copy as one include tree, matching tools/check.py's quote-include precedence.
# Strip the VC6-only override shim from the generated header for modern C++.
set(legacy_headers "${CMAKE_CURRENT_BINARY_DIR}/legacy-headers")
file(GLOB_RECURSE inherited_headers CONFIGURE_DEPENDS RELATIVE "${TIBSUN_CODE_DIR}"
    "${TIBSUN_CODE_DIR}/*.h" "${TIBSUN_CODE_DIR}/*.hpp"
    "${TIBSUN_CODE_DIR}/*.hh" "${TIBSUN_CODE_DIR}/*.inl")
set(game_header_dir "${CMAKE_CURRENT_SOURCE_DIR}/include")
file(GLOB_RECURSE game_headers CONFIGURE_DEPENDS RELATIVE "${game_header_dir}"
    "${game_header_dir}/*.h" "${game_header_dir}/*.hpp"
    "${game_header_dir}/*.hh" "${game_header_dir}/*.inl")
set(headers ${inherited_headers} ${game_headers})
list(REMOVE_DUPLICATES headers)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    # Use the CRT's assert.h. The legacy shim requires the absent dbgprint.cpp
    # handler and passes string literals to mutable char* parameters.
    list(REMOVE_ITEM headers "assert.h")
    # These _DEBUG blocks require the old map editor, dbgprint.cpp or
    # monochrome console methods. The game defines Map as MouseClass in all
    # configurations. Keep _DEBUG itself for the CRT, STL and assertions.
    set(legacy_debug_headers _map.h dbgprint.h vqalib/vqadebug.h
        connmgr.h nullmgr.h abstract.h aircraft.h building.h foot.h house.h
        infantry.h mission.h object.h radio.h team.h techno.h terrain.h)
    if(EXISTS "${legacy_headers}/assert.h" AND EXISTS "${TIBSUN_CODE_DIR}/assert.h")
        # Upgrade trees configured before generated headers were tracked.
        file(SHA256 "${legacy_headers}/assert.h" old_assert)
        file(SHA256 "${TIBSUN_CODE_DIR}/assert.h" legacy_assert)
        if(old_assert STREQUAL legacy_assert)
            file(REMOVE "${legacy_headers}/assert.h")
        endif()
    endif()
endif()
# A reference checkout can change without cleaning the build directory.
# Compare only our previous outputs, never glob/delete other files in the tree.
set(header_manifest "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/legacy-headers.txt")
if(EXISTS "${header_manifest}")
    file(STRINGS "${header_manifest}" stale_headers ENCODING UTF-8)
    list(REMOVE_ITEM stale_headers ${headers})
    foreach(header IN LISTS stale_headers)
        if(IS_ABSOLUTE "${header}" OR header MATCHES "(^|/)\\.\\.(/|$)|[:\\\\]" OR
                NOT header MATCHES "[.](h|hh|hpp|inl)$")
            message(FATAL_ERROR "Invalid generated header path in ${header_manifest}: ${header}")
        endif()
        file(REMOVE "${legacy_headers}/${header}")
    endforeach()
endif()
foreach(header IN LISTS headers)
    if(EXISTS "${game_header_dir}/${header}")
        set(source "${game_header_dir}/${header}")
    else()
        set(source "${TIBSUN_CODE_DIR}/${header}")
    endif()
    if(header STREQUAL "always.h")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
        file(READ "${source}" always_header)
        string(REPLACE "#define override" "// Native C++ override" always_header "${always_header}")
        if(CMAKE_SIZEOF_VOID_P EQUAL 8)
            # The legacy Debug allocation declaration predates 64-bit size_t.
            string(REPLACE "operator new(unsigned int size)" "operator new(size_t size)"
                always_header "${always_header}")
        endif()
        file(CONFIGURE OUTPUT "${legacy_headers}/always.h" CONTENT "${always_header}" @ONLY)
    elseif(CMAKE_SIZEOF_VOID_P EQUAL 8 AND header IN_LIST legacy_debug_headers)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
        file(READ "${source}" native_header)
        string(REPLACE "#ifdef _DEBUG" "#if defined(_DEBUG) && !defined(_WIN64)"
            native_header "${native_header}")
        file(CONFIGURE OUTPUT "${legacy_headers}/${header}" CONTENT "${native_header}" @ONLY)
    elseif(header STREQUAL "crc.h" AND CMAKE_SIZEOF_VOID_P EQUAL 8)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
        file(READ "${source}" crc_header)
        string(REPLACE "void Add_Padding(void) {" "void Add_Padding(void) {
            if (Index >= sizeof(int)) return;" crc_header "${crc_header}")
        file(CONFIGURE OUTPUT "${legacy_headers}/crc.h" CONTENT "${crc_header}" @ONLY)
    elseif(header STREQUAL "stringid.h" AND CMAKE_SIZEOF_VOID_P EQUAL 8)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
        file(READ "${source}" stringid_header)
        string(REPLACE "if (that.StringBuffer != StringBuffer)" "if (this != &that)" stringid_header "${stringid_header}")
        file(CONFIGURE OUTPUT "${legacy_headers}/stringid.h" CONTENT "${stringid_header}" @ONLY)
    elseif(header STREQUAL "int.h" AND CMAKE_SIZEOF_VOID_P EQUAL 8)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
        file(READ "${source}" integer_header)
        # The old non-template friend shadows the function template below it,
        # leaving PKey::Generate with an undefined non-template overload.
        set(old_friend "friend Int<PRECISION> Generate_Prime(Straw & rng, int pbits, Int<PRECISION> const * = 0);")
        string(FIND "${integer_header}" "${old_friend}" position)
        if(position EQUAL -1)
            message(FATAL_ERROR "Could not adapt Generate_Prime in the pinned int.h.")
        endif()
        string(REPLACE "${old_friend}"
            "template<class T> friend T Generate_Prime(Straw & rng, int pbits, T const *);"
            integer_header "${integer_header}")
        file(CONFIGURE OUTPUT "${legacy_headers}/${header}" CONTENT "${integer_header}" @ONLY)
    elseif(header STREQUAL "wolapi/wolapi.h" AND CMAKE_SIZEOF_VOID_P EQUAL 8)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
        file(READ "${source}" wol_header)
        # Protocol timestamps have a fixed width independent of CRT time_t.
        string(REPLACE "time_t" "WOLTime32" wol_header "${wol_header}")
        string(REPLACE "typedef long WOLTime32;" "typedef int32_t WOLTime32;" wol_header "${wol_header}")
        string(PREPEND wol_header "#include <stdint.h>\n")
        file(CONFIGURE OUTPUT "${legacy_headers}/${header}" CONTENT "${wol_header}" @ONLY)
    elseif(header STREQUAL "vqalib/vqaplay.h")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
        file(READ "${source}" vqaplay_header)
        foreach(callback IN ITEMS MemoryHandler EventHandler)
            set(declaration "VQA_H_FUNC[ \t]+${callback};[ \t\r]*\n")
            string(REGEX MATCH "${declaration}" matched "${vqaplay_header}")
            if(NOT matched)
                message(FATAL_ERROR "Could not adapt ${callback} in the pinned vqaplay.h.")
            endif()
            # Keep the legacy layout and widen only callbacks that return addresses.
            string(REGEX REPLACE "${declaration}" "#ifdef YR_MODERN_BUILD
    intptr_t (__cdecl *${callback})(VQAHandle *vqa, long action, void *buffer, long nbytes);
#else
    VQA_H_FUNC ${callback};
#endif
" vqaplay_header "${vqaplay_header}")
        endforeach()
        string(PREPEND vqaplay_header "#ifdef YR_MODERN_BUILD\n#include <stdint.h>\n#endif\n")
        file(CONFIGURE OUTPUT "${legacy_headers}/${header}" CONTENT "${vqaplay_header}" @ONLY)
    elseif(header STREQUAL "vqalib/vqaplayp.h")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
        file(READ "${source}" vqaplayp_header)
        set(declaration "long[ \t]+PtrOffset;[ \t\r]*\n")
        string(REGEX MATCH "${declaration}" matched "${vqaplayp_header}")
        if(NOT matched)
            message(FATAL_ERROR "Could not add the vector chunk length to the pinned vqaplayp.h.")
        endif()
        string(REGEX REPLACE "${declaration}" "long PtrOffset;
#ifdef YR_MODERN_BUILD
    long PointerSize;
#endif
" vqaplayp_header "${vqaplayp_header}")
        string(REPLACE "} VQAHandleP" "#ifdef YR_MODERN_BUILD
    unsigned char HicolorTableRowStep;
#endif
} VQAHandleP" vqaplayp_header "${vqaplayp_header}")
        file(CONFIGURE OUTPUT "${legacy_headers}/${header}" CONTENT "${vqaplayp_header}" @ONLY)
    else()
        configure_file("${source}" "${legacy_headers}/${header}" COPYONLY)
    endif()
endforeach()
list(JOIN headers "\n" header_list)
file(CONFIGURE OUTPUT "${header_manifest}" CONTENT "${header_list}\n" @ONLY)

add_library(yr_modern_core STATIC
    modern/iso_extra_blit.cpp
    modern/iso_tile_file.cpp
    modern/lcw_codec.cpp
    modern/vqa_buffer_callbacks.cpp
    modern/vqa_full_frame.cpp
    modern/vqa_lcw.cpp
    modern/vqa_loop_cache.cpp
    modern/vqa_sos_codec.cpp
    modern/vqa_zap_codec.cpp
    src/_alpha.cpp
    src/abuffer.cpp
    src/alphalighting.cpp
    src/blit.cpp
    src/buff.cpp
    src/crc.cpp
    src/lcwpipe.cpp
    src/lcwstraw.cpp
    src/pipe.cpp
    src/straw.cpp
    src/unvqtblc.cpp
    src/vqalib/dstream.cpp
    src/vqalib/unvq.cpp
    src/xsurface.cpp
    src/zbuffer.cpp
)
target_compile_features(yr_modern_core PUBLIC cxx_std_20)
target_compile_definitions(yr_modern_core PRIVATE
    WIN32 YR_MODERN_BUILD _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS)
target_include_directories(yr_modern_core PUBLIC modern PRIVATE "${legacy_headers}" "${legacy_headers}/vqalib")

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(yr_default_media "")
    if(EXISTS "${PROJECT_SOURCE_DIR}/reference/ffmpeg-static/yr-static.txt")
        set(yr_default_media "${PROJECT_SOURCE_DIR}/reference/ffmpeg-static")
    endif()
    set(FFmpeg_ROOT "${yr_default_media}" CACHE PATH "AMD64 FFmpeg SDK for Bink and Ogg (empty disables media)")
    set(yr_static_media OFF)
    if(FFmpeg_ROOT)
        find_path(bink_ffmpeg_include NAMES libavformat/avformat.h
            PATHS "${FFmpeg_ROOT}/include" NO_DEFAULT_PATH NO_CACHE REQUIRED)
        # A .lib may be an import library or a static archive. Only opt in
        # for the self-contained SDK produced by build-ffmpeg-static.ps1.
        if(EXISTS "${FFmpeg_ROOT}/yr-static.txt")
            set(yr_static_media ON)
            message(STATUS "Bink and Ogg: static FFmpeg (no runtime DLLs)")
            target_compile_definitions(yr_modern_core PRIVATE YR_FFMPEG_STATIC)
            target_link_libraries(yr_modern_core PRIVATE ole32 user32 bcrypt)
        endif()
        # The pinned SDK's GNU import archives link successfully but MSVC
        # ignores /DELAYLOAD for them. Use lib.exe's short import records
        # when the shared SDK supplies export definitions. Never edit the SDK.
        set(media_import_dir "${CMAKE_CURRENT_BINARY_DIR}/ffmpeg-msvc")
        file(MAKE_DIRECTORY "${media_import_dir}")
        foreach(component IN ITEMS avformat avcodec avutil swresample swscale)
            if(yr_static_media)
                find_file(bink_${component} NAMES "${component}.lib"
                    PATHS "${FFmpeg_ROOT}/lib" NO_DEFAULT_PATH NO_CACHE REQUIRED)
                continue()
            endif()
            if(component STREQUAL "avutil")
                set(version_header version.h)
            else()
                set(version_header version_major.h)
            endif()
            string(TOUPPER "${component}" upper)
            file(STRINGS "${bink_ffmpeg_include}/lib${component}/${version_header}" version
                REGEX "^#define LIB${upper}_VERSION_MAJOR[ \t]+[0-9]+")
            if(NOT version MATCHES "_MAJOR[ \t]+([0-9]+)")
                message(FATAL_ERROR "Missing shared library version for ${component}")
            endif()
            set(stem "${component}-${CMAKE_MATCH_1}")
            set(media_${component} "${stem}.dll")
            set(definition "${FFmpeg_ROOT}/lib/${stem}.def")
            if(EXISTS "${definition}")
                set(archive "${media_import_dir}/${stem}.lib")
                configure_file("${definition}" "${media_import_dir}/${stem}.def" COPYONLY)
                if(NOT EXISTS "${archive}" OR "${media_import_dir}/${stem}.def" IS_NEWER_THAN "${archive}")
                    execute_process(COMMAND "${CMAKE_AR}" /nologo /machine:x64 "/name:${stem}.dll"
                        "/def:${media_import_dir}/${stem}.def" "/out:${archive}"
                        COMMAND_ERROR_IS_FATAL ANY OUTPUT_QUIET)
                endif()
                set(bink_${component} "${archive}")
            else()
                find_library(bink_${component} NAMES ${component}
                    PATHS "${FFmpeg_ROOT}/lib" NO_DEFAULT_PATH NO_CACHE REQUIRED)
            endif()
        endforeach()
        function(yr_delay_media target)
            if(yr_static_media)
                # The Bink fixture also compiles client.cpp directly.
                target_compile_definitions(${target} PRIVATE YR_FFMPEG_STATIC)
                return()
            endif()
            foreach(component IN LISTS ARGN)
                target_link_options(${target} PRIVATE "/DELAYLOAD:${media_${component}}")
            endforeach()
        endfunction()
        target_sources(yr_modern_core PRIVATE modern/bink/audio.cpp modern/bink/client.cpp modern/audio/ogg_stream.cpp)
        target_include_directories(yr_modern_core SYSTEM PRIVATE "${bink_ffmpeg_include}")
        target_link_libraries(yr_modern_core PRIVATE xaudio2
            "${bink_avformat}" "${bink_avcodec}" "${bink_avutil}" "${bink_swresample}" "${bink_swscale}")
    else()
        message(STATUS "Native Bink disabled. Set FFmpeg_ROOT to enable it.")
        target_sources(yr_modern_core PRIVATE modern/bink/unavailable.cpp)
    endif()

    target_sources(yr_modern_core PRIVATE
        modern/cpu_clock.cpp
        modern/fpu_control.asm
        modern/network/protocol.cpp
        modern/cpu_probe.cpp
        modern/exception_report.cpp
        modern/exception_dialog.cpp
        modern/game_exit.cpp
        modern/mouse_worker.cpp
        modern/palette_scale.cpp
        modern/palette_tint.cpp
        modern/palette_bank.cpp
        modern/shroud_blit.cpp
        modern/spotlight_brighten.cpp
        modern/voxel_raster.cpp
        src/bfiofile2.cpp
        src/movies.cpp
        src/msanim.cpp)
    target_link_libraries(yr_modern_core PRIVATE ole32 user32 shell32)
    # Keep the new Chinese report independent of the compiler's active code page.
    set_source_files_properties(modern/exception_report.cpp modern/exception_dialog.cpp modern/exception_report_check.cpp
        PROPERTIES COMPILE_OPTIONS "/utf-8")
endif()

include(CTest)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    add_subdirectory(modern/simd)
endif()
include(modern/fastmath_tables.cmake)
add_subdirectory(modern/game)
if(TARGET yr_game_x64)
    set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT yr_game_x64)
endif()
add_subdirectory(modern/persistence)
if(BUILD_TESTING)
    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
        # One VS graph per batch. These explicit targets only build local
        # fixtures and never opt either neighbouring extension into the build.
        add_custom_target(yrpp_dev_a)
        add_dependencies(yrpp_dev_a yr_game_x64 yrpp_a_check yrpp_a_peer)
        add_custom_target(yrpp_dev_b)
        add_dependencies(yrpp_dev_b yr_game_x64 yrpp_b_check yrpp_b_native_peer yrpp_b_refs_peer)
        add_custom_target(yrpp_dev_joint)
        add_dependencies(yrpp_dev_joint yrpp_dev_a yrpp_b_native_peer yrpp_b_refs_peer
            yrpp_sync_check yr_swizzle_check yr_team_production_check yr_save_file_check)

        add_subdirectory(modern/display/voxel-check)
        add_executable(yrpp_sdk_check modern/game/yrpp_sdk_test.cpp)
        target_compile_features(yrpp_sdk_check PRIVATE cxx_std_20)
        target_include_directories(yrpp_sdk_check PRIVATE modern/game/extensions)
        add_test(NAME yrpp_sdk_check COMMAND yrpp_sdk_check)
        add_executable(yrpp_catalog_check modern/game/yrpp_catalog_check.cpp)
        target_compile_features(yrpp_catalog_check PRIVATE cxx_std_20)
        target_include_directories(yrpp_catalog_check PRIVATE modern/game/extensions)
        target_compile_options(yrpp_catalog_check PRIVATE $<$<COMPILE_LANG_AND_ID:CXX,MSVC>:/bigobj>)
        add_test(NAME yrpp_catalog_check COMMAND yrpp_catalog_check)

        if(FFmpeg_ROOT)
            # Run manually with a local BIK or an archive and byte offset.
            add_executable(yr_bink_decode_check EXCLUDE_FROM_ALL modern/bink/decode_check.cpp src/ramfile.cpp)
            target_compile_definitions(yr_bink_decode_check PRIVATE WIN32 YR_MODERN_BUILD _CRT_SECURE_NO_WARNINGS)
            target_include_directories(yr_bink_decode_check PRIVATE "${legacy_headers}" "${legacy_headers}/vqalib")
            target_include_directories(yr_bink_decode_check SYSTEM PRIVATE "${bink_ffmpeg_include}")
            target_link_libraries(yr_bink_decode_check PRIVATE yr_modern_core)
            yr_delay_media(yr_bink_decode_check avutil avcodec avformat swscale)
        endif()

        add_executable(yr_fpu_control_check modern/fpu_control_check.cpp modern/fpu_control_access.asm)
        target_link_libraries(yr_fpu_control_check PRIVATE yr_modern_core)
        add_test(NAME yr_fpu_control_check COMMAND yr_fpu_control_check)

        add_executable(yr_cpu_clock_check modern/cpu_clock_check.cpp)
        target_link_libraries(yr_cpu_clock_check PRIVATE yr_modern_core)
        target_include_directories(yr_cpu_clock_check PRIVATE "${legacy_headers}")
        add_test(NAME yr_cpu_clock_check COMMAND yr_cpu_clock_check)

        add_executable(yr_cpu_probe_check modern/cpu_probe_check.cpp)
        target_link_libraries(yr_cpu_probe_check PRIVATE yr_modern_core)
        target_include_directories(yr_cpu_probe_check PRIVATE "${legacy_headers}")
        add_test(NAME yr_cpu_probe_check COMMAND yr_cpu_probe_check)

        add_executable(yr_exception_report_check modern/exception_report_check.cpp)
        target_link_libraries(yr_exception_report_check PRIVATE yr_modern_core)
        if(YR_CRASH_INDEX)
            target_compile_options(yr_exception_report_check PRIVATE "$<$<CONFIG:Release>:/Z7>")
            target_compile_definitions(yr_exception_report_check PRIVATE "$<$<CONFIG:Release,RelWithDebInfo>:YR_CHECK_CRASH_INDEX>")
            target_link_options(yr_exception_report_check PRIVATE
                "$<$<CONFIG:Release,RelWithDebInfo>:/DEBUG:FULL;/INCREMENTAL:NO;/PDBALTPATH:$<TARGET_PDB_FILE_NAME:yr_exception_report_check>>")
            add_custom_command(TARGET yr_exception_report_check POST_BUILD
                COMMAND "$<TARGET_FILE:yr_build_crash_index>" "${yr_dia}" "$<TARGET_FILE:yr_exception_report_check>"
                    "$<TARGET_PDB_FILE:yr_exception_report_check>" "$<CONFIG>" VERBATIM)
        endif()
        add_test(NAME yr_exception_report_check COMMAND yr_exception_report_check)

        add_executable(yr_game_exit_check modern/game_exit_check.cpp)
        target_link_libraries(yr_game_exit_check PRIVATE yr_modern_core)
        add_test(NAME yr_game_exit_check COMMAND yr_game_exit_check)

        add_executable(yr_spawn_process_check modern/game/spawn_process_check.cpp)
        target_link_libraries(yr_spawn_process_check PRIVATE yr_modern_core)
        add_test(NAME yr_spawn_process_check COMMAND yr_spawn_process_check)

        add_executable(yr_pixel_color_check modern/display/check/pixel_color_check.cpp)
        target_compile_features(yr_pixel_color_check PRIVATE cxx_std_20)
        target_link_libraries(yr_pixel_color_check PRIVATE d3d11 d3dcompiler)
        add_test(NAME yr_pixel_color_check COMMAND yr_pixel_color_check)

        add_executable(yr_rgb888_layout_check modern/display/check/rgb888_layout_check.cpp
            modern/display/check/rgb888_layout_probe.cpp modern/display/dx11_voxel_raster.cpp)
        target_compile_definitions(yr_rgb888_layout_check PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
        target_link_libraries(yr_rgb888_layout_check PRIVATE yr_modern_core d3d11 d3dcompiler dxgi)
        target_include_directories(yr_rgb888_layout_check PRIVATE "${legacy_headers}")
        add_test(NAME yr_rgb888_layout_check COMMAND yr_rgb888_layout_check)
        add_test(NAME yr_rgb888_layout_pair_only COMMAND yr_rgb888_layout_check --pair-only)

        add_executable(yr_rgb888_shadow_check modern/display/check/rgb888_shadow_check.cpp)
        target_compile_features(yr_rgb888_shadow_check PRIVATE cxx_std_20)
        target_link_libraries(yr_rgb888_shadow_check PRIVATE d3d11 d3dcompiler dxgi)
        add_test(NAME yr_rgb888_shadow_check COMMAND yr_rgb888_shadow_check)

        add_executable(yr_palette_tint_check modern/palette_tint_check.cpp)
        target_link_libraries(yr_palette_tint_check PRIVATE yr_modern_core)
        target_include_directories(yr_palette_tint_check PRIVATE "${legacy_headers}")
        add_test(NAME yr_palette_tint_check COMMAND yr_palette_tint_check)

        add_executable(yr_shroud_blit_check modern/shroud_blit_check.cpp)
        target_link_libraries(yr_shroud_blit_check PRIVATE yr_modern_core)
        target_compile_definitions(yr_shroud_blit_check PRIVATE YR_MODERN_BUILD)
        target_include_directories(yr_shroud_blit_check PRIVATE "${legacy_headers}")
        add_test(NAME yr_shroud_blit_check COMMAND yr_shroud_blit_check)

        add_executable(yr_spotlight_brighten_check modern/spotlight_brighten_check.cpp)
        target_link_libraries(yr_spotlight_brighten_check PRIVATE yr_modern_core)
        add_test(NAME yr_spotlight_brighten_check COMMAND yr_spotlight_brighten_check)

        add_executable(yr_voxel_raster_check modern/voxel_raster_check.cpp)
        target_link_libraries(yr_voxel_raster_check PRIVATE yr_modern_core)
        target_include_directories(yr_voxel_raster_check PRIVATE "${legacy_headers}")
        add_test(NAME yr_voxel_raster_check COMMAND yr_voxel_raster_check)

        add_executable(yr_software_blit_check modern/software_blit_check.cpp)
        target_link_libraries(yr_software_blit_check PRIVATE yr_modern_core)
        target_compile_definitions(yr_software_blit_check PRIVATE YR_MODERN_BUILD)
        target_include_directories(yr_software_blit_check PRIVATE "${legacy_headers}")
        add_test(NAME yr_software_blit_check COMMAND yr_software_blit_check)

        foreach(check IN ITEMS window_data dialog_data window_lifecycle)
            add_executable(yr_${check}_check modern/${check}_check.cpp)
            target_link_libraries(yr_${check}_check PRIVATE yr_modern_core user32)
            add_test(NAME yr_${check}_check COMMAND yr_${check}_check)
        endforeach()
        target_sources(yr_window_data_check PRIVATE modern/game/window_pixels.manifest)
    endif()

    add_executable(yr_modern_check modern/core_check.cpp)
    target_link_libraries(yr_modern_check PRIVATE yr_modern_core)
    target_compile_definitions(yr_modern_check PRIVATE YR_MODERN_BUILD)
    target_include_directories(yr_modern_check PRIVATE "${legacy_headers}")
    add_test(NAME yr_modern_check COMMAND yr_modern_check)

    add_executable(yr_raster_check modern/raster_check.cpp)
    target_link_libraries(yr_raster_check PRIVATE yr_modern_core)
    target_compile_definitions(yr_raster_check PRIVATE YR_MODERN_BUILD)
    target_include_directories(yr_raster_check PRIVATE "${legacy_headers}")
    add_test(NAME yr_raster_check COMMAND yr_raster_check)

    add_executable(yr_vqa_audio_check modern/vqa_audio_check.cpp src/vqalib/audio.cpp)
    target_compile_features(yr_vqa_audio_check PRIVATE cxx_std_20)
    target_compile_definitions(yr_vqa_audio_check PRIVATE WIN32 YR_MODERN_BUILD)
    target_include_directories(yr_vqa_audio_check PRIVATE modern "${legacy_headers}" "${legacy_headers}/vqalib")
    target_link_libraries(yr_vqa_audio_check PRIVATE yr_modern_core winmm)
    add_test(NAME yr_vqa_audio_check COMMAND yr_vqa_audio_check)

    add_executable(yr_vqa_video_check modern/vqa_video_check.cpp)
    target_compile_definitions(yr_vqa_video_check PRIVATE YR_MODERN_BUILD)
    target_include_directories(yr_vqa_video_check PRIVATE "${legacy_headers}")
    target_link_libraries(yr_vqa_video_check PRIVATE yr_modern_core)
    add_test(NAME yr_vqa_video_check COMMAND yr_vqa_video_check)

    add_executable(yr_vqa_stream_check modern/vqa_stream_check.cpp)
    target_compile_definitions(yr_vqa_stream_check PRIVATE YR_MODERN_BUILD)
    target_include_directories(yr_vqa_stream_check PRIVATE "${legacy_headers}")
    target_link_libraries(yr_vqa_stream_check PRIVATE yr_modern_core)
    add_test(NAME yr_vqa_stream_check COMMAND yr_vqa_stream_check)
endif()
