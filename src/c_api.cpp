// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#define UNIFY_C_BUILD 1
#include "unify/c_api.h"
#include "unify/unify.h"
#include "unify/sdk.h"
#include "unify/shader_compile.h"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

constexpr uint16_t kAbiVersion = 1;

void copyOut(char* buf, int cap, const std::string& s) {
    if (!buf || cap <= 0) return;
    size_t n = s.size();
    if (n > size_t(cap - 1)) n = size_t(cap - 1);
    std::memcpy(buf, s.data(), n);
    buf[n] = '\0';
}

void clearOut(char* buf, int cap) { if (buf && cap > 0) buf[0] = '\0'; }

std::string jsonEscape(const std::string& s) {
    std::string o; o.reserve(s.size() + 2);
    for (char c : s) {
        switch (c) {
        case '"': o += "\\\""; break;
        case '\\': o += "\\\\"; break;
        case '\n': o += "\\n"; break;
        case '\r': o += "\\r"; break;
        case '\t': o += "\\t"; break;
        default:
            if (uint8_t(c) < 0x20) { char tmp[8]; std::snprintf(tmp, sizeof(tmp), "\\u%04x", c); o += tmp; }
            else o += c;
        }
    }
    return o;
}

// Load container + document (container CRC/version + manifest + binary sections).
bool loadDocAndSections(const char* path, unify::Document& doc,
                        std::vector<unify::Section>& secs, std::string& err) {
    if (!unify::readContainer(path, secs, err)) return false;
    auto find = [&](uint16_t id) -> const unify::Section* {
        for (const auto& s : secs) if (s.id == id) return &s;
        return nullptr;
    };
    const unify::Section* sm = find(unify::kSectionManifest);
    if (!sm) { err = "missing manifest section"; return false; }
    std::string text(sm->data.begin(), sm->data.end());
    if (!unify::parseManifest(text, doc, err)) return false;
    if (const auto* s = find(unify::kSectionGeometry)) doc.geometryBlob = s->data;
    if (const auto* s = find(unify::kSectionMaterial)) if (!unify::decodeMaterials(s->data, doc, err)) return false;
    if (const auto* s = find(unify::kSectionSkeleton)) if (!unify::decodeSkeleton(s->data, doc, err)) return false;
    if (const auto* s = find(unify::kSectionAnimation)) if (!unify::decodeAnimation(s->data, doc, err)) return false;
    if (const auto* s = find(unify::kSectionResources)) if (!unify::decodeResources(s->data, doc, err)) return false;
    if (const auto* s = find(unify::kSectionSkinning)) {
        bool ok = false; doc.skinningV2 = unify::deserializeSkinningV2(s->data, &ok); doc.hasSkinningV2 = ok;
    }
    if (const auto* s = find(unify::kSectionMorph)) {
        bool ok = false; std::string mErr;
        doc.morph = unify::deserializeMorph(s->data, &ok, &mErr);
        if (!ok) { err = "morph section: " + mErr; return false; }
        doc.hasMorph = true;
    }
    return true;
}

} // namespace

