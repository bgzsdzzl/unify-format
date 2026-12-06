// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "unify/sdk.h"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace unify {
namespace sdk {

static const Section* findSection(const std::vector<Section>& secs, uint16_t id) {
    for (const auto& s : secs) if (s.id == id) return &s;
    return nullptr;
}

Document load(const std::string& path, std::string& err) {
    Document doc;
    std::vector<Section> secs;
    if (!readContainer(path, secs, err)) return doc;

    const Section* sm = findSection(secs, kSectionManifest);
    if (!sm) { err = "missing manifest section"; return doc; }
    std::string text(sm->data.begin(), sm->data.end());
    if (!parseManifest(text, doc, err)) return doc;

    if (const Section* s = findSection(secs, kSectionGeometry)) doc.geometryBlob = s->data;
    {
        const Section* s = findSection(secs, kSectionMaterial);
        if (s && !decodeMaterials(s->data, doc, err)) return doc;
    }
    {
        const Section* s = findSection(secs, kSectionSkeleton);
        if (s && !decodeSkeleton(s->data, doc, err)) return doc;
    }
    {
        const Section* s = findSection(secs, kSectionAnimation);
        if (s && !decodeAnimation(s->data, doc, err)) return doc;
    }
    {
        const Section* s = findSection(secs, kSectionResources);
        if (s && !decodeResources(s->data, doc, err)) return doc;
    }
    if (const Section* s = findSection(secs, kSectionSkinning)) {
        bool ok = false;
        doc.skinningV2 = deserializeSkinningV2(s->data, &ok);
        doc.hasSkinningV2 = ok;
    }
    if (const Section* s = findSection(secs, kSectionMorph)) {
        bool ok = false;
        std::string mErr;
        doc.morph = deserializeMorph(s->data, &ok, &mErr);
        if (!ok) err = "morph section: " + mErr;
        doc.hasMorph = ok;
    }
    return doc;
}

bool save(const Document& doc, const std::string& path, std::string& err) {
    std::string mf = emitManifest(doc);
    std::vector<Section> secs;
    secs.push_back({ kSectionManifest, std::vector<uint8_t>(mf.begin(), mf.end()) });
    secs.push_back({ kSectionGeometry, doc.geometryBlob });
    secs.push_back({ kSectionMaterial, encodeMaterials(doc) });
    secs.push_back({ kSectionResources, encodeResources(doc) });
    secs.push_back({ kSectionSkeleton, encodeSkeleton(doc) });
    secs.push_back({ kSectionAnimation, encodeAnimation(doc) });
    if (doc.hasSkinningV2) secs.push_back({ kSectionSkinning, serializeSkinningV2(doc.skinningV2) });
    if (doc.hasMorph) {
        std::string mErr;
        if (!morphMatchesBasePoseDoc(doc, mErr)) { err = "invalid morph data: " + mErr; return false; }
        std::vector<uint8_t> morphBlob;
        if (!serializeMorphChecked(doc.morph, morphBlob, mErr)) { err = "invalid morph data: " + mErr; return false; }
        secs.push_back({ kSectionMorph, std::move(morphBlob) });
    }
    return writeContainer(path, secs, err);
}

bool validate(const Document& doc, std::vector<std::string>& errors) {
    return validateDocument(doc, errors);
}

// ---------- Accessor helpers ----------
size_t accessorElementCount(AccessorType type) {
    switch (type) {
    case AccessorType::Float: return 1;
    case AccessorType::Float2: return 2;
    case AccessorType::Float3: return 3;
    case AccessorType::Float4: return 4;
    case AccessorType::UInt16x4: return 4;
    default: return 1;
    }
}

bool readAccessorFloats(const Document& doc, uint32_t accessor,
                        std::vector<float>& out, std::string& err) {
    out.clear();
    if (accessor >= doc.accessors.size()) { err = "accessor index out of range"; return false; }
    const auto& a = doc.accessors[accessor];
    if (a.type != AccessorType::Float && a.type != AccessorType::Float2 &&
        a.type != AccessorType::Float3 && a.type != AccessorType::Float4) {
        err = "accessor is not float type"; return false;
    }
    size_t n = accessorElementCount(a.type);
    size_t bytes = n * 4;
    if (uint64_t(a.offset) + uint64_t(bytes) * a.count > doc.geometryBlob.size()) {
        err = "accessor out of geometry bounds"; return false;
    }
    out.reserve(a.count * n);
    for (uint32_t i = 0; i < a.count; ++i) {
        const uint8_t* p = doc.geometryBlob.data() + a.offset + i * bytes;
        for (size_t k = 0; k < n; ++k) {
            uint32_t bits = uint32_t(p[k*4]) | (uint32_t(p[k*4+1]) << 8) |
                            (uint32_t(p[k*4+2]) << 16) | (uint32_t(p[k*4+3]) << 24);
            float f;
            std::memcpy(&f, &bits, 4);
            out.push_back(f);
        }
    }
    return true;
}

bool readAccessorU16(const Document& doc, uint32_t accessor,
                     std::vector<uint16_t>& out, std::string& err) {
    out.clear();
    if (accessor >= doc.accessors.size()) { err = "accessor index out of range"; return false; }
    const auto& a = doc.accessors[accessor];
    size_t n = (a.type == AccessorType::UInt16x4) ? 4 : 1;
    if (a.type != AccessorType::UInt16 && a.type != AccessorType::UInt16x4) {
        err = "accessor is not uint16 type"; return false;
    }
    size_t bytes = n * 2;
    if (uint64_t(a.offset) + uint64_t(bytes) * a.count > doc.geometryBlob.size()) {
        err = "accessor out of geometry bounds"; return false;
    }
    for (uint32_t i = 0; i < a.count; ++i) {
        const uint8_t* p = doc.geometryBlob.data() + a.offset + i * bytes;
        for (size_t k = 0; k < n; ++k)
            out.push_back(uint16_t(p[k*2]) | uint16_t(uint16_t(p[k*2+1]) << 8));
    }
    return true;
}

static void appendF32(std::vector<uint8_t>& b, float f) {
    uint32_t u; std::memcpy(&u, &f, 4);
    for (int i = 0; i < 4; ++i) b.push_back(uint8_t((u >> (i*8)) & 0xFF));
}
static void appendU16(std::vector<uint8_t>& b, uint16_t v) {
    b.push_back(uint8_t(v & 0xFF));
    b.push_back(uint8_t((v >> 8) & 0xFF));
}

uint32_t addAccessorFloats(Document& doc, AccessorType type,
                           const std::vector<float>& values) {
    size_t n = accessorElementCount(type);
    uint32_t idx = uint32_t(doc.accessors.size());
    Accessor a;
    a.type = type;
    a.count = uint32_t(values.size() / n);
    a.offset = uint32_t(doc.geometryBlob.size());
    doc.accessors.push_back(a);
    for (float f : values) appendF32(doc.geometryBlob, f);
    return idx;
}

uint32_t addAccessorU16(Document& doc, const std::vector<uint16_t>& values) {
    uint32_t idx = uint32_t(doc.accessors.size());
    Accessor a;
    a.type = AccessorType::UInt16;
    a.count = uint32_t(values.size());
    a.offset = uint32_t(doc.geometryBlob.size());
    doc.accessors.push_back(a);
    for (uint16_t v : values) appendU16(doc.geometryBlob, v);
    return idx;
}

// ---------- Directory adapter (default) ----------
class DirectoryAdapter : public IAssetAdapter {
public:
    std::string id() const override { return "unify.directory"; }
    bool canExport(const std::string& src) const override {
        namespace fs = std::filesystem;
        std::error_code ec;
        return fs::is_directory(src, ec) && fs::exists(fs::path(src) / "manifest.txt", ec);
    }
    bool canImport(const std::string& dst) const override {
        namespace fs = std::filesystem;
        std::error_code ec;
        return fs::is_directory(dst, ec) || !fs::exists(fs::path(dst), ec);
    }
    bool exportAsset(const std::string& src, ExportContext& ctx) override {
        std::string tmp;
        if (!packDirectory(src, tmp, ctx.err)) return false;
        // packDirectory wrote a container; load it back into the Document
        Document tmpDoc = load(tmp, ctx.err);
        if (!ctx.err.empty()) return false;
        ctx.doc = std::move(tmpDoc);
        std::error_code ec;
        std::filesystem::remove(tmp, ec);
        return true;
    }
    bool importAsset(const std::string& dst, ImportContext& ctx) override {
        return writeDocumentToDirectory(ctx.doc, dst, ctx.err);
    }

private:
    static inline int s_seq = 0;   // unique per-import staging/backup tag
    // Atomic, no partial/mixed output: validate first; write to a staging dir;
    // commit (dest->backup, staging->dest) with rollback; no stale morph.bin.
    static bool putFile(const std::filesystem::path& p, const void* data, size_t n) {
        std::error_code ec;
        if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path(), ec);
        std::ofstream f(p, std::ios::binary);
        if (!f) return false;
        if (n) f.write(reinterpret_cast<const char*>(data), std::streamsize(n));
        f.flush();
        return bool(f);
    }
    // path containment: reject absolute + parent-traversal; resolved target must stay under root
    static bool safeRelPath(const std::filesystem::path& rel, std::string& err) {
        if (rel.is_absolute()) { err = "absolute path not allowed"; return false; }
        for (const auto& c : rel) { if (c == "..") { err = "parent-traversal not allowed"; return false; } }
        return true;
    }
    static bool safeJoin(const std::filesystem::path& root, const std::filesystem::path& rel,
                         std::filesystem::path& out, std::string& err) {
        if (!safeRelPath(rel, err)) return false;
        namespace fs = std::filesystem;
        std::error_code ec;
        fs::path normRoot = fs::weakly_canonical(root, ec);
        if (normRoot.empty()) normRoot = root.lexically_normal();
        fs::path normJoined = fs::weakly_canonical(normRoot / rel, ec);
        if (normJoined.empty()) normJoined = (normRoot / rel).lexically_normal();
        std::string rs = normRoot.string(), js = normJoined.string();
        if (js != rs && js.rfind(rs + "/", 0) != 0 && js.rfind(rs + "\\", 0) != 0) {
            err = "path escapes output directory"; return false;
        }
        out = normJoined; return true;
    }

