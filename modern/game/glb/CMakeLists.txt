# Isolate third-party compile options from the game's legacy translation units.
foreach(option NO_VULKAN NO_OPENGL NO_DIRECT3D12 NO_ARCHIVER NO_SUPER_RESOLUTION NO_FORMAT_VALIDATION NO_RENDER_STATE_PACKAGER)
    set(DILIGENT_${option} ON CACHE BOOL "" FORCE)
endforeach()
foreach(option BUILD_FX BUILD_SAMPLES BUILD_TESTS USE_RAPIDJSON ENABLE_DRACO)
    set(DILIGENT_${option} OFF CACHE BOOL "" FORCE)
endforeach()
set(DILIGENT_MSVC_RELEASE_COMPILE_OPTIONS "" CACHE STRING "" FORCE)
set(DILIGENT_INSTALL_CORE OFF CACHE BOOL "" FORCE)
set(DILIGENT_INSTALL_TOOLS OFF CACHE BOOL "" FORCE)
add_subdirectory("${YR_DILIGENT_DIR}" diligent EXCLUDE_FROM_ALL)
file(GLOB yr_sdk_bins "C:/Program Files (x86)/Windows Kits/10/bin/10.*/x64")
list(SORT yr_sdk_bins COMPARE NATURAL ORDER DESCENDING)
find_program(YR_GLB_FXC fxc HINTS
    "$ENV{WindowsSdkDir}/bin/${CMAKE_VS_WINDOWS_TARGET_PLATFORM_VERSION}/x64"
    ${yr_sdk_bins} REQUIRED)
foreach(stage vs ps)
    string(TOUPPER "${stage}" entry)
    add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/mesh_${stage}.h"
        COMMAND "${YR_GLB_FXC}" /nologo /WX /O3 /T ${stage}_4_0 /E ${entry}
            /Vn mesh_${stage} /Fh "${CMAKE_CURRENT_BINARY_DIR}/mesh_${stage}.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/mesh.hlsl"
        DEPENDS mesh.hlsl VERBATIM)
    add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/mesh_ground_${stage}.h"
        COMMAND "${YR_GLB_FXC}" /nologo /WX /O3 /T ${stage}_4_0 /E ${entry}
            /Vn mesh_ground_${stage} /Fh "${CMAKE_CURRENT_BINARY_DIR}/mesh_ground_${stage}.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/ground.hlsl"
        DEPENDS ground.hlsl VERBATIM)
endforeach()
foreach(entry Resolve Shadow)
    add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/mesh_${entry}.h"
        COMMAND "${YR_GLB_FXC}" /nologo /WX /O3 /T cs_5_0 /E ${entry}
            /Vn mesh_${entry} /Fh "${CMAKE_CURRENT_BINARY_DIR}/mesh_${entry}.h"
            "${CMAKE_CURRENT_SOURCE_DIR}/resolve.hlsl"
        DEPENDS resolve.hlsl lighting.inc VERBATIM)
endforeach()
add_library(yr_glb STATIC model.cpp texture.cpp render.cpp dx11.cpp
    "${CMAKE_CURRENT_BINARY_DIR}/mesh_ground_vs.h" "${CMAKE_CURRENT_BINARY_DIR}/mesh_ground_ps.h"
    "${CMAKE_CURRENT_BINARY_DIR}/mesh_Resolve.h" "${CMAKE_CURRENT_BINARY_DIR}/mesh_Shadow.h"
    "${CMAKE_CURRENT_BINARY_DIR}/mesh_vs.h" "${CMAKE_CURRENT_BINARY_DIR}/mesh_ps.h")
target_include_directories(yr_glb PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
target_compile_features(yr_glb PRIVATE cxx_std_20)
target_include_directories(yr_glb PRIVATE "${YR_DILIGENT_DIR}/DiligentTools/ThirdParty/tinygltf")
target_link_libraries(yr_glb PRIVATE windowscodecs ole32 Diligent-AssetLoader Diligent-PlatformInterface Diligent-Common Diligent-JSON)
target_compile_definitions(yr_glb PRIVATE PLATFORM_WIN32=1 NOMINMAX WIN32_LEAN_AND_MEAN)
if(BUILD_TESTING)
    add_executable(yr_glb_check check.cpp)
    target_link_libraries(yr_glb_check PRIVATE yr_glb d3d11)
    target_compile_features(yr_glb_check PRIVATE cxx_std_20)
    add_test(NAME yr_glb_import COMMAND yr_glb_check)
    add_test(NAME yr_glb_warp COMMAND yr_glb_check warp)
    add_test(NAME yr_glb_hardware COMMAND yr_glb_check hardware)
endif()
target_link_libraries(yr_game_x64 PRIVATE yr_glb)
