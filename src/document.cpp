// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "unify/unify.h"
#include <fstream>
#include <sstream>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>

namespace unify {
namespace fs = std::filesystem;

static bool readBytes(const fs::path& p, std::vector<uint8_t>& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}
static bool readText(const fs::path& p, std::string& out) {
    std::vector<uint8_t> b;
    if (!readBytes(p, b)) return false;
    out.assign(b.begin(), b.end());
    return true;
}
static bool writeBytes(const fs::path& p, const std::vector<uint8_t>& data) {
    std::ofstream f(p, std::ios::binary);
    if (!f) return false;
    if (!data.empty()) f.write(reinterpret_cast<const char*>(data.data()), std::streamsize(data.size()));
    return bool(f);
}
static bool writeText(const fs::path& p, const std::string& s) {
    std::ofstream f(p, std::ios::binary);
    if (!f) return false;
    f.write(s.data(), std::streamsize(s.size()));
    return bool(f);
}
static const Section* findSection(const std::vector<Section>& sections, uint16_t id) {
    for (const auto& s : sections) if (s.id == id) return &s;
    return nullptr;
}

bool packDirectory(const std::string& dir, const std::string& out, std::string& err) {
    fs::path root(dir);
    std::string manifestText;
    if (!readText(root / "manifest.txt", manifestText)) { err = "missing manifest.txt in " + dir; return false; }

    Document doc;
    if (!parseManifest(manifestText, doc, err)) return false;

    std::vector<uint8_t> geom;
    if (fs::exists(root / "geometry.bin") && !readBytes(root / "geometry.bin", geom)) {
        err = "failed to read geometry.bin"; return false;
    }
    doc.geometryBlob = std::move(geom);

    std::vector<uint8_t> res;
    if (fs::exists(root / "resources.bin") && !readBytes(root / "resources.bin", res)) {
        err = "failed to read resources.bin"; return false;
    }
    doc.resourceBlob = std::move(res);

    // optional Skinning v2 additive section: `skinning.bin` = serializeSkinningV2(...)
    std::vector<uint8_t> skinBlob;
    if (fs::exists(root / "skinning.bin") && readBytes(root / "skinning.bin", skinBlob)) {
        bool ok = false;
        doc.skinningV2 = deserializeSkinningV2(skinBlob, &ok);
        doc.hasSkinningV2 = ok;
    }

    // optional Morph targets additive section: `morph.bin` = serializeMorph(...)
    std::vector<uint8_t> morphBlob;
    if (fs::exists(root / "morph.bin") && readBytes(root / "morph.bin", morphBlob)) {
        bool mOk = false;
        std::string mErr;
        doc.morph = deserializeMorph(morphBlob, &mOk, &mErr);
        if (!mOk) { err = "morph.bin: " + mErr; return false; }
        doc.hasMorph = true;
    }

    for (auto& m : doc.materials) {
        if (m.source.empty()) { err = "material '" + m.name + "' has no source"; return false; }
        fs::path src = root / "materials" / m.source;
        if (!readText(src, m.shaderSource)) {
            err = "missing shader source: " + src.string(); return false;
        }
        std::string genErr;
        if (!generateShaderVariants(m, m.variants, genErr)) {
            err = "shader variant generation failed for '" + m.name + "': " + genErr;
            return false;
        }
    }

    for (auto& r : doc.resources) {
        std::string fn = r.file.empty() ? r.name : r.file;
        if (fn.empty()) { err = "resource '" + r.name + "' has no file"; return false; }
        fs::path tex = root / "textures" / fn;
        std::vector<uint8_t> raw;
        if (!readBytes(tex, raw)) { err = "missing texture: " + tex.string(); return false; }
        std::vector<uint8_t> packed;
        uint32_t format = 1;
        const char* codec = std::getenv("UNIFY_TEX_CODEC");
        bool wantKtx = codec && std::string(codec) == "ktx2";
        std::vector<uint8_t> ktx;
        std::string ext = fs::path(fn).extension().string();
        if (wantKtx && compressTextureToKTX2(raw, ext, ktx) && ktx.size() < raw.size()) {
            packed = std::move(ktx);
            format = 3; // KTX2 / BasisLZ (ETC1S)
        } else {
            compressTextureIfSmaller(raw, packed, format);
        }
        r.data = std::move(packed);
        r.format = format;
    }

    std::string mf = emitManifest(doc);
    std::vector<uint8_t> manifestBytes(mf.begin(), mf.end());
    std::vector<Section> sections;
    sections.push_back({ kSectionManifest, std::move(manifestBytes) });
    sections.push_back({ kSectionGeometry, doc.geometryBlob });
    sections.push_back({ kSectionMaterial, encodeMaterials(doc) });
    sections.push_back({ kSectionResources, encodeResources(doc) });
    sections.push_back({ kSectionSkeleton, encodeSkeleton(doc) });
    sections.push_back({ kSectionAnimation, encodeAnimation(doc) });
    if (doc.hasSkinningV2) sections.push_back({ kSectionSkinning, serializeSkinningV2(doc.skinningV2) });
    if (doc.hasMorph) {
        std::string mErr;
        if (!morphMatchesBasePoseDoc(doc, mErr)) { err = "invalid morph data: " + mErr; return false; }
        std::vector<uint8_t> morphBlob;
        if (!serializeMorphChecked(doc.morph, morphBlob, mErr)) { err = "invalid morph data: " + mErr; return false; }
        sections.push_back({ kSectionMorph, std::move(morphBlob) });
    }
    return writeContainer(out, sections, err);
}

bool unpackContainer(const std::string& in, const std::string& dir, std::string& err) {
    std::vector<Section> sections;
    if (!readContainer(in, sections, err)) return false;

    const Section* sm = findSection(sections, kSectionManifest);
    if (!sm) { err = "missing manifest section"; return false; }
    std::string text(sm->data.begin(), sm->data.end());
    Document doc;
    if (!parseManifest(text, doc, err)) return false;

    const Section* sg = findSection(sections, kSectionGeometry);
    if (sg) doc.geometryBlob = sg->data;
    const Section* sr = findSection(sections, kSectionResources);
    if (sr && !decodeResources(sr->data, doc, err)) return false;
    const Section* st = findSection(sections, kSectionMaterial);
    if (st && !decodeMaterials(st->data, doc, err)) return false;
    const Section* sk = findSection(sections, kSectionSkeleton);
    if (sk && !decodeSkeleton(sk->data, doc, err)) return false;
    const Section* sa = findSection(sections, kSectionAnimation);
    if (sa && !decodeAnimation(sa->data, doc, err)) return false;
    if (const Section* sw = findSection(sections, kSectionSkinning)) {
        bool ok = false;
        doc.skinningV2 = deserializeSkinningV2(sw->data, &ok);
        doc.hasSkinningV2 = ok;
    }
    if (const Section* sm2 = findSection(sections, kSectionMorph)) {
        bool mOk = false;
        std::string mErr;
        doc.morph = deserializeMorph(sm2->data, &mOk, &mErr);
        if (!mOk) { err = "morph section: " + mErr; return false; }
        doc.hasMorph = true;
    }

    // PNG-compressed resources are unpacked with a .png name; keep the manifest in sync.
    for (auto& r : doc.resources) {
        if (r.format != 2) continue;
        auto rename = [](std::string s, const char* ext) {
            size_t dot = s.find_last_of('.');
            return (dot == std::string::npos ? s : s.substr(0, dot)) + ext;
        };
        r.name = rename(r.name, ".png");
        r.file = rename(r.file, ".png");
    }
    for (auto& r : doc.resources) {
        if (r.format != 3) continue;
        auto rename = [](std::string s) {
            size_t dot = s.find_last_of('.');
            return (dot == std::string::npos ? s : s.substr(0, dot)) + ".ktx2";
        };
        r.name = rename(r.name);
        r.file = rename(r.file);
    }

    // validate morph BEFORE writing anything into the unpacked directory
    std::vector<uint8_t> morphBlob;
    if (doc.hasMorph) {
        std::string mErr;
        if (!morphMatchesBasePoseDoc(doc, mErr)) { err = "morph: " + mErr; return false; }
        if (!serializeMorphChecked(doc.morph, morphBlob, mErr)) { err = "morph: " + mErr; return false; }
    }

    // atomic output: stage into a unique sibling dir, then commit with checked rollback
    std::error_code ec;
    fs::path root = fs::path(dir).lexically_normal();
    if (root.empty()) root = ".";
    std::string tag = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    fs::path staging = root; staging += ".unify_unpack_stage_" + tag;
    fs::path backup  = root; backup  += ".unify_unpack_backup_" + tag;
    auto cleanupStaging = [&]() { std::error_code e; fs::remove_all(staging, e); };
    bool hadRoot = fs::exists(root, ec);
    fs::create_directories(staging, ec);
    if (hadRoot) fs::copy(root, staging, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
    fs::create_directories(staging / "materials", ec);
    { std::error_code e; fs::remove(staging / "morph.bin", e); }   // reset; re-add below if present
    { std::error_code e; fs::remove(staging / "skinning.bin", e); }
    { std::error_code e; fs::remove(staging / "resources.bin", e); }
    { std::error_code e; fs::remove_all(staging / "materials", e); fs::remove_all(staging / "textures", e); fs::create_directories(staging / "materials", e); }

    bool ok = true;
    ok = ok && writeText(staging / "manifest.txt", emitManifest(doc));
    ok = ok && writeBytes(staging / "geometry.bin", doc.geometryBlob);
    if (doc.hasSkinningV2) ok = ok && writeBytes(staging / "skinning.bin", serializeSkinningV2(doc.skinningV2));
    if (doc.hasMorph) ok = ok && writeBytes(staging / "morph.bin", morphBlob);
    // no morph in source: leave no stale morph.bin (removed above)
    if (!doc.resourceBlob.empty()) ok = ok && writeBytes(staging / "resources.bin", doc.resourceBlob);
    for (const auto& m : doc.materials) {
        if (m.source.empty()) continue;
        if (!writeText(staging / "materials" / m.source, m.shaderSource)) ok = false;
    }
    if (!doc.resources.empty()) {
        fs::create_directories(staging / "textures", ec);
        for (const auto& r : doc.resources) {
            std::string fn = r.name.empty() ? r.file : r.name;
            if (fn.empty()) continue;
            if (r.format == 2 || r.format == 3) {
                size_t dot = fn.find_last_of('.');
                fn = (dot == std::string::npos ? fn : fn.substr(0, dot)) +
                     (r.format == 2 ? ".png" : ".ktx2");
            }
            if (!writeBytes(staging / "textures" / fn, r.data)) ok = false;
        }
    }
    if (!ok) { cleanupStaging(); err = "failed writing staging"; return false; }

    // commit with checked rollback
    if (hadRoot) { fs::rename(root, backup, ec); if (ec) { cleanupStaging(); err = "unpack commit: " + ec.message(); return false; } }
    fs::rename(staging, root, ec);
    if (ec) {
        std::string msg = ec.message(); bool rollbackOk = true;
        if (hadRoot) { std::error_code e2; fs::rename(backup, root, e2); rollbackOk = !e2; }
        cleanupStaging();
        err = "unpack commit failed: " + msg + (rollbackOk ? "; rolled back" : "; ROLLBACK FAILED, backup at: " + backup.string());
        return false;
    }
    if (hadRoot) { std::error_code e3; fs::remove_all(backup, e3); }
    return true;
}

bool morphMatchesBasePoseDoc(const Document& doc, std::string& err) {
    if (!doc.hasMorph || doc.morph.targets.empty()) return true;
    std::vector<uint32_t> poseCounts;
    for (const auto& p : doc.primitives) {
        for (const auto& a : p.attributes) {
            if (a.semantic == "POSITION" && a.accessor < doc.accessors.size())
                poseCounts.push_back(doc.accessors[a.accessor].count);
        }
    }
    if (poseCounts.empty()) { err = "morph present but no base POSITION accessor"; return false; }
    uint32_t base = poseCounts.front();
    for (uint32_t c : poseCounts) {
        if (c != base) { err = "morph: base POSITION accessor counts differ"; return false; }
    }
    for (size_t i = 0; i < doc.morph.targets.size(); ++i) {
        if (doc.morph.targets[i].vertexCount != base) {
            err = "morph target " + std::to_string(i) + ": vertexCount " +
                  std::to_string(doc.morph.targets[i].vertexCount) + " != base POSITION count " +
                  std::to_string(base);
            return false;
        }
    }
    return true;
}

uint32_t basePositionCount(const Document& doc) {
    for (const auto& p : doc.primitives) {
        for (const auto& a : p.attributes) {
            if (a.semantic == "POSITION" && a.accessor < doc.accessors.size())
                return doc.accessors[a.accessor].count;
        }
    }
    return 0;
}

bool validateDocument(const Document& doc, std::vector<std::string>& errors) {
    errors.clear();
    if (doc.version != kVersion) errors.push_back("unsupported version: " + std::to_string(doc.version));

    for (size_t i = 0; i < doc.accessors.size(); ++i) {
        const auto& a = doc.accessors[i];
        size_t bytes = accessorByteSize(a.type);
        if (bytes == 0) { errors.push_back("accessor " + std::to_string(i) + ": invalid type"); continue; }
        if (a.count == 0) errors.push_back("accessor " + std::to_string(i) + ": zero count");
        if (uint64_t(a.offset) + uint64_t(bytes) * a.count > doc.geometryBlob.size())
            errors.push_back("accessor " + std::to_string(i) + ": out of geometry bounds");
    }
    for (size_t i = 0; i < doc.meshes.size(); ++i) {
        for (uint32_t pi : doc.meshes[i].primitives) {
            if (pi >= doc.primitives.size())
                errors.push_back("mesh " + std::to_string(i) + ": bad primitive " + std::to_string(pi));
        }
    }
    for (size_t i = 0; i < doc.nodes.size(); ++i) {
        if (doc.nodes[i].mesh >= 0 && size_t(doc.nodes[i].mesh) >= doc.meshes.size())
            errors.push_back("node " + std::to_string(i) + ": bad mesh index");
    }
    for (size_t i = 0; i < doc.primitives.size(); ++i) {
        const auto& p = doc.primitives[i];
        if (p.indices >= doc.accessors.size()) {
            errors.push_back("primitive " + std::to_string(i) + ": bad indices accessor");
        } else if (doc.accessors[p.indices].type != AccessorType::UInt16 && doc.accessors[p.indices].type != AccessorType::UInt32) {
            errors.push_back("primitive " + std::to_string(i) + ": indices accessor is not integer");
        }
        if (p.attributes.empty()) errors.push_back("primitive " + std::to_string(i) + ": no attributes");
        for (const auto& a : p.attributes) {
            if (a.accessor >= doc.accessors.size())
                errors.push_back("primitive " + std::to_string(i) + ": bad attribute accessor '" + a.semantic + "'");
        }
        if (!doc.materials.empty() && p.material >= doc.materials.size())
            errors.push_back("primitive " + std::to_string(i) + ": bad material index");
    }
    for (size_t i = 0; i < doc.materials.size(); ++i) {
        const auto& m = doc.materials[i];
        if (m.shaderSource.empty()) errors.push_back("material " + std::to_string(i) + ": empty shader source");
        for (const auto& t : m.textures) {
            if (size_t(t.resource) >= doc.resources.size())
                errors.push_back("material " + std::to_string(i) + ": bad resource index in texture '" + t.name + "'");
        }
        if (m.lobes.empty())
            errors.push_back("material " + std::to_string(i) + ": no BSDF lobes declared");
        for (size_t k = 0; k < m.lobes.size(); ++k) {
            const auto& lobe = m.lobes[k];
            if (uint8_t(lobe.type) < 1 || uint8_t(lobe.type) > uint8_t(BSDFType::Specular))
                errors.push_back("material " + std::to_string(i) + ": lobe " + std::to_string(k) + " bad type");
            if (lobe.weight < 0.0f || lobe.weight > 1.0f)
                errors.push_back("material " + std::to_string(i) + ": lobe " + std::to_string(k) + " weight out of range");
            for (const auto& b : lobe.bindings) {
                bool found = false;
                for (const auto& p : m.params) if (p.name == b) { found = true; break; }
                if (!found) {
                    for (const auto& t : m.textures) if (t.semantic == b || t.name == b) { found = true; break; }
                }
                if (!found)
                    errors.push_back("material " + std::to_string(i) + ": lobe " + std::to_string(k) +
                                     " binds unknown parameter '" + b + "'");
            }
        }
    }
    for (size_t i = 0; i < doc.joints.size(); ++i) {
        if (doc.joints[i].parent != -1 &&
            (doc.joints[i].parent < 0 || size_t(doc.joints[i].parent) >= doc.joints.size()))
            errors.push_back("joint " + std::to_string(i) + ": bad parent");
    }
    for (size_t i = 0; i < doc.skins.size(); ++i) {
        const auto& s = doc.skins[i];
        if (s.root < -1 || s.root >= int(doc.joints.size()))
            errors.push_back("skin " + std::to_string(i) + ": bad root joint");
        for (uint32_t j : s.joints) {
            if (size_t(j) >= doc.joints.size())
                errors.push_back("skin " + std::to_string(i) + ": bad joint index " + std::to_string(j));
        }
        if (s.jointsAccessor != 0xFFFFFFFFu &&
            (s.jointsAccessor >= doc.accessors.size() ||
             doc.accessors[s.jointsAccessor].type != AccessorType::UInt16x4))
            errors.push_back("skin " + std::to_string(i) + ": jointsAccessor must be uint16x4");
        if (s.weightsAccessor != 0xFFFFFFFFu &&
            (s.weightsAccessor >= doc.accessors.size() ||
             doc.accessors[s.weightsAccessor].type != AccessorType::Float4))
            errors.push_back("skin " + std::to_string(i) + ": weightsAccessor must be float4");
    }
    for (size_t i = 0; i < doc.animations.size(); ++i) {
        const auto& a = doc.animations[i];
        for (size_t k = 0; k < a.samplers.size(); ++k) {
            const auto& s = a.samplers[k];
            if (s.timeAccessor >= doc.accessors.size() || s.valueAccessor >= doc.accessors.size()) {
                errors.push_back("animation " + std::to_string(i) + ": sampler " + std::to_string(k) + " bad accessor");
            } else if (doc.accessors[s.timeAccessor].type != AccessorType::Float) {
                errors.push_back("animation " + std::to_string(i) + ": time accessor must be float");
            }
        }
        for (size_t k = 0; k < a.channels.size(); ++k) {
            const auto& c = a.channels[k];
            if (size_t(c.targetJoint) >= doc.joints.size())
                errors.push_back("animation " + std::to_string(i) + ": channel " + std::to_string(k) + " bad joint");
            if (size_t(c.sampler) >= a.samplers.size())
                errors.push_back("animation " + std::to_string(i) + ": channel " + std::to_string(k) + " bad sampler");
        }
    }
    // Skinning v2 validation (kSectionSkinning=7)
    if (doc.hasSkinningV2) {
        const SkinningV2& s = doc.skinningV2;
        uint32_t vc = s.vertexOffsets.empty() ? 0u : uint32_t(s.vertexOffsets.size() - 1);
        if (s.vertexOffsets.empty() || s.vertexOffsets.front() != 0u)
            errors.push_back("skinning-v2: vertexOffsets must start at 0");
        if (!s.vertexOffsets.empty() && s.vertexOffsets.back() != uint32_t(s.influences.size()))
            errors.push_back("skinning-v2: vertexOffsets.back != influences.size");
        for (size_t v = 0; v + 1 < s.vertexOffsets.size(); ++v) {
            uint32_t a = s.vertexOffsets[v], b = s.vertexOffsets[v + 1];
            if (a > b || b > s.influences.size()) { errors.push_back("skinning-v2: vertex " + std::to_string(v) + " bad offsets"); continue; }
            double sum = 0.0; float lastW = 1e30f; bool sorted = true;
            for (uint32_t i = a; i < b; ++i) {
                const SkinningInfluence& inf = s.influences[i];
                if (inf.joint >= s.jointCount) errors.push_back("skinning-v2: vertex " + std::to_string(v) + " joint out of range");
                if (!std::isfinite(inf.weight) || inf.weight < 0.0f) errors.push_back("skinning-v2: vertex " + std::to_string(v) + " bad weight");
                sum += inf.weight;
                if (inf.weight > lastW + 1e-6f) sorted = false;
                lastW = inf.weight;
            }
            if (std::fabs(sum - 1.0) > 1e-4 && b > a) errors.push_back("skinning-v2: vertex " + std::to_string(v) + " weights not normalized");
            if (!sorted) errors.push_back("skinning-v2: vertex " + std::to_string(v) + " not sorted");
            if (s.maxInfluences != 0 && (b - a) > s.maxInfluences) errors.push_back("skinning-v2: vertex " + std::to_string(v) + " exceeds maxInfluences");
        }
        (void)vc;
    }
    // Morph targets (kSectionMorph=8)
    if (doc.hasMorph) {
        std::string mErr;
        if (!validateMorph(doc.morph, mErr)) errors.push_back("morph: " + mErr);
        { std::string bErr; if (!morphMatchesBasePoseDoc(doc, bErr)) errors.push_back(bErr); }
    }
    return errors.empty();
}

} // namespace unify
