// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "unify/unify.h"
#include "unify/sdk.h"
#include "unify/shader_compile.h"
#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <fstream>
#include <cstring>

static bool getSection(const std::vector<unify::Section>& secs, uint16_t id, std::vector<uint8_t>& out) {
    for (const auto& s : secs) {
        if (s.id == id) { out = s.data; return true; }
    }
    return false;
}

static bool loadDocument(const std::string& path, unify::Document& doc,
                         std::vector<unify::Section>& secs, std::string& err) {
    if (!unify::readContainer(path, secs, err)) return false;
    std::vector<uint8_t> mf;
    if (!getSection(secs, unify::kSectionManifest, mf)) { err = "missing manifest section"; return false; }
    std::string text(mf.begin(), mf.end());
    if (!unify::parseManifest(text, doc, err)) return false;
    std::vector<uint8_t> tmp;
    if (getSection(secs, unify::kSectionGeometry, tmp)) doc.geometryBlob = tmp;
    if (getSection(secs, unify::kSectionResources, tmp)) doc.resourceBlob = tmp;
    if (getSection(secs, unify::kSectionMaterial, tmp) && !unify::decodeMaterials(tmp, doc, err)) return false;
    if (getSection(secs, unify::kSectionSkinning, tmp)) {
        bool ok = false;
        doc.skinningV2 = unify::deserializeSkinningV2(tmp, &ok);
        doc.hasSkinningV2 = ok;
    }
    if (getSection(secs, unify::kSectionMorph, tmp)) {
        bool mOk = false;
        std::string mErr;
        doc.morph = unify::deserializeMorph(tmp, &mOk, &mErr);
        if (!mOk) { err = "morph section: " + mErr; return false; }
        doc.hasMorph = true;
    }
    return true;
}

static void usage(const char* exe) {
    std::cout
        << "UNIFY v1 — unified asset exchange (C++17)\n"
        << "Usage:\n"
        << "  " << exe << " example <dir>            generate example project\n"
        << "  " << exe << " example-rig <dir>        generate rigged (skeleton+animation) example\n"
        << "  " << exe << " pack <dir> <out.unify>   pack directory into container\n"
        << "  " << exe << " unpack <in.unify> <dir>  unpack container to directory\n"
        << "  " << exe << " validate <file>          validate container and structure\n"
        << "  " << exe << " info <file>              print container summary\n"
        << "  " << exe << " shaders <file> [dir]     list/export generated shader variants\n"
        << "  " << exe << " skin-upgrade <in> <out> [N] [lbs|dqs] [f32|u16]  rebuild SkinningV2\n"
        << "  " << exe << " morph <file>             list morph targets (kSectionMorph=8)\n"
        << "  " << exe << " shader-check <file> [dxc]  validate HLSL variants via external DXC (optional)\n"
        << "  " << exe << " shader-spirv <file> <outdir> [dxc]  emit optional SPIR-V sidecars (needs DXC)\n";
}

