cmake_minimum_required(VERSION 3.16)
project(unify LANGUAGES CXX)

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
)

# Core library (no stb dependency beyond headers)
add_library(unify_core STATIC ${UNIFY_SOURCES})
target_include_directories(unify_core PUBLIC "${UNIFY_ROOT}/include")
target_include_directories(unify_core PRIVATE "${UNIFY_ROOT}/third_party")
if(MSVC)
    target_compile_options(unify_core PRIVATE /EHsc)
endif()

# SDK alias: the target a host project links against
add_library(unify_sdk ALIAS unify_core)

# CLI (optional, only when building standalone)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    add_executable(unify_cli "${UNIFY_ROOT}/cli/main.cpp")
    target_link_libraries(unify_cli PRIVATE unify_core)
    set_target_properties(unify_cli PROPERTIES OUTPUT_NAME unify)
endif()

# Convenience function for host projects without add_subdirectory:
#   include(unify.cmake)  # defines UNIFY_SOURCES and UNIFY_INCLUDE_DIR
#   target_sources(my_app PRIVATE ${UNIFY_SOURCES})
#   target_include_directories(my_app PRIVATE ${UNIFY_INCLUDE_DIR})
set(UNIFY_INCLUDE_DIR "${UNIFY_ROOT}/include" CACHE INTERNAL "")
