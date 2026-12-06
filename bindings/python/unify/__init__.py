"""UNIFY Python bindings (ctypes over the stable C ABI, see include/unify/c_api.h).

The asset format stays authoritative and portable; nothing here embeds binaries
or rewrites the C++ source. Set UNIFY_LIB to the shared library path
(unify.dll / libunify.so / libunify.dylib), or pass lib_path= to load().
"""
from __future__ import annotations

import ctypes
import json
import os
import sys

__version__ = "0.4.0"

_ERR_CAP = 8192
_JSON_CAP = 1 << 20


class UnifyError(RuntimeError):
    """Raised when a native UNIFY call returns an error (not a validation failure)."""


_lib: ctypes.CDLL | None = None


def _library_names() -> list[str]:
    if sys.platform.startswith("win"):
        return ["unify.dll"]
    if sys.platform == "darwin":
        return ["libunify.dylib", "unify.dylib"]
    return ["libunify.so", "unify.so"]


def _find_library(lib_path: str | None) -> str:
    if lib_path:
        return lib_path
    env = os.environ.get("UNIFY_LIB")
    if env:
        return env
    here = os.path.dirname(os.path.abspath(__file__))
    roots = [os.getcwd(), here, os.path.dirname(here), os.path.dirname(os.path.dirname(here))]
    # common CMake output locations
    subs = ["", "build", "build/Release", "build/Debug", "build_ci", "Release", "Debug"]
    for root in roots:
        for sub in subs:
            for name in _library_names():
                cand = os.path.join(root, sub, name)
                if os.path.isfile(cand):
                    return cand
    for name in _library_names():
        return name  # let the OS loader try PATH
    return _library_names()[0]


def _decode(buf) -> str:
    return bytes(buf.value).decode("utf-8", errors="replace")


def _cstr(s) -> bytes:
    if s is None:
        return None
    if isinstance(s, bytes):
        return s
    return os.fsencode(s)


def load(lib_path: str | None = None) -> ctypes.CDLL:
    """Load the native library (idempotent)."""
    global _lib
    if _lib is not None:
        return _lib
    path = _find_library(lib_path)
    try:
        lib = ctypes.CDLL(path)
    except OSError as e:
        raise UnifyError(f"cannot load UNIFY native library at {path!r}: {e}") from e

    lib.unify_abi_version.restype = ctypes.c_uint16
    lib.unify_abi_version.argtypes = []
    lib.unify_version_string.restype = ctypes.c_char_p
    lib.unify_version_string.argtypes = []

    P = ctypes.c_char_p
    for fn in ("unify_validate_file",):
        getattr(lib, fn).restype = ctypes.c_int
        getattr(lib, fn).argtypes = [P, P, ctypes.c_int]
    lib.unify_file_info_json.restype = ctypes.c_int
    lib.unify_file_info_json.argtypes = [P, P, ctypes.c_int, P, ctypes.c_int]
    lib.unify_morph_json.restype = ctypes.c_int
    lib.unify_morph_json.argtypes = [P, P, ctypes.c_int, P, ctypes.c_int]
    lib.unify_pack.restype = ctypes.c_int
    lib.unify_pack.argtypes = [P, P, P, ctypes.c_int]
    lib.unify_unpack.restype = ctypes.c_int
    lib.unify_unpack.argtypes = [P, P, P, ctypes.c_int]
    lib.unify_shader_check.restype = ctypes.c_int
    lib.unify_shader_check.argtypes = [P, P, P, ctypes.c_int]
    lib.unify_shader_spirv.restype = ctypes.c_int
    lib.unify_shader_spirv.argtypes = [P, P, P, P, ctypes.c_int]

    _lib = lib
    return lib


def version() -> str:
    return load().unify_version_string().decode("utf-8", errors="replace")


def abi_version() -> int:
    return int(load().unify_abi_version())


def validate(path) -> list[str]:
    """Validate a .unify container. Returns [] if valid, list of error strings if invalid."""
    lib = load()
    err = ctypes.create_string_buffer(_ERR_CAP)
    rc = lib.unify_validate_file(_cstr(path), err, _ERR_CAP)
    if rc == -1:
        raise UnifyError(_decode(err))
    if rc == 0:
        return []
    lines = _decode(err).splitlines()
    return [l for l in lines[1:] if l] or ([lines[0]] if lines else ["invalid"])


def info(path) -> dict:
    """Container + document summary."""
    lib = load()
    out = ctypes.create_string_buffer(_JSON_CAP)
    err = ctypes.create_string_buffer(_ERR_CAP)
    rc = lib.unify_file_info_json(_cstr(path), out, _JSON_CAP, err, _ERR_CAP)
    if rc != 0:
        raise UnifyError(_decode(err))
    return json.loads(_decode(out))


def morph_targets(path) -> list:
    """Morph targets (kSectionMorph=8) as a list of dicts."""
    lib = load()
    err = ctypes.create_string_buffer(_ERR_CAP)
    cap = _JSON_CAP
    # grow output buffer to fit large morph summaries instead of failing on a fixed cap;
    # bound growth to max positive C int capacity accepted by unify_morph_json
    _MAX_C_INT = 0x7FFFFFFF
    for _ in range(64):
        out = ctypes.create_string_buffer(cap)
        rc = lib.unify_morph_json(_cstr(path), out, cap, err, _ERR_CAP)
        if rc == -1 and b"buffer too small" in err.value.lower():
            if cap >= _MAX_C_INT:
                raise UnifyError("morph JSON too large: exceeds max C int buffer capacity")
            cap = min(cap * 2, _MAX_C_INT)
            continue
        if rc != 0:
            raise UnifyError(_decode(err))
        return json.loads(_decode(out))
    raise UnifyError("morph JSON too large after growing buffer")


def pack(directory, out_unify) -> None:
    lib = load()
    err = ctypes.create_string_buffer(_ERR_CAP)
    rc = lib.unify_pack(_cstr(directory), _cstr(out_unify), err, _ERR_CAP)
    if rc != 0:
        raise UnifyError(_decode(err))


def unpack(unify_file, out_directory) -> None:
    lib = load()
    err = ctypes.create_string_buffer(_ERR_CAP)
    rc = lib.unify_unpack(_cstr(unify_file), _cstr(out_directory), err, _ERR_CAP)
    if rc != 0:
        raise UnifyError(_decode(err))


def shader_check(unify_file, dxc=None) -> list[str]:
    """Optional restrained check: external DXC validates generated HLSL. Returns diagnostics ([] ok)."""
    lib = load()
    err = ctypes.create_string_buffer(_ERR_CAP)
    rc = lib.unify_shader_check(_cstr(unify_file), _cstr(dxc), err, _ERR_CAP)
    if rc == -1:
        raise UnifyError(_decode(err))
    return [l for l in _decode(err).splitlines() if l] if rc != 0 else []


def shader_spirv(unify_file, out_directory, dxc=None) -> list[str]:
    """Emit optional SPIR-V sidecars (NOT embedded in the asset). Returns diagnostics."""
    lib = load()
    err = ctypes.create_string_buffer(_ERR_CAP)
    rc = lib.unify_shader_spirv(_cstr(unify_file), _cstr(out_directory), _cstr(dxc), err, _ERR_CAP)
    if rc == -1:
        raise UnifyError(_decode(err))
    return [l for l in _decode(err).splitlines() if l] if rc != 0 else []


__all__ = [
    "UnifyError", "load", "version", "abi_version", "validate", "info",
    "morph_targets", "pack", "unpack", "shader_check", "shader_spirv",
]