int main(int argc, char** argv) {
    if (argc < 2) { usage(argv[0]); return 1; }
    std::string cmd = argv[1];
    std::string err;

    if (cmd == "example") {
        if (argc < 3) { usage(argv[0]); return 1; }
        if (!unify::generateExample(argv[2], err)) { std::cerr << "ERROR " << err << "\n"; return 1; }
        std::cout << "generated example at " << argv[2] << "\n";
        return 0;
    }

    if (cmd == "example-rig") {
        if (argc < 3) { usage(argv[0]); return 1; }
        if (!unify::generateRiggedExample(argv[2], err)) { std::cerr << "ERROR " << err << "\n"; return 1; }
        std::cout << "generated rigged example at " << argv[2] << "\n";
        return 0;
    }

    if (cmd == "pack") {
        if (argc < 4) { usage(argv[0]); return 1; }
        if (!unify::packDirectory(argv[2], argv[3], err)) { std::cerr << "ERROR " << err << "\n"; return 1; }
        std::cout << "packed -> " << argv[3] << "\n";
        return 0;
    }

    if (cmd == "unpack") {
        if (argc < 4) { usage(argv[0]); return 1; }
        if (!unify::unpackContainer(argv[2], argv[3], err)) { std::cerr << "ERROR " << err << "\n"; return 1; }
        std::cout << "unpacked -> " << argv[3] << "\n";
        return 0;
    }

    if (cmd == "skin-upgrade") {
        // unify skin-upgrade <in.unify> <out.unify> [N] [lbs|dqs] [f32|u16]
        if (argc < 4) { usage(argv[0]); return 1; }
        std::string serr;
        unify::Document doc = unify::sdk::load(argv[2], serr);
        if (!serr.empty()) { std::cerr << "ERROR " << serr << "\n"; return 1; }
        // derive per-vertex influences from v1 4-bone accessors OR existing v2
        unify::SkinningV2 v2;
        if (doc.hasSkinningV2) v2 = doc.skinningV2;
        uint32_t N = argc >= 5 ? uint32_t(std::stoul(argv[4])) : 4;
        unify::SkinningMode mode = (argc >= 6 && std::string(argv[5]) == "dqs") ? unify::SkinningMode::DQS : unify::SkinningMode::LBS;
        unify::WeightFormat fmt = (argc >= 7 && std::string(argv[6]) == "u16") ? unify::WeightFormat::UInt16 : unify::WeightFormat::Float32;
        // normalize/trim existing v2 influences
        std::vector<std::vector<unify::SkinningInfluence>> pv;
        uint32_t vc = v2.vertexOffsets.empty() ? 0u : uint32_t(v2.vertexOffsets.size() - 1);
        pv.reserve(vc);
        // ---- v1 -> v2 conversion: kSectionSkeleton Skin uint16x4 + float4 accessors ----
        if (pv.empty() && !doc.hasSkinningV2 && !doc.skins.empty()) {
            const unify::Skin& sk = doc.skins.front();
            const auto& geo = doc.geometryBlob;
            auto rd16 = [&](uint32_t accIdx, uint32_t v, int k) -> uint16_t {
                if (accIdx == 0xFFFFFFFFu || accIdx >= doc.accessors.size()) return 0;
                const unify::Accessor& a = doc.accessors[accIdx];
                size_t off = a.offset + size_t(v) * 8 + size_t(k) * 2;
                if (off + 2 > geo.size()) return 0;
                uint16_t x; std::memcpy(&x, geo.data() + off, 2); return x;
            };
            auto rdf = [&](uint32_t accIdx, uint32_t v, int k) -> float {
                if (accIdx == 0xFFFFFFFFu || accIdx >= doc.accessors.size()) return 0.0f;
                const unify::Accessor& a = doc.accessors[accIdx];
                size_t off = a.offset + size_t(v) * 16 + size_t(k) * 4;
                if (off + 4 > geo.size()) return 0.0f;
                float x; std::memcpy(&x, geo.data() + off, 4); return x;
            };
            // count vertices from jointsAccessor
            uint32_t nv = 0;
            if (sk.jointsAccessor != 0xFFFFFFFFu && sk.jointsAccessor < doc.accessors.size())
                nv = doc.accessors[sk.jointsAccessor].count;
            for (uint32_t v = 0; v < nv; ++v) {
                std::vector<unify::SkinningInfluence> in;
                for (int k = 0; k < 4; ++k) {
                    float w = rdf(sk.weightsAccessor, v, k);
                    uint16_t j = rd16(sk.jointsAccessor, v, k);
                    if (w > 0.0f) in.push_back({ j, w });
                }
                pv.push_back(std::move(in));
            }
            v2.jointCount = uint32_t(doc.joints.size());
            vc = nv;
        }
        if (doc.hasSkinningV2) for (uint32_t v = 0; v < vc; ++v) {
            std::vector<unify::SkinningInfluence> in;
            for (uint32_t i = v2.vertexOffsets[v]; i < v2.vertexOffsets[v + 1]; ++i) in.push_back(v2.influences[i]);
            pv.push_back(std::move(in));
        }
        if (!pv.empty()) {
            v2 = unify::buildSkinningV2(pv, v2.jointCount ? v2.jointCount : uint32_t(doc.joints.size()), N, mode, fmt, nullptr);
            doc.skinningV2 = v2; doc.hasSkinningV2 = true;
            if (!unify::sdk::save(doc, argv[3], serr)) { std::cerr << "ERROR " << serr << "\n"; return 1; }
            std::cout << "skin-upgrade -> " << argv[3] << " (N=" << N << (mode == unify::SkinningMode::DQS ? " dqs" : " lbs") << (fmt == unify::WeightFormat::UInt16 ? " u16" : " f32") << ")\n";
            return 0;
        }
        std::cerr << "ERROR no SkinningV2 to upgrade; author kSectionSkinning=7 first\n"; return 1;
    }

    if (cmd == "validate") {
        if (argc < 3) { usage(argv[0]); return 1; }
        unify::Document doc;
        std::vector<unify::Section> secs;
        if (!loadDocument(argv[2], doc, secs, err)) { std::cerr << "ERROR " << err << "\n"; return 1; }
        std::vector<std::string> errors;
        bool ok = unify::validateDocument(doc, errors);
        for (const auto& e : errors) std::cerr << "[ERROR] " << e << "\n";
        for (size_t i = 0; i < doc.materials.size(); ++i) {
            if (doc.materials[i].shaderSource.find("EvaluateSurface") == std::string::npos)
                std::cout << "[WARN] material " << i << ": no EvaluateSurface entry\n";
        }
        std::cout << (ok ? "VALID" : "INVALID") << " — " << argv[2] << "\n";
        return ok ? 0 : 1;
    }

    if (cmd == "shaders") {
        if (argc < 3) { usage(argv[0]); return 1; }
        unify::Document doc;
        std::vector<unify::Section> secs;
        if (!loadDocument(argv[2], doc, secs, err)) { std::cerr << "ERROR " << err << "\n"; return 1; }
        std::string outDir = argc >= 4 ? argv[3] : "";
        for (size_t i = 0; i < doc.materials.size(); ++i) {
            const auto& m = doc.materials[i];
            std::cout << "material[" << i << "] " << m.name
                      << ": " << m.variants.size() << " variants\n";
            for (const auto& v : m.variants) {
                std::cout << "  " << v.name << " path="
                          << (v.path == unify::ShaderPath::Raster ? "raster" : "raytrace")
                          << " mask=0x" << std::hex << v.lobeMask << std::dec
                          << " bytes=" << v.source.size() << "\n";
                if (!outDir.empty()) {
                    std::filesystem::path p(outDir);
                    std::error_code ec;
                    std::filesystem::create_directories(p, ec);
                    std::ofstream f(p / (m.name + "_" + v.name + ".hlsl"), std::ios::binary);
                    f.write(v.source.data(), std::streamsize(v.source.size()));
                }
            }
        }
        return 0;
    }

    if (cmd == "morph") {
        if (argc < 3) { usage(argv[0]); return 1; }
        unify::Document doc;
        std::vector<unify::Section> secs;
        if (!loadDocument(argv[2], doc, secs, err)) { std::cerr << "ERROR " << err << "\n"; return 1; }
        if (!doc.hasMorph) { std::cout << "no morph targets\n"; return 0; }
        std::cout << "morph targets: " << doc.morph.targets.size() << "\n";
        for (size_t i = 0; i < doc.morph.targets.size(); ++i) {
            const auto& t = doc.morph.targets[i];
            std::cout << "  morph[" << i << "]: " << t.name
                      << ", verts=" << t.vertexCount
                      << ", pos=" << ((t.channels & unify::kMorphPosition) ? 1 : 0)
                      << ", nrm=" << ((t.channels & unify::kMorphNormal) ? 1 : 0)
                      << ", tan=" << ((t.channels & unify::kMorphTangent) ? 1 : 0) << "\n";
        }
        return 0;
    }

    if (cmd == "shader-check") {
        if (argc < 3) { usage(argv[0]); return 1; }
        unify::Document doc; std::vector<unify::Section> secs;
        if (!loadDocument(argv[2], doc, secs, err)) { std::cerr << "ERROR " << err << "\n"; return 1; }
        std::string dxc = argc >= 4 ? argv[3] : "";
        std::string dErr;
        if (!unify::dxcAvailable(dxc, dErr)) { std::cerr << "ERROR " << dErr << "\n"; return 1; }
        bool allOk = true;
        for (size_t i = 0; i < doc.materials.size(); ++i) {
            const auto& m = doc.materials[i];
            for (const auto& v : m.variants) {
                std::string cErr;
                if (!unify::checkVariantCompiles(v, dxc, cErr)) {
                    std::cerr << "[ERROR] material " << i << " '" << m.name << "' variant " << v.name << ": " << cErr << "\n";
                    allOk = false;
                } else {
                    std::cout << "[OK] material " << i << " '" << m.name << "' variant " << v.name << "\n";
                }
            }
        }
        std::cout << (allOk ? "SHADER-CHECK OK" : "SHADER-CHECK FAILED") << "\n";
        return allOk ? 0 : 1;
    }

    if (cmd == "shader-spirv") {
        if (argc < 4) { usage(argv[0]); return 1; }
        unify::Document doc; std::vector<unify::Section> secs;
        if (!loadDocument(argv[2], doc, secs, err)) { std::cerr << "ERROR " << err << "\n"; return 1; }
        std::string dxc = argc >= 5 ? argv[4] : "";
        std::string dErr;
        if (!unify::dxcAvailable(dxc, dErr)) { std::cerr << "ERROR " << dErr << "\n"; return 1; }
        std::filesystem::path outDir(argv[3]);
        std::error_code ec; std::filesystem::create_directories(outDir, ec);
        bool allOk = true;
        for (size_t i = 0; i < doc.materials.size(); ++i) {
            const auto& m = doc.materials[i];
            for (const auto& v : m.variants) {
                std::vector<uint8_t> spv; std::string cErr;
                if (!unify::compileVariantSPIRV(v, dxc, spv, cErr)) {
                    std::cerr << "[ERROR] material " << i << " variant " << v.name << ": " << cErr << "\n";
                    allOk = false; continue;
                }
                std::ofstream f(outDir / (m.name + "_" + v.name + ".spv"), std::ios::binary);
                f.write(reinterpret_cast<const char*>(spv.data()), std::streamsize(spv.size()));
            }
        }
        std::cout << (allOk ? "SPIR-V sidecars written -> " : "SPIR-V partially failed -> ") << outDir.string() << "\n";
        return allOk ? 0 : 1;
    }

    if (cmd == "info") {
        if (argc < 3) { usage(argv[0]); return 1; }
        unify::Document doc;
        std::vector<unify::Section> secs;
        if (!loadDocument(argv[2], doc, secs, err)) { std::cerr << "ERROR " << err << "\n"; return 1; }
        std::cout
            << "UNIFY v" << doc.version << "\n"
            << "  name: " << doc.name << "\n"
            << "  sections: " << secs.size() << "\n";
        for (const auto& s : secs)
            std::cout << "    " << s.id << ": " << s.data.size() << " bytes\n";
        std::cout
            << "  nodes: " << doc.nodes.size()
            << ", meshes: " << doc.meshes.size()
            << ", primitives: " << doc.primitives.size()
            << ", accessors: " << doc.accessors.size()
            << ", materials: " << doc.materials.size()
            << ", joints: " << doc.joints.size()
            << ", skins: " << doc.skins.size()
            << ", animations: " << doc.animations.size()
            << ", resources: " << doc.resources.size()
            << ", morph: " << (doc.hasMorph ? doc.morph.targets.size() : size_t(0))
            << (doc.hasSkinningV2 ? ", skinningV2: yes" : "") << "\n"
            << "  geometry: " << doc.geometryBlob.size() << " bytes"
            << ", resources: " << doc.resourceBlob.size() << " bytes\n";
        for (size_t i = 0; i < doc.materials.size(); ++i)
            std::cout << "  material[" << i << "]: " << doc.materials[i].name
                      << ", params=" << doc.materials[i].params.size()
                      << ", lobes=" << doc.materials[i].lobes.size()
                      << ", variants=" << doc.materials[i].variants.size()
                      << ", hlsl=" << doc.materials[i].shaderSource.size() << " bytes\n";
        return 0;
    }

    usage(argv[0]);
    return 1;
}
