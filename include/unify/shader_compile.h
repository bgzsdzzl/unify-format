// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
// OPTIONAL, restrained shader compilation.
//
// UNIFY stores HLSL source verbatim and generated variants as the authoritative,
// portable representation. Nothing here embeds compiled binaries into a .unify
// asset. These helpers only invoke an external DXC binary (like the optional
// KTX2 toktx path) to *check* generated variants or emit *sidecar* artifacts to
// a directory. If DXC is unavailable, the asset is still fully usable.
#include <cstdint>
#include <string>
#include <vector>

namespace unify {

struct ShaderVariant;

// Is an external DXC available? dxcExe empty -> UNIFY_DXC env -> "dxc" on PATH.
bool dxcAvailable(const std::string& dxcExe, std::string& err);

// Build a minimal PS wrapper around a generated variant for offline compilation.
// The original source is preserved; this only appends a trivial SV_Target entry.
std::string makeCompileWrapper(const ShaderVariant& v);

// Syntax-check that a generated variant compiles (DXC ps_6_0, SPIR-V target).
bool checkVariantCompiles(const ShaderVariant& v, const std::string& dxcExe, std::string& err);

// Optionally emit SPIR-V to a sidecar output (NOT stored in the asset).
// Requires external DXC; returns diagnostics on failure.
bool compileVariantSPIRV(const ShaderVariant& v, const std::string& dxcExe,
                         std::vector<uint8_t>& out, std::string& err);

} // namespace unify