    static bool writeDocumentToDirectory(const Document& doc, const std::string& dir,
                                         std::string& err) {
        namespace fs = std::filesystem;
        std::error_code ec;

        // 1) validate everything BEFORE touching the destination
        std::vector<uint8_t> morphBlob;
        if (doc.hasMorph) {
            std::string mErr;
            if (!morphMatchesBasePoseDoc(doc, mErr)) { err = "invalid morph data: " + mErr; return false; }
            if (!serializeMorphChecked(doc.morph, morphBlob, mErr)) { err = "invalid morph data: " + mErr; return false; }
        }
        std::vector<uint8_t> skinningBlob;
        if (doc.hasSkinningV2) skinningBlob = serializeSkinningV2(doc.skinningV2);
        std::string mf = emitManifest(doc);

        // normalize destination (strip trailing separators); unique sibling staging+backup (same filesystem)
        fs::path dest = fs::path(dir).lexically_normal();
        if (dest.empty()) dest = ".";
        std::string tag = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "_" + std::to_string(++s_seq);
        fs::path staging = dest; staging += ".unify_stage_" + tag;
        fs::path backup  = dest; backup  += ".unify_backup_" + tag;
        auto cleanupStaging = [&]() { std::error_code e; fs::remove_all(staging, e); };
        bool hadDest = fs::exists(dest, ec);

        // 2) stage: copy existing dest first (preserve user files not generated), then apply generated
        fs::create_directories(staging, ec);
        if (hadDest) fs::copy(dest, staging, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
        // clear stale generated outputs we own when not emitting / before re-emit
        { std::error_code e; fs::remove(staging / "morph.bin", e); }
        { std::error_code e; fs::remove(staging / "skinning.bin", e); }
        { std::error_code e; fs::remove(staging / "resources.bin", e); }
        { std::error_code e; fs::remove_all(staging / "materials", e); }
        { std::error_code e; fs::remove_all(staging / "textures", e); }

        bool ok = true;
        ok = ok && putFile(staging / "manifest.txt", mf.data(), mf.size());
        ok = ok && putFile(staging / "geometry.bin", doc.geometryBlob.data(), doc.geometryBlob.size());
        if (doc.hasMorph) ok = ok && putFile(staging / "morph.bin", morphBlob.data(), morphBlob.size());
        if (doc.hasSkinningV2) ok = ok && putFile(staging / "skinning.bin", skinningBlob.data(), skinningBlob.size());
        if (!doc.resourceBlob.empty()) ok = ok && putFile(staging / "resources.bin", doc.resourceBlob.data(), doc.resourceBlob.size());
        fs::create_directories(staging / "materials", ec);
        for (const auto& m : doc.materials) {
            if (m.source.empty()) continue;
            fs::path target;
            std::string jErr;
            if (!safeJoin(staging / "materials", m.source, target, jErr)) { cleanupStaging(); err = jErr; return false; }
            ok = ok && putFile(target, m.shaderSource.data(), m.shaderSource.size());
        }
        if (!doc.resources.empty()) {
            fs::create_directories(staging / "textures", ec);
            for (const auto& r : doc.resources) {
                std::string fn = r.format == 2 ? r.name : r.file;
                if (fn.empty()) fn = r.name;
                fs::path target;
                std::string jErr;
                if (!safeJoin(staging / "textures", fn, target, jErr)) { cleanupStaging(); err = jErr; return false; }
                ok = ok && putFile(target, r.data.data(), r.data.size());
            }
        }
        if (!ok) { cleanupStaging(); err = "failed writing staging"; return false; }

        // 3) commit with CHECKED rollback; preserve backup on failure + report recovery
        if (hadDest) {
            fs::rename(dest, backup, ec);
            if (ec) { cleanupStaging(); err = "commit: cannot move existing dest aside: " + ec.message(); return false; }
        }
        fs::rename(staging, dest, ec);
        if (ec) {
            std::string msg = ec.message();
            bool rollbackOk = true;
            if (hadDest) { std::error_code e2; fs::rename(backup, dest, e2); rollbackOk = !e2; }
            cleanupStaging();
            err = "commit failed: " + msg + (rollbackOk ? "; rolled back"
                    : "; ROLLBACK FAILED, prior output preserved at backup: " + backup.string());
            return false;
        }
        if (hadDest) { std::error_code e3; fs::remove_all(backup, e3); }
        return true;
    }
};

std::shared_ptr<IAssetAdapter> makeDirectoryAdapter() {
    return std::make_shared<DirectoryAdapter>();
}

// ---------- Pipeline ----------
void Pipeline::addAdapter(std::shared_ptr<IAssetAdapter> adapter) {
    adapters_.push_back(std::move(adapter));
}

bool Pipeline::convert(const std::string& src, const std::string& dst, std::string& err) {
    std::string lowerSrc = src, lowerDst = dst;
    std::transform(lowerSrc.begin(), lowerSrc.end(), lowerSrc.begin(), ::tolower);
    std::transform(lowerDst.begin(), lowerDst.end(), lowerDst.begin(), ::tolower);

    const bool srcIsUnify = lowerSrc.size() >= 6 &&
        lowerSrc.compare(lowerSrc.size() - 6, 6, ".unify") == 0;
    const bool dstIsUnify = lowerDst.size() >= 6 &&
        lowerDst.compare(lowerDst.size() - 6, 6, ".unify") == 0;

    if (!srcIsUnify && dstIsUnify) {
        // export: src (custom) -> .unify
        for (auto& a : adapters_) {
            if (!a || !a->canExport(src)) continue;
            Document doc;
            ExportContext ctx{ doc, err, src };
            if (!a->exportAsset(src, ctx)) return false;
            std::vector<std::string> errors;
            if (!validateDocument(doc, errors)) {
                err = "exported document is invalid";
                for (auto& e : errors) err += "\n  " + e;
                return false;
            }
            return save(doc, dst, err);
        }
        err = "no adapter can export " + src;
        return false;
    }

    if (srcIsUnify && !dstIsUnify) {
        // import: .unify -> dst (custom)
        Document doc = load(src, err);
        if (!err.empty()) return false;
        ImportContext ctx{ doc, err, dst };
        for (auto& a : adapters_) {
            if (!a || !a->canImport(dst)) continue;
            return a->importAsset(dst, ctx);
        }
        err = "no adapter can import into " + dst;
        return false;
    }

    err = "unsupported conversion direction";
    return false;
}

} // namespace sdk
} // namespace unify
