// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "unify/unify.h"
#include <filesystem>
#include <fstream>
#include <cstring>

namespace unify {
namespace fs = std::filesystem;

static void appendF32(std::vector<uint8_t>& b, float f) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    for (int i = 0; i < 4; ++i) b.push_back(uint8_t((u >> (i * 8)) & 0xFF));
}
static void appendU16(std::vector<uint8_t>& b, uint16_t v) {
    b.push_back(uint8_t(v & 0xFF));
    b.push_back(uint8_t((v >> 8) & 0xFF));
}
static void appendU32(std::vector<uint8_t>& b, uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(uint8_t((v >> (i * 8)) & 0xFF));
}
static std::vector<uint8_t> makeBMP(uint8_t r, uint8_t g, uint8_t bl) {
    std::vector<uint8_t> b;
    b.push_back('B'); b.push_back('M');
    appendU32(b, 246); // file size
    appendU32(b, 0);   // reserved
    appendU32(b, 54);  // pixel offset
    appendU32(b, 40);  // DIB header size
    appendU32(b, 8);   // width
    appendU32(b, 8);   // height
    appendU16(b, 1);   // planes
    appendU16(b, 24);  // bpp
    appendU32(b, 0);   // BI_RGB
    appendU32(b, 192); // image size
    appendU32(b, 0); appendU32(b, 0); // ppm
    appendU32(b, 0); appendU32(b, 0); // palette
    for (int row = 0; row < 8; ++row) {
        for (int col = 0; col < 8; ++col) {
            b.push_back(bl); b.push_back(g); b.push_back(r);
        }
    }
    return b;
}
static bool writeTextFile(const fs::path& p, const std::string& s) {
    std::ofstream f(p, std::ios::binary);
    if (!f) return false;
    f.write(s.data(), std::streamsize(s.size()));
    return bool(f);
}
static bool writeBytesFile(const fs::path& p, const std::vector<uint8_t>& b) {
    std::ofstream f(p, std::ios::binary);
    if (!f) return false;
    if (!b.empty()) f.write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size()));
    return bool(f);
}

bool generateExample(const std::string& dir, std::string& err) {
    fs::path root(dir);
    std::error_code ec;
    fs::create_directories(root / "materials", ec);

    struct FaceDef { float n[3], u[3], v[3]; };
    const FaceDef faces[6] = {
        {{ 1, 0, 0}, { 0, 0,-1}, { 0, 1, 0}},
        {{-1, 0, 0}, { 0, 0, 1}, { 0, 1, 0}},
        {{ 0, 1, 0}, { 1, 0, 0}, { 0, 0,-1}},
        {{ 0,-1, 0}, { 1, 0, 0}, { 0, 0, 1}},
        {{ 0, 0, 1}, { 1, 0, 0}, { 0, 1, 0}},
        {{ 0, 0,-1}, {-1, 0, 0}, { 0, 1, 0}},
    };
    const float signs[4][2] = { {-1,-1}, {1,-1}, {1,1}, {-1,1} };
    const float uvs[4][2]   = { {0,0}, {1,0}, {1,1}, {0,1} };

    std::vector<uint8_t> positions, normalData, uvData, indexData;
    uint16_t vertexCount = 0;
    for (const auto& f : faces) {
        for (int k = 0; k < 4; ++k) {
            for (int a = 0; a < 3; ++a) {
                float p = f.n[a] * 0.5f + f.u[a] * signs[k][0] * 0.5f + f.v[a] * signs[k][1] * 0.5f;
                appendF32(positions, p);
            }
            ++vertexCount;
        }
    }
    for (const auto& f : faces) {
        for (int k = 0; k < 4; ++k)
            for (int a = 0; a < 3; ++a) appendF32(normalData, f.n[a]);
    }
    for (int f = 0; f < 6; ++f) {
        for (int k = 0; k < 4; ++k) {
            appendF32(uvData, uvs[k][0]);
            appendF32(uvData, uvs[k][1]);
        }
    }
    for (uint16_t f = 0; f < 6; ++f) {
        uint16_t base = uint16_t(f * 4);
        appendU16(indexData, base + 0); appendU16(indexData, base + 1); appendU16(indexData, base + 2);
        appendU16(indexData, base + 0); appendU16(indexData, base + 2); appendU16(indexData, base + 3);
    }

    std::vector<uint8_t> geom;
    geom.reserve(positions.size() + normalData.size() + uvData.size() + indexData.size());
    geom.insert(geom.end(), positions.begin(), positions.end());
    geom.insert(geom.end(), normalData.begin(), normalData.end());
    geom.insert(geom.end(), uvData.begin(), uvData.end());
    geom.insert(geom.end(), indexData.begin(), indexData.end());

    static const char* kManifest =
        "# UNIFY manifest v1\n"
        "name: \"Simple Cube\"\n"
        "version: 1\n\n"
        "accessor: 0\n  type: float3\n  count: 24\n  offset: 0\n\n"
        "accessor: 1\n  type: float3\n  count: 24\n  offset: 288\n\n"
        "accessor: 2\n  type: float2\n  count: 24\n  offset: 576\n\n"
        "accessor: 3\n  type: uint16\n  count: 36\n  offset: 768\n\n"
        "primitive: 0\n"
        "  topology: triangles\n"
        "  material: 0\n"
        "  indices: 3\n"
        "  attribute: POSITION 0\n"
        "  attribute: NORMAL 1\n"
        "  attribute: TEXCOORD_0 2\n\n"
        "mesh: \"Cube\"\n  primitive: 0\n\n"
        "node: \"CubeNode\"\n"
        "  translation: 0 0 0\n"
        "  rotation: 0 0 0 1\n"
        "  scale: 1 1 1\n"
        "  mesh: 0\n\n"
        "material: \"Red Plastic\"\n"
        "  source: \"red.hlsl\"\n"
        "  param: BaseColor float4 0.85 0.12 0.08 1\n"
        "  param: Roughness float 0.35\n"
        "  param: Metallic float 0\n"
        "  texture: Albedo Albedo 0\n"
        "  texture: Normal Normal 1\n"
        "  bsdf: 0\n    type: diffuse\n    weight: 0.65\n"
        "    bind: BaseColor\n    bind: Albedo\n    bind: Normal\n"
        "  bsdf: 1\n    type: glossy\n    weight: 0.35\n    bind: Roughness\n\n"
        "resource: 0\n"
        "  name: \"albedo.bmp\"\n"
        "  semantic: \"Albedo\"\n"
        "  file: \"albedo.bmp\"\n"
        "  format: 1\n\n"
        "resource: 1\n"
        "  name: \"normal.bmp\"\n"
        "  semantic: \"Normal\"\n"
        "  file: \"normal.bmp\"\n"
        "  format: 1\n";

    static const char* kHlsl = R"HLSL(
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
)HLSL";

    fs::create_directories(root / "textures", ec);
    if (!writeTextFile(root / "manifest.txt", kManifest)) { err = "failed to write manifest.txt"; return false; }
    if (!writeBytesFile(root / "geometry.bin", geom)) { err = "failed to write geometry.bin"; return false; }
    if (!writeTextFile(root / "materials" / "red.hlsl", kHlsl)) { err = "failed to write red.hlsl"; return false; }
    if (!writeBytesFile(root / "textures" / "albedo.bmp", makeBMP(217, 31, 20))) {
        err = "failed to write albedo.bmp"; return false;
    }
    if (!writeBytesFile(root / "textures" / "normal.bmp", makeBMP(128, 128, 255))) {
        err = "failed to write normal.bmp"; return false;
    }
    return true;
}

