# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
cmake_minimum_required(VERSION 3.16)
project(unify VERSION 0.3.3 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(UNIFY_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
set(UNIFY_SOURCES
    "${UNIFY_ROOT}/src/container.cpp"
    "${UNIFY_ROOT}/src/manifest.cpp"
    "${UNIFY_ROOT}/src/material.cpp"
    "${UNIFY_ROOT}/src/skeleton.cpp"
    "${UNIFY_ROOT}/src/animation.cpp"
    "${UNIFY_ROOT}/src/resources.cpp"
    "${UNIFY_ROOT}/src/document.cpp"
    "${UNIFY_ROOT}/src/example.cpp"
    "${UNIFY_ROOT}/src/texture.cpp"
    "${UNIFY_ROOT}/src/texture_ktx2.cpp"
    "${UNIFY_ROOT}/src/sdk.cpp"
    "${UNIFY_ROOT}/src/shader_gen.cpp"
    "${UNIFY_ROOT}/src/compression.cpp"
    "${UNIFY_ROOT}/src/skinning.cpp"
    "${UNIFY_ROOT}/src/morph.cpp"
    "${UNIFY_ROOT}/src/shader_compile.cpp"
)

# LZMA SDK (public domain, C source) — lossless LZMA1 used by container compression
set(UNIFY_LZMA_DIR "${UNIFY_ROOT}/third_party/lzma/C")
set(UNIFY_LZMA_SOURCES
    "${UNIFY_LZMA_DIR}/LzmaLib.c"
    "${UNIFY_LZMA_DIR}/LzmaEnc.c"
    "${UNIFY_LZMA_DIR}/LzmaDec.c"
    "${UNIFY_LZMA_DIR}/LzFind.c"
    "${UNIFY_LZMA_DIR}/LzFindMt.c"
    "${UNIFY_LZMA_DIR}/LzFindOpt.c"
    "${UNIFY_LZMA_DIR}/Threads.c"
    "${UNIFY_LZMA_DIR}/CpuArch.c"
    "${UNIFY_LZMA_DIR}/7zCrc.c"
    "${UNIFY_LZMA_DIR}/7zCrcOpt.c"
    "${UNIFY_LZMA_DIR}/Alloc.c"
)

# Core library (stb headers + public-domain LZMA C source)
add_library(unify_core STATIC ${UNIFY_SOURCES} ${UNIFY_LZMA_SOURCES})
target_include_directories(unify_core PUBLIC "${UNIFY_ROOT}/include")
target_include_directories(unify_core PRIVATE "${UNIFY_ROOT}/third_party" "${UNIFY_LZMA_DIR}")
if(MSVC)
    target_compile_options(unify_core PRIVATE /EHsc)
endif()

# SDK alias: the target a host project links against
add_library(unify_sdk ALIAS unify_core)

# unify_core sources must be position-independent when linked into a shared lib
set_target_properties(unify_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

# CLI + C ABI shared lib (optional, only when building standalone)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)

# Stable C ABI shared library for language bindings (Python/C#/Rust/...)
add_library(unify_c SHARED "${UNIFY_ROOT}/src/c_api.cpp")
target_link_libraries(unify_c PRIVATE unify_core)
target_compile_definitions(unify_c PRIVATE UNIFY_C_BUILD=1)
set_target_properties(unify_c PROPERTIES OUTPUT_NAME unify POSITION_INDEPENDENT_CODE ON)

    add_executable(unify_cli "${UNIFY_ROOT}/cli/main.cpp")
    target_link_libraries(unify_cli PRIVATE unify_core)
    set_target_properties(unify_cli PROPERTIES OUTPUT_NAME unify)
    if(WIN32 AND MSVC)
        target_sources(unify_cli PRIVATE "${UNIFY_ROOT}/cli/version.rc")
    endif()

# skinning v2 test
if(EXISTS "${UNIFY_ROOT}/tests/skinning_v2_test.cpp")
    add_executable(skinning_v2_test "${UNIFY_ROOT}/tests/skinning_v2_test.cpp")
    target_link_libraries(skinning_v2_test PRIVATE unify_core)
endif()
# morph targets test
if(EXISTS "${UNIFY_ROOT}/tests/morph_test.cpp")
    add_executable(morph_test "${UNIFY_ROOT}/tests/morph_test.cpp")
    target_link_libraries(morph_test PRIVATE unify_core)
endif()
endif()

# Convenience function for host projects without add_subdirectory:
#   include(unify.cmake)  # defines UNIFY_SOURCES and UNIFY_INCLUDE_DIR
#   target_sources(my_app PRIVATE ${UNIFY_SOURCES})
#   target_include_directories(my_app PRIVATE ${UNIFY_INCLUDE_DIR})
set(UNIFY_INCLUDE_DIR "${UNIFY_ROOT}/include" CACHE INTERNAL "")
