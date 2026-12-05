# SPDX-FileCopyrightText: 2026 bgzsdzzl
# SPDX-License-Identifier: LGPL-3.0-or-later
# Lightweight integration for projects that don't use add_subdirectory.
#   include(path/to/unify/cmake/unify.cmake)
#   target_sources(my_app PRIVATE ${UNIFY_SOURCES})
#   target_include_directories(my_app PRIVATE ${UNIFY_INCLUDE_DIR} ${UNIFY_THIRD_PARTY_DIR})
#   # Windows: also link the directory that contains the built unify lib, if using add_subdirectory instead.

set(_unify_root "${CMAKE_CURRENT_LIST_DIR}/..")
get_filename_component(UNIFY_ROOT "${_unify_root}" ABSOLUTE)

set(UNIFY_INCLUDE_DIR "${UNIFY_ROOT}/include")
set(UNIFY_THIRD_PARTY_DIR "${UNIFY_ROOT}/third_party")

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

message(STATUS "UNIFY SDK integrated from ${UNIFY_ROOT} (${CMAKE_CURRENT_LIST_FILE})")
