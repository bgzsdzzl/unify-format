// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "unify/unify.h"
#include <sstream>

namespace unify {

static const char* lobeMacro(BSDFType t) {
    switch (t) {
    case BSDFType::Diffuse: return "UNIFY_LOBE_DIFFUSE";
    case BSDFType::Glossy: return "UNIFY_LOBE_GLOSSY";
    case BSDFType::Glass: return "UNIFY_LOBE_GLASS";
    case BSDFType::Metal: return "UNIFY_LOBE_METAL";
    case BSDFType::Subsurface: return "UNIFY_LOBE_SUBSURFACE";
    case BSDFType::Emissive: return "UNIFY_LOBE_EMISSIVE";
    case BSDFType::Transmission: return "UNIFY_LOBE_TRANSMISSION";
    case BSDFType::Coat: return "UNIFY_LOBE_COAT";
    case BSDFType::Layered: return "UNIFY_LOBE_LAYERED";
    case BSDFType::Sheen: return "UNIFY_LOBE_SHEEN";
    case BSDFType::Anisotropic: return "UNIFY_LOBE_ANISOTROPIC";
    case BSDFType::ThinFilm: return "UNIFY_LOBE_THINFILM";
    case BSDFType::Specular: return "UNIFY_LOBE_SPECULAR";
    }
    return "UNIFY_LOBE_UNKNOWN";
}

static bool isBaseLobe(BSDFType t) {
    return t == BSDFType::Diffuse || t == BSDFType::Glossy || t == BSDFType::Glass ||
           t == BSDFType::Metal || t == BSDFType::Subsurface || t == BSDFType::Anisotropic;
}
static bool isOverLobe(BSDFType t) {
    return t == BSDFType::Coat || t == BSDFType::Transmission ||
           t == BSDFType::Sheen || t == BSDFType::ThinFilm || t == BSDFType::Specular;
}

static std::string genSource(const Material& mat, ShaderPath path,
                             const std::vector<size_t>& active, float threshold) {
    std::ostringstream o;
    o << "// UNIFY generated shader variant\n"
      << "// material: " << mat.name << "\n"
      << "// path: " << (path == ShaderPath::Raster ? "raster" : "raytracing") << "\n"
      << "// lodethreshold: " << threshold << "\n\n";

    o << "#ifndef UNIFY_PATH_" << (path == ShaderPath::Raster ? "RASTER" : "RAYTRACING") << "\n"
      << "#define UNIFY_PATH_" << (path == ShaderPath::Raster ? "RASTER" : "RAYTRACING") << " 1\n"
      << "#endif\n\n";

    // structures: always full, target compilers dead-strip unused fields
    o << "struct SurfaceData {\n"
      << "    float3 BaseColor; float Roughness; float Metallic; float3 Normal;\n"
      << "    float CoatWeight; float CoatRoughness; float3 EmissionColor;\n"
      << "    float EmissionStrength; float Transmission; float Subsurface;\n"
      << "    float SheenWeight; float SheenRoughness; float Anisotropic; float IOR;\n"
      << "    float ThinFilmThickness; float ThinFilmIOR; float Specular;\n"
      << "};\n"
      << "struct BSDF {\n"
      << "    float3 Albedo; float Roughness; float Metallic; float3 Normal;\n"
      << "    float CoatWeight; float CoatRoughness; float3 Emission;\n"
      << "    float Transmission; float Subsurface; float SheenWeight;\n"
      << "    float Anisotropic; float ThinFilmThickness; float Specular;\n"
      << "};\n\n";

    // compile-time lobe macros
    for (size_t idx : active)
        o << "#define " << lobeMacro(mat.lobes[idx].type) << " 1\n";
    o << "\n";

    // BSDF zero/init helper
    o << "BSDF unify_bsdf_zero() { BSDF b = (BSDF)0; return b; }\n\n";

    // per-lobe evaluation (only active lobes are emitted)
    for (size_t idx : active) {
        const auto& l = mat.lobes[idx];
        o << "// lobe " << idx << ": " << lobeMacro(l.type) << " w=" << l.weight << "\n";
        o << "BSDF eval_lobe_" << idx << "(in SurfaceData s) {\n"
          << "    BSDF b = unify_bsdf_zero();\n";
        if (isBaseLobe(l.type)) {
            o << "    b.Albedo = s.BaseColor; b.Roughness = s.Roughness;\n"
              << "    b.Metallic = s.Metallic; b.Normal = s.Normal;\n"
              << "    b.Anisotropic = s.Anisotropic;\n";
            if (l.type == BSDFType::Subsurface)
                o << "    b.Subsurface = s.Subsurface;\n";
            if (l.type == BSDFType::Glass)
                o << "    b.Transmission = 1.0; b.Roughness = s.Roughness;\n";
        } else if (isOverLobe(l.type)) {
            o << "    b.CoatWeight = s.CoatWeight; b.CoatRoughness = s.CoatRoughness;\n"
              << "    b.Transmission = s.Transmission; b.SheenWeight = s.SheenWeight;\n"
              << "    b.ThinFilmThickness = s.ThinFilmThickness; b.Specular = s.Specular;\n";
        } else if (l.type == BSDFType::Emissive) {
            o << "    b.Emission = s.EmissionColor * s.EmissionStrength;\n";
        }
        o << "    return b;\n}\n\n";
    }

    // mix: base lobes weighted-normalized (energy conserving), over lobes layered,
    // emissive additive
    o << "void EvaluateSurface(in SurfaceData s, out BSDF bsdf) {\n"
      << "    bsdf = unify_bsdf_zero();\n"
      << "    float baseW = 0.0;\n";
    float baseSum = 0.0f;
    for (size_t idx : active) if (isBaseLobe(mat.lobes[idx].type)) baseSum += mat.lobes[idx].weight;
    for (size_t idx : active) {
        const auto& l = mat.lobes[idx];
        if (!isBaseLobe(l.type)) continue;
        float w = l.weight;
        if (baseSum > 0.0f) w /= baseSum;  // normalize -> energy conserving
        o << "#ifdef " << lobeMacro(l.type) << "\n"
          << "    bsdf.Albedo += eval_lobe_" << idx << "(s).Albedo * " << w << ";\n"
          << "    bsdf.Roughness += eval_lobe_" << idx << "(s).Roughness * " << w << ";\n"
          << "    bsdf.Metallic += eval_lobe_" << idx << "(s).Metallic * " << w << ";\n"
          << "    bsdf.Normal += eval_lobe_" << idx << "(s).Normal * " << w << ";\n"
          << "    baseW += " << w << ";\n"
          << "#endif\n";
    }
    o << "    // normalize base accumulation\n"
      << "    if (baseW > 0.0) { bsdf.Albedo /= baseW; bsdf.Roughness /= baseW;\n"
      << "                      bsdf.Metallic /= baseW; bsdf.Normal /= baseW; }\n\n";
    for (size_t idx : active) {
        const auto& l = mat.lobes[idx];
        if (!isOverLobe(l.type)) continue;
        o << "#ifdef " << lobeMacro(l.type) << "\n"
          << "    { BSDF over = eval_lobe_" << idx << "(s);\n"
          << "      float f = clamp(" << l.weight << ", 0.0, 1.0);\n"
          << "      // energy-conserving layer-over: result = over*f + base*(1-f)\n"
          << "      bsdf.Albedo = over.Albedo * f + bsdf.Albedo * (1.0 - f);\n"
          << "      bsdf.CoatWeight = over.CoatWeight * f + bsdf.CoatWeight * (1.0 - f);\n"
          << "      bsdf.CoatRoughness = over.CoatRoughness * f + bsdf.CoatRoughness * (1.0 - f);\n"
          << "      bsdf.Transmission = over.Transmission * f + bsdf.Transmission * (1.0 - f);\n"
          << "      bsdf.SheenWeight = over.SheenWeight * f + bsdf.SheenWeight * (1.0 - f);\n"
          << "    }\n#endif\n";
    }
    for (size_t idx : active) {
        const auto& l = mat.lobes[idx];
        if (l.type != BSDFType::Emissive) continue;
        o << "#ifdef UNIFY_LOBE_EMISSIVE\n"
          << "    bsdf.Emission += eval_lobe_" << idx << "(s).Emission;\n"
          << "#endif\n";
    }
    o << "}\n";  // close EvaluateSurface
    if (path == ShaderPath::RayTracing) {
        o << "\n// Ray-tracing path: same BSDF, caller supplies ray payload\n"
          << "void EvaluateSurfaceRT(in SurfaceData s, inout float3 rayContribution, out BSDF bsdf) {\n"
          << "    EvaluateSurface(s, bsdf);\n"
          << "    rayContribution += bsdf.Emission + bsdf.Albedo;\n"
          << "}\n";
    }
    return o.str();
}

bool generateShaderVariants(const Material& mat, std::vector<ShaderVariant>& out,
                            std::string& err) {
    out.clear();
    if (mat.lobes.empty()) { err = "material has no BSDF lobes"; return false; }

    // full variant: all lobes with weight > 0 (correctness path)
    std::vector<size_t> full, lite;
    uint16_t maskFull = 0, maskLite = 0;
    for (size_t i = 0; i < mat.lobes.size(); ++i) {
        if (mat.lobes[i].weight <= 0.0f) continue;
        full.push_back(i);
        maskFull |= uint16_t(1u << (i % 16));
        if (mat.lobes[i].weight >= 0.1f) {
            lite.push_back(i);
            maskLite |= uint16_t(1u << (i % 16));
        }
    }
    if (full.empty()) { err = "all BSDF lobes have zero weight"; return false; }

    for (ShaderPath path : { ShaderPath::Raster, ShaderPath::RayTracing }) {
        const char* p = path == ShaderPath::Raster ? "raster" : "raytrace";
        ShaderVariant a;
        a.name = std::string(p) + "_full";
        a.path = path; a.lobeMask = maskFull;
        a.source = genSource(mat, path, full, 0.0f);
        out.push_back(std::move(a));

        if (!lite.empty() && lite.size() != full.size()) {
            ShaderVariant b;
            b.name = std::string(p) + "_lite";
            b.path = path; b.lobeMask = maskLite;
            b.source = genSource(mat, path, lite, 0.1f);
            out.push_back(std::move(b));
        }
    }
    return true;
}

} // namespace unify
