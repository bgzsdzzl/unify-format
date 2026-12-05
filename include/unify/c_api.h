/* SPDX-FileCopyrightText: 2026 bgzsdzzl */
/* SPDX-License-Identifier: LGPL-3.0-or-later */
/* UNIFY stable C ABI for language bindings (Python/C#/Rust/...).
 * Opaque, buffer-oriented, no C++ types cross this boundary.
 * Return codes: 0 = ok; 1 = validation-failed/invalid; -1 = error.
 * errBuf (when non-NULL) always NUL-terminated, capped at errCap. */
#ifndef UNIFY_C_API_H
#define UNIFY_C_API_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32) || defined(__CYGWIN__)
#  ifdef UNIFY_C_BUILD
#    define UNIFY_C_API __declspec(dllexport)
#  else
#    define UNIFY_C_API __declspec(dllimport)
#  endif
#else
#  define UNIFY_C_API __attribute__((visibility("default")))
#endif

UNIFY_C_API uint16_t unify_abi_version(void);
UNIFY_C_API const char* unify_version_string(void);

/* Validate a .unify container. 0 ok, 1 invalid (errBuf=summary), -1 error. */
UNIFY_C_API int unify_validate_file(const char* path, char* errBuf, int errCap);

/* Container + document summary as JSON into jsonBuf. 0 ok. */
UNIFY_C_API int unify_file_info_json(const char* path, char* jsonBuf, int jsonCap,
                                     char* errBuf, int errCap);

/* Pack directory -> .unify. 0 ok. */
UNIFY_C_API int unify_pack(const char* dir, const char* outUnify, char* errBuf, int errCap);
/* Unpack .unify -> directory. 0 ok. */
UNIFY_C_API int unify_unpack(const char* file, const char* outDir, char* errBuf, int errCap);

/* Save a loaded document JSON form is intentionally NOT exposed; round-trip via pack/unpack. */

/* Optional restrained shader compilation (external DXC; does not modify asset). */
UNIFY_C_API int unify_shader_check(const char* file, const char* dxc, char* errBuf, int errCap);
UNIFY_C_API int unify_shader_spirv(const char* file, const char* outDir, const char* dxc,
                                   char* errBuf, int errCap);

/* Morph targets (kSectionMorph=8) as JSON array into jsonBuf. */
UNIFY_C_API int unify_morph_json(const char* file, char* jsonBuf, int jsonCap,
                                 char* errBuf, int errCap);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* UNIFY_C_API_H */
