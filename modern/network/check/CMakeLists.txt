# SPDX-License-Identifier: GPL-3.0-or-later
# Standalone, asset-free transport regression fixture, from x64 Developer PowerShell:
# cmake -S modern/network/check -B build/lan-check -A x64 -DTIBSUN_CODE_DIR=<pinned-code>
# cmake --build build/lan-check --config Release --parallel 2 -- /p:TrackFileAccess=false
# ctest --test-dir build/lan-check -C Release --output-on-failure
# For Ninja, use -DCMAKE_BUILD_TYPE=Release -DCMAKE_TRY_COMPILE_CONFIGURATION=Release.
# The shell adapters do not exercise the actual lobby UI or a two-player game.
cmake_minimum_required(VERSION 3.24)
project(yr_lan_check LANGUAGES CXX)
if(NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "This fixture requires MSVC x64.")
endif()
get_filename_component(repo "${CMAKE_CURRENT_SOURCE_DIR}/../../.." ABSOLUTE)
set(TIBSUN_CODE_DIR "${repo}/reference/tibsun/code" CACHE PATH "Pinned TibSun code directory")
if(NOT EXISTS "${TIBSUN_CODE_DIR}/always.h")
    message(FATAL_ERROR "Set TIBSUN_CODE_DIR to the pinned TibSun code directory.")
endif()
set(headers "${CMAKE_CURRENT_BINARY_DIR}/legacy-headers")
file(GLOB_RECURSE header_dependencies CONFIGURE_DEPENDS
    "${TIBSUN_CODE_DIR}/*.h" "${TIBSUN_CODE_DIR}/*.hh" "${TIBSUN_CODE_DIR}/*.hpp" "${TIBSUN_CODE_DIR}/*.inl"
    "${repo}/include/*.h" "${repo}/include/*.hh" "${repo}/include/*.hpp" "${repo}/include/*.inl")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${header_dependencies})
file(COPY "${TIBSUN_CODE_DIR}/" DESTINATION "${headers}" FILES_MATCHING PATTERN "*.h" PATTERN "*.hh" PATTERN "*.hpp" PATTERN "*.inl")
file(COPY "${repo}/include/" DESTINATION "${headers}")
file(READ "${headers}/always.h" always)
string(REPLACE "#define override" "// Native override" always "${always}")
file(WRITE "${headers}/always.h" "${always}")
# The address TU also contains the audio/message runtime. Compile its unchanged
# address-method suffix without linking unrelated audio and UI entry points.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${repo}/src/ipxaddr.cpp")
file(READ "${repo}/src/ipxaddr.cpp" address_source)
string(FIND "${address_source}" "IPXAddressClass::IPXAddressClass(void)" address_start)
if(address_start EQUAL -1)
    message(FATAL_ERROR "IPX address implementation boundary changed.")
endif()
string(SUBSTRING "${address_source}" ${address_start} -1 address_methods)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/addresses.cpp" "#include \"always.h\"\n#include \"ipxaddr.h\"\n#include <cstdio>\n#include <cstring>\nint IPXProtocol = 1;\n${address_methods}")
add_executable(yr_lan_check lan_check.cpp ../udp_interfaces.cpp
    "${repo}/src/wsproto.cpp" "${repo}/src/wspudp.cpp"
    "${repo}/src/connect.cpp" "${repo}/src/combuf.cpp"
    "${repo}/src/ipxconn.cpp" "${repo}/src/ipxgconn.cpp"
    "${CMAKE_CURRENT_BINARY_DIR}/addresses.cpp" "${repo}/src/random.cpp"
    "${repo}/modern/network/protocol.cpp")
target_compile_features(yr_lan_check PRIVATE cxx_std_20)
target_compile_definitions(yr_lan_check PRIVATE WIN32 YR_MODERN_BUILD NDEBUG _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS)
target_compile_options(yr_lan_check PRIVATE /Gy /Zc:inline /Zc:strictStrings-)
target_link_options(yr_lan_check PRIVATE /OPT:REF)
target_include_directories(yr_lan_check PRIVATE shell "${headers}" "${headers}/vqalib" "${repo}/modern")
target_link_libraries(yr_lan_check PRIVATE ws2_32 wsock32 iphlpapi user32 winmm)
add_library(lan_packets OBJECT packets.cpp)
target_compile_features(lan_packets PRIVATE cxx_std_20)
target_compile_definitions(lan_packets PRIVATE WIN32 YR_MODERN_BUILD NDEBUG _CRT_SECURE_NO_WARNINGS)
target_compile_options(lan_packets PRIVATE /Zc:inline)
target_include_directories(lan_packets PRIVATE "${headers}" "${repo}/modern")
target_link_libraries(yr_lan_check PRIVATE lan_packets)
enable_testing()
foreach(case IN ITEMS unicast broadcast maximum malformed pool session events lifecycle router global async openfailure native interfaces)
    add_test(NAME lan_${case} COMMAND yr_lan_check ${case})
    set_tests_properties(lan_${case} PROPERTIES TIMEOUT 15)
endforeach()

# The replay links only data and codec code. It runs two independent local state
# instances without initializing the Windows transport or starting a game.
add_executable(yr_lan_session_replay session_replay.cpp
    "${repo}/modern/network/protocol.cpp" "${repo}/src/crc.cpp")
target_compile_features(yr_lan_session_replay PRIVATE cxx_std_20)
target_compile_definitions(yr_lan_session_replay PRIVATE WIN32 YR_MODERN_BUILD NDEBUG)
target_include_directories(yr_lan_session_replay PRIVATE "${headers}" "${repo}/modern")
target_link_libraries(yr_lan_session_replay PRIVATE winmm)
add_test(NAME lan_session_replay COMMAND yr_lan_session_replay)

add_executable(yr_lan_ready_check lan_ready_check.cpp)
target_compile_features(yr_lan_ready_check PRIVATE cxx_std_20)
add_test(NAME lan_ready COMMAND yr_lan_ready_check)
add_executable(yr_spawn_handshake_check spawn_handshake_check.cpp)
target_compile_features(yr_spawn_handshake_check PRIVATE cxx_std_20)
add_test(NAME spawn_handshake COMMAND yr_spawn_handshake_check)
set_tests_properties(lan_session_replay PROPERTIES TIMEOUT 15)