bool generateRiggedExample(const std::string& dir, std::string& err) {
    fs::path root(dir);
    std::error_code ec;
    fs::create_directories(root / "materials", ec);

    struct FaceDef { float n[3], u[3], v[3]; };
    const FaceDef faces[6] = {
        {{ 1, 0, 0}, { 0, 0,-1}, { 0, 1, 0}},
        {{-1, 0, 0}, { 0, 0, 1}, { 0, 1, 0}},
        {{ 0, 1, 0}, { 1, 0, 0}, { 0, 0,-1}},
        {{ 0,-1, 0}, { 1, 0, 0}, { 0, 0, 1}},
        {{ 0, 0, 1}, { 1, 0, 0}, { 0, 1, 0}},
        {{ 0, 0,-1}, {-1, 0, 0}, { 0, 1, 0}},
    };
    const float signs[4][2] = { {-1,-1}, {1,-1}, {1,1}, {-1,1} };
    const float cubeUvs[4][2] = { {0,0}, {1,0}, {1,1}, {0,1} };

    std::vector<uint8_t> geom;
    for (const auto& f : faces)
        for (int k = 0; k < 4; ++k)
            for (int a = 0; a < 3; ++a)
                appendF32(geom, f.n[a] * 0.5f + f.u[a] * signs[k][0] * 0.5f + f.v[a] * signs[k][1] * 0.5f);
    for (const auto& f : faces)
        for (int k = 0; k < 4; ++k)
            for (int a = 0; a < 3; ++a) appendF32(geom, f.n[a]);
    for (int f = 0; f < 6; ++f)
        for (int k = 0; k < 4; ++k) {
            appendF32(geom, cubeUvs[k][0]);
            appendF32(geom, cubeUvs[k][1]);
        }
    for (uint16_t f = 0; f < 6; ++f) {
        uint16_t base = uint16_t(f * 4);
        appendU16(geom, base + 0); appendU16(geom, base + 1); appendU16(geom, base + 2);
        appendU16(geom, base + 0); appendU16(geom, base + 2); appendU16(geom, base + 3);
    }

    const float times[3] = { 0.0f, 0.5f, 1.0f };
    const float trans[3][3] = { {0,0,0}, {0,0.15f,0}, {0,0,0} };
    const float rots[3][4] = { {0,0,0,1}, {0,0,0.38f,0.9249f}, {0,0,0,1} };
    for (float t : times) appendF32(geom, t);
    for (const auto& v : trans) for (float f : v) appendF32(geom, f);
    for (const auto& v : rots) for (float f : v) appendF32(geom, f);

    for (int i = 0; i < 24; ++i) {
        float y = 0.0f;
        std::memcpy(&y, geom.data() + i * 12 + 4, 4);
        uint16_t bones[4] = { 0, 0, 0, 0 };
        if (y > 0.0f) { bones[0] = 1; bones[1] = 2; }
        else          { bones[0] = 0; bones[1] = 1; }
        for (uint16_t b : bones) appendU16(geom, b);
    }
    for (int i = 0; i < 24; ++i) {
        float y = 0.0f;
        std::memcpy(&y, geom.data() + i * 12 + 4, 4);
        float weights[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        if (y > 0.0f) { weights[0] = 0.7f; weights[1] = 0.3f; }
        else          { weights[0] = 0.8f; weights[1] = 0.2f; }
        for (float w : weights) appendF32(geom, w);
    }

    static const char* kManifest =
        "# UNIFY rigged example — mesh + skeleton + animation\n"
        "name: \"Rigged Character\"\n"
        "version: 1\n\n"
        "accessor: 0\n  type: float3\n  count: 24\n  offset: 0\n\n"
        "accessor: 1\n  type: float3\n  count: 24\n  offset: 288\n\n"
        "accessor: 2\n  type: float2\n  count: 24\n  offset: 576\n\n"
        "accessor: 3\n  type: uint16\n  count: 36\n  offset: 768\n\n"
        "accessor: 4\n  type: float\n  count: 3\n  offset: 840\n\n"
        "accessor: 5\n  type: float3\n  count: 3\n  offset: 852\n\n"
        "accessor: 6\n  type: float4\n  count: 3\n  offset: 888\n\n"
        "accessor: 7\n  type: uint16x4\n  count: 24\n  offset: 936\n\n"
        "accessor: 8\n  type: float4\n  count: 24\n  offset: 1128\n\n"
        "primitive: 0\n"
        "  topology: triangles\n"
        "  material: 0\n"
        "  indices: 3\n"
        "  attribute: POSITION 0\n"
        "  attribute: NORMAL 1\n"
        "  attribute: TEXCOORD_0 2\n\n"
        "mesh: \"CharacterMesh\"\n  primitive: 0\n\n"
        "node: \"Character\"\n"
        "  translation: 0 0 0\n"
        "  rotation: 0 0 0 1\n"
        "  scale: 1 1 1\n"
        "  mesh: 0\n\n"
        "material: \"Blue Plastic\"\n"
        "  source: \"blue.hlsl\"\n"
        "  param: BaseColor float4 0.1 0.3 0.85 1\n"
        "  param: Roughness float 0.4\n"
        "  param: Metallic float 0.1\n"
        "  bsdf: 0\n    type: diffuse\n    weight: 0.9\n    bind: BaseColor\n"
        "  bsdf: 1\n    type: metal\n    weight: 0.1\n    bind: Metallic\n    bind: Roughness\n\n"
        "joint: 0\n  name: \"Hips\"\n  parent: -1\n"
        "  inverseBind: 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1\n"
        "joint: 1\n  name: \"Spine\"\n  parent: 0\n"
        "  inverseBind: 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1\n"
        "joint: 2\n  name: \"Head\"\n  parent: 1\n"
        "  inverseBind: 1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1\n\n"
        "skin: 0\n  name: \"CharacterSkin\"\n  root: 0\n  joints: 0 1 2\n"
        "  jointsAccessor: 7\n  weightsAccessor: 8\n\n"
        "animation: \"IdleWave\"\n"
        "  sampler: 0\n    time: 4\n    value: 5\n    interpolation: linear\n"
        "  sampler: 1\n    time: 4\n    value: 6\n    interpolation: linear\n"
        "  channel: 0\n    target: 2\n    path: translation\n    sampler: 0\n"
        "  channel: 1\n    target: 2\n    path: rotation\n    sampler: 1\n";

    static const char* kHlsl = R"HLSL(
// UNIFY BSDF material — HLSL style. Stored verbatim, compiled by the target engine.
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
)HLSL";

    if (!writeTextFile(root / "manifest.txt", kManifest)) { err = "failed to write manifest.txt"; return false; }
    if (!writeBytesFile(root / "geometry.bin", geom)) { err = "failed to write geometry.bin"; return false; }
    if (!writeTextFile(root / "materials" / "blue.hlsl", kHlsl)) { err = "failed to write blue.hlsl"; return false; }
    return true;
}

} // namespace unify
