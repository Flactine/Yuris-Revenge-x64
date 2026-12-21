# Keep every variant inside yr_modern_core.lib, including for the standalone
# display checks that link the archive directly. Never raise the engine ISA.
target_sources(yr_modern_core PRIVATE dispatch.cpp sse2.cpp avx.cpp avx2.cpp avx512.cpp)
foreach(isa IN ITEMS AVX AVX2 AVX512)
    string(TOLOWER "${isa}" stem)
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/${stem}.cpp"
        TARGET_DIRECTORY yr_modern_core PROPERTIES COMPILE_OPTIONS "/arch:${isa};/GL-")
endforeach()

if(BUILD_TESTING)
    add_executable(yr_simd_check check.cpp)
    target_link_libraries(yr_simd_check PRIVATE yr_modern_core)
    add_test(NAME yr_simd_check COMMAND yr_simd_check)
endif()