extern "C" {

uint16_t unify_abi_version(void) { return kAbiVersion; }
const char* unify_version_string(void) { return "UNIFY 0.4.0 (C API ABI 1)"; }

int unify_validate_file(const char* path, char* errBuf, int errCap) {
    clearOut(errBuf, errCap);
    try {
        unify::Document doc; std::vector<unify::Section> secs; std::string err;
        if (!loadDocAndSections(path, doc, secs, err)) { copyOut(errBuf, errCap, err); return -1; }
        std::vector<std::string> errors;
        bool ok = unify::validateDocument(doc, errors);
        if (!ok) {
            std::string summary = "invalid";
            for (const auto& e : errors) { summary += "\n"; summary += e; }
            copyOut(errBuf, errCap, summary);
            return 1;
        }
        return 0;
    } catch (const std::exception& e) { copyOut(errBuf, errCap, e.what()); return -1; }
      catch (...) { copyOut(errBuf, errCap, "unknown error"); return -1; }
}

int unify_file_info_json(const char* path, char* jsonBuf, int jsonCap, char* errBuf, int errCap) {
    clearOut(errBuf, errCap);
    try {
        unify::Document doc; std::vector<unify::Section> secs; std::string err;
        if (!loadDocAndSections(path, doc, secs, err)) { copyOut(errBuf, errCap, err); return -1; }
        std::string j = "{";
        j += "\"name\":\"" + jsonEscape(doc.name) + "\",";
        j += "\"version\":" + std::to_string(doc.version) + ",";
        j += "\"sections\":" + std::to_string(secs.size()) + ",";
        j += "\"sectionIds\":[";
        for (size_t i = 0; i < secs.size(); ++i) { if (i) j += ","; j += std::to_string(secs[i].id); }
        j += "],";
        j += "\"nodes\":" + std::to_string(doc.nodes.size()) + ",";
        j += "\"meshes\":" + std::to_string(doc.meshes.size()) + ",";
        j += "\"primitives\":" + std::to_string(doc.primitives.size()) + ",";
        j += "\"accessors\":" + std::to_string(doc.accessors.size()) + ",";
        j += "\"materials\":" + std::to_string(doc.materials.size()) + ",";
        j += "\"joints\":" + std::to_string(doc.joints.size()) + ",";
        j += "\"skins\":" + std::to_string(doc.skins.size()) + ",";
        j += "\"animations\":" + std::to_string(doc.animations.size()) + ",";
        j += "\"resources\":" + std::to_string(doc.resources.size()) + ",";
        j += "\"geometryBytes\":" + std::to_string(doc.geometryBlob.size()) + ",";
        j += "\"skinningV2\":" + std::string(doc.hasSkinningV2 ? "true" : "false") + ",";
        j += "\"morphTargets\":" + std::to_string(doc.hasMorph ? doc.morph.targets.size() : size_t(0)) + ",";
        j += "\"shaderVariants\":" + std::to_string([&]{ size_t n=0; for (auto& m:doc.materials) n+=m.variants.size(); return n; }());
        j += "}";
        if (jsonBuf && jsonCap > 0) {
            if (j.size() + 1 > size_t(jsonCap)) { copyOut(errBuf, errCap, "json buffer too small"); return -1; }
            std::memcpy(jsonBuf, j.data(), j.size()); jsonBuf[j.size()] = '\0';
        }
        return 0;
    } catch (const std::exception& e) { copyOut(errBuf, errCap, e.what()); return -1; }
      catch (...) { copyOut(errBuf, errCap, "unknown error"); return -1; }
}

int unify_pack(const char* dir, const char* outUnify, char* errBuf, int errCap) {
    clearOut(errBuf, errCap);
    try {
        std::string err;
        if (!unify::packDirectory(dir, outUnify, err)) { copyOut(errBuf, errCap, err); return -1; }
        return 0;
    } catch (const std::exception& e) { copyOut(errBuf, errCap, e.what()); return -1; }
      catch (...) { copyOut(errBuf, errCap, "unknown error"); return -1; }
}

int unify_unpack(const char* file, const char* outDir, char* errBuf, int errCap) {
    clearOut(errBuf, errCap);
    try {
        std::string err;
        if (!unify::unpackContainer(file, outDir, err)) { copyOut(errBuf, errCap, err); return -1; }
        return 0;
    } catch (const std::exception& e) { copyOut(errBuf, errCap, e.what()); return -1; }
      catch (...) { copyOut(errBuf, errCap, "unknown error"); return -1; }
}

int unify_shader_check(const char* file, const char* dxc, char* errBuf, int errCap) {
    clearOut(errBuf, errCap);
    try {
        unify::Document doc; std::vector<unify::Section> secs; std::string err;
        if (!loadDocAndSections(file, doc, secs, err)) { copyOut(errBuf, errCap, err); return -1; }
        std::string d = dxc ? dxc : "";
        std::string dErr; if (!unify::dxcAvailable(d, dErr)) { copyOut(errBuf, errCap, dErr); return -1; }
        std::string msg;
        bool allOk = true;
        for (const auto& m : doc.materials) for (const auto& v : m.variants) {
            std::string cErr;
            if (!unify::checkVariantCompiles(v, d, cErr)) { msg += cErr + "\n"; allOk = false; }
        }
        copyOut(errBuf, errCap, msg);
        return allOk ? 0 : 1;
    } catch (const std::exception& e) { copyOut(errBuf, errCap, e.what()); return -1; }
      catch (...) { copyOut(errBuf, errCap, "unknown error"); return -1; }
}

int unify_shader_spirv(const char* file, const char* outDir, const char* dxc, char* errBuf, int errCap) {
    clearOut(errBuf, errCap);
    try {
        unify::Document doc; std::vector<unify::Section> secs; std::string err;
        if (!loadDocAndSections(file, doc, secs, err)) { copyOut(errBuf, errCap, err); return -1; }
        std::string d = dxc ? dxc : "";
        std::string dErr; if (!unify::dxcAvailable(d, dErr)) { copyOut(errBuf, errCap, dErr); return -1; }
        std::filesystem::path dir(outDir);
        std::error_code ec; std::filesystem::create_directories(dir, ec);
        bool allOk = true; std::string msg;
        for (const auto& m : doc.materials) for (const auto& v : m.variants) {
            std::vector<uint8_t> spv; std::string cErr;
            if (!unify::compileVariantSPIRV(v, d, spv, cErr)) { msg += cErr + "\n"; allOk = false; continue; }
            std::ofstream f(dir / (m.name + "_" + v.name + ".spv"), std::ios::binary);
            f.write(reinterpret_cast<const char*>(spv.data()), std::streamsize(spv.size()));
        }
        copyOut(errBuf, errCap, msg);
        return allOk ? 0 : 1;
    } catch (const std::exception& e) { copyOut(errBuf, errCap, e.what()); return -1; }
      catch (...) { copyOut(errBuf, errCap, "unknown error"); return -1; }
}

int unify_morph_json(const char* file, char* jsonBuf, int jsonCap, char* errBuf, int errCap) {
    clearOut(errBuf, errCap);
    try {
        unify::Document doc; std::vector<unify::Section> secs; std::string err;
        if (!loadDocAndSections(file, doc, secs, err)) { copyOut(errBuf, errCap, err); return -1; }
        std::string j = "[";
        if (doc.hasMorph) {
            for (size_t i = 0; i < doc.morph.targets.size(); ++i) {
                const auto& t = doc.morph.targets[i];
                if (i) j += ",";
                j += "{\"name\":\"" + jsonEscape(t.name) + "\",";
                j += "\"vertexCount\":" + std::to_string(t.vertexCount) + ",";
                j += "\"position\":" + std::string((t.channels & unify::kMorphPosition) ? "true" : "false") + ",";
                j += "\"normal\":" + std::string((t.channels & unify::kMorphNormal) ? "true" : "false") + ",";
                j += "\"tangent\":" + std::string((t.channels & unify::kMorphTangent) ? "true" : "false") + "}";
            }
        }
        j += "]";
        if (jsonBuf && jsonCap > 0) {
            if (j.size() + 1 > size_t(jsonCap)) { copyOut(errBuf, errCap, "json buffer too small"); return -1; }
            std::memcpy(jsonBuf, j.data(), j.size()); jsonBuf[j.size()] = '\0';
        }
        return 0;
    } catch (const std::exception& e) { copyOut(errBuf, errCap, e.what()); return -1; }
      catch (...) { copyOut(errBuf, errCap, "unknown error"); return -1; }
}

} // extern "C"
