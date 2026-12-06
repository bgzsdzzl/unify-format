// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "unify/morph.h"
#include <cmath>
#include <cstring>
#include <limits>

namespace unify {

namespace {

void put16(std::vector<uint8_t>& b, uint16_t v) {
    b.push_back(uint8_t(v & 0xFF));
    b.push_back(uint8_t((v >> 8) & 0xFF));
}
void put32(std::vector<uint8_t>& b, uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(uint8_t((v >> (i * 8)) & 0xFF));
}
void putF32(std::vector<uint8_t>& b, float f) {
    uint32_t u;
    static_assert(sizeof(u) == sizeof(f), "float must be 32-bit");
    std::memcpy(&u, &f, 4);
    put32(b, u);
}

struct Reader {
    const uint8_t* p;
    size_t n;
    size_t i = 0;
    bool ok = true;

    Reader(const std::vector<uint8_t>& b) : p(b.data()), n(b.size()) {}

    uint16_t u16() {
        if (!ok || i + 2 > n) { ok = false; return 0; }
        uint16_t v = uint16_t(p[i]) | uint16_t(uint16_t(p[i + 1]) << 8);
        i += 2;
        return v;
    }
    uint32_t u32() {
        if (!ok || i + 4 > n) { ok = false; return 0; }
        uint32_t v = 0;
        for (int k = 0; k < 4; ++k) v |= uint32_t(p[i + k]) << (k * 8);
        i += 4;
        return v;
    }
    float f32() {
        uint32_t u = u32();
        if (!ok) return 0.0f;
        float f;
        std::memcpy(&f, &u, 4);
        return f;
    }
    std::string str() {
        uint32_t len = u32();
        if (!ok || len > 65535 || i + len > n) { ok = false; return std::string(); }
        std::string s(reinterpret_cast<const char*>(p + i), len);
        i += len;
        return s;
    }
};

} // namespace

bool makeMorphTarget(const std::string& name, uint32_t vertexCount,
                     const std::vector<float>& positionDeltas,
                     const std::vector<float>* normalDeltas,
                     MorphTarget& out, std::string& err,
                     const std::vector<float>* tangentDeltas) {
    out = MorphTarget{};
    if (name.empty()) { err = "morph target name is empty"; return false; }
    if (vertexCount == 0) { err = "morph target vertexCount is zero"; return false; }
    const size_t need = size_t(vertexCount) * 3;
    if (positionDeltas.size() != need) {
        err = "morph target '" + name + "': positionDeltas must be 3 * vertexCount";
        return false;
    }
    out.name = name;
    out.vertexCount = vertexCount;
    out.channels = kMorphPosition;
    out.positionDeltas = positionDeltas;
    if (normalDeltas) {
        if (normalDeltas->size() != need) {
            err = "morph target '" + name + "': normalDeltas must be 3 * vertexCount";
            return false;
        }
        out.channels |= kMorphNormal;
        out.normalDeltas = *normalDeltas;
    }
    if (tangentDeltas) {
        if (tangentDeltas->size() != need) {
            err = "morph target '" + name + "': tangentDeltas must be 3 * vertexCount";
            return false;
        }
        out.channels |= kMorphTangent;
        out.tangentDeltas = *tangentDeltas;
    }
    return validateMorph(MorphData{ { out } }, err);
}

std::vector<uint8_t> serializeMorphUnchecked(const MorphData& m) {
    std::vector<uint8_t> b;
    put16(b, kMorphMagic);
    put16(b, kMorphVersion);
    put32(b, uint32_t(m.targets.size()));
    for (const auto& t : m.targets) {
        put32(b, uint32_t(t.name.size()));
        b.insert(b.end(), t.name.begin(), t.name.end());
        put32(b, t.vertexCount);
        put32(b, t.channels);
        if (t.channels & kMorphPosition)
            for (float f : t.positionDeltas) putF32(b, f);
        if (t.channels & kMorphNormal)
            for (float f : t.normalDeltas) putF32(b, f);
        if (t.channels & kMorphTangent)
            for (float f : t.tangentDeltas) putF32(b, f);   // unchecked legacy; use serializeMorphChecked
    }
    return b;
}

bool serializeMorphChecked(const MorphData& m, std::vector<uint8_t>& out, std::string& err) {
    out.clear();
    std::string verr;
    if (!validateMorph(m, verr)) { err = verr; return false; }
    // enforce every limit deserializeMorph enforces (can't write what we can't reload)
    if (m.targets.size() > kMaxMorphTargets) { err = "morph: target count exceeds kMaxMorphTargets"; return false; }
    size_t totalFloats = 0;
    for (const auto& t : m.targets) {
        if (t.name.size() > 65535) { err = "morph '" + t.name + "': name too long"; return false; }
        if (t.vertexCount > kMaxMorphVerticesPerTarget) { err = "morph '" + t.name + "': vertexCount exceeds kMaxMorphVerticesPerTarget"; return false; }
        totalFloats += size_t(t.vertexCount) * 3 *
            (((t.channels & kMorphPosition)?1u:0u) + ((t.channels & kMorphNormal)?1u:0u) + ((t.channels & kMorphTangent)?1u:0u));
        if (totalFloats > kMaxMorphDecodedFloats) { err = "morph: decoded size exceeds kMaxMorphDecodedFloats"; return false; }
    }
    for (const auto& t : m.targets) {
        const size_t need = size_t(t.vertexCount) * 3;
        if ((t.channels & kMorphPosition) && t.positionDeltas.size() != need) { err = "morph '" + t.name + "': position size"; return false; }
        if ((t.channels & kMorphNormal) && t.normalDeltas.size() != need) { err = "morph '" + t.name + "': normal size"; return false; }
        if ((t.channels & kMorphTangent) && t.tangentDeltas.size() != need) { err = "morph '" + t.name + "': tangent size"; return false; }
    }
    out = serializeMorphUnchecked(m);
    return true;
}

MorphData deserializeMorph(const std::vector<uint8_t>& b, bool* ok, std::string* err) {
    MorphData m;
    auto fail = [&](const char* msg) {
        if (ok) *ok = false;
        if (err) *err = msg;
        return m;
    };
    Reader r(b);
    if (r.u16() != kMorphMagic) return fail("morph: bad magic");
    if (r.u16() != kMorphVersion) return fail("morph: unsupported version");
    uint32_t count = r.u32();
    if (!r.ok || count > kMaxMorphTargets) return fail("morph: bad target count");
    m.targets.reserve(count);
    size_t totalFloats = 0;
    for (uint32_t k = 0; k < count; ++k) {
        MorphTarget t;
        t.name = r.str();
        t.vertexCount = r.u32();
        t.channels = r.u32();
        if (!r.ok) return fail("morph: truncated target header");
        if (t.vertexCount == 0 || t.vertexCount > kMaxMorphVerticesPerTarget)
            return fail("morph: bad vertexCount");
        const size_t need = size_t(t.vertexCount) * 3;
        const uint32_t channelCount = (t.channels & kMorphPosition ? 1u : 0u) +
                                      (t.channels & kMorphNormal ? 1u : 0u) +
                                      (t.channels & kMorphTangent ? 1u : 0u);
        // bound aggregate decoded memory BEFORE reserving
        size_t thisFloats = need * channelCount;
        if (thisFloats > kMaxMorphDecodedFloats || totalFloats + thisFloats > kMaxMorphDecodedFloats)
            return fail("morph: decoded size exceeds memory limit");
        totalFloats += thisFloats;
        if (channelCount && (need > (r.n - r.i) / 4 / channelCount))
            return fail("morph: truncated delta array");
        if (t.channels & kMorphPosition) {
            t.positionDeltas.reserve(need);
            for (size_t i = 0; i < need; ++i) t.positionDeltas.push_back(r.f32());
        }
        if (t.channels & kMorphNormal) {
            t.normalDeltas.reserve(need);
            for (size_t i = 0; i < need; ++i) t.normalDeltas.push_back(r.f32());
        }
        if (t.channels & kMorphTangent) {
            t.tangentDeltas.reserve(need);
            for (size_t i = 0; i < need; ++i) t.tangentDeltas.push_back(r.f32());
        }
        if (!r.ok) return fail("morph: truncated delta array");
        if (t.positionDeltas.size() != need && (t.channels & kMorphPosition))
            return fail("morph: position delta size mismatch");
        if (t.normalDeltas.size() != need && (t.channels & kMorphNormal))
            return fail("morph: normal delta size mismatch");
        if (t.tangentDeltas.size() != need && (t.channels & kMorphTangent))
            return fail("morph: tangent delta size mismatch");
        m.targets.push_back(std::move(t));
    }
    if (r.i != b.size()) return fail("morph: trailing bytes");
    std::string verr;
    if (!validateMorph(m, verr)) return fail(verr.c_str());
    if (ok) *ok = true;
    if (err) err->clear();
    return m;
}

constexpr uint32_t kMorphKnownChannels = kMorphPosition | kMorphNormal | kMorphTangent;

bool morphMatchesBasePose(const MorphData& m, uint32_t baseVertexCount, std::string& err) {
    for (size_t i = 0; i < m.targets.size(); ++i) {
        if (m.targets[i].vertexCount != baseVertexCount) {
            err = "morph target " + std::to_string(i) + ": vertexCount " +
                  std::to_string(m.targets[i].vertexCount) + " != base POSITION count " +
                  std::to_string(baseVertexCount);
            return false;
        }
    }
    return true;
}

bool validateMorph(const MorphData& m, std::string& err) {
    for (size_t i = 0; i < m.targets.size(); ++i) {
        const auto& t = m.targets[i];
        if (t.name.empty()) { err = "morph target " + std::to_string(i) + ": empty name"; return false; }
        if (t.vertexCount == 0) { err = "morph target '" + t.name + "': zero vertexCount"; return false; }
        if (t.channels & ~kMorphKnownChannels) { err = "morph target '" + t.name + "': unknown channel bits"; return false; }
        const size_t need = size_t(t.vertexCount) * 3;
        if (t.channels & kMorphPosition) {
            if (t.positionDeltas.size() != need) {
                err = "morph target '" + t.name + "': bad position delta count"; return false;
            }
            for (float f : t.positionDeltas) if (!std::isfinite(f)) {
                err = "morph target '" + t.name + "': non-finite position delta"; return false;
            }
        } else if (!t.positionDeltas.empty()) {
            err = "morph target '" + t.name + "': position deltas without channel bit"; return false;
        }
        if (t.channels & kMorphNormal) {
            if (t.normalDeltas.size() != need) {
                err = "morph target '" + t.name + "': bad normal delta count"; return false;
            }
            for (float f : t.normalDeltas) if (!std::isfinite(f)) {
                err = "morph target '" + t.name + "': non-finite normal delta"; return false;
            }
        } else if (!t.normalDeltas.empty()) {
            err = "morph target '" + t.name + "': normal deltas without channel bit"; return false;
        }
        if (t.channels & kMorphTangent) {
            if (t.tangentDeltas.size() != need) {
                err = "morph target '" + t.name + "': bad tangent delta count"; return false;
            }
            for (float f : t.tangentDeltas) if (!std::isfinite(f)) {
                err = "morph target '" + t.name + "': non-finite tangent delta"; return false;
            }
        } else if (!t.tangentDeltas.empty()) {
            err = "morph target '" + t.name + "': tangent deltas without channel bit"; return false;
        }
    }
    return true;
}

} // namespace unify
