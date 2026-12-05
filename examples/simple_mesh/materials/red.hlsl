// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later

// UNIFY BSDF material — HLSL style. Stored verbatim, compiled by the target engine.
// Entry point convention: EvaluateSurface.

struct SurfaceData {
    float3 BaseColor;
    float Roughness;
    float Metallic;
    float3 Normal;
};

struct BSDF {
    float3 Albedo;
    float Roughness;
    float Metallic;
    float3 Normal;
};

BSDF PrincipledBSDF(float3 baseColor, float roughness, float metallic, float3 normal) {
    BSDF b;
    b.Albedo = baseColor;
    b.Roughness = roughness;
    b.Metallic = metallic;
    b.Normal = normal;
    return b;
}

void EvaluateSurface(in SurfaceData s, out BSDF bsdf) {
    bsdf = PrincipledBSDF(s.BaseColor, s.Roughness, s.Metallic, s.Normal);
}
