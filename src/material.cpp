// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "unify/unify.h"
#include <cstring>

namespace unify {

static void put8(std::vector<uint8_t>& b, uint8_t v) { b.push_back(v); }
static void put16m(std::vector<uint8_t>& b, uint16_t v) {
    b.push_back(uint8_t(v & 0xFF));
    b.push_back(uint8_t((v >> 8) & 0xFF));
}
static void put32m(std::vector<uint8_t>& b, uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(uint8_t((v >> (i * 8)) & 0xFF));
}
static void putStr(std::vector<uint8_t>& b, const std::string& s) {
    put32m(b, uint32_t(s.size()));
    b.insert(b.end(), s.begin(), s.end());
}
static uint32_t get32m(const uint8_t* p, size_t& off, size_t size, bool& ok) {
    if (off + 4 > size) { ok = false; return 0; }
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= uint32_t(p[off + i]) << (i * 8);
    off += 4;
    return v;
}
static uint16_t get16m(const uint8_t* p, size_t& off, size_t size, bool& ok) {
    if (off + 2 > size) { ok = false; return 0; }
    uint16_t v = uint16_t(p[off]) | uint16_t(uint16_t(p[off + 1]) << 8);
    off += 2;
    return v;
}
static uint8_t get8m(const uint8_t* p, size_t& off, size_t size, bool& ok) {
    if (off + 1 > size) { ok = false; return 0; }
    return p[off++];
}
static std::string getStr(const uint8_t* p, size_t& off, size_t size, bool& ok) {
    uint32_t n = get32m(p, off, size, ok);
    if (!ok || off + n > size) { ok = false; return std::string(); }
    std::string s(reinterpret_cast<const char*>(p + off), n);
    off += n;
    return s;
}
static void putFloat(std::vector<uint8_t>& b, float f) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    put32m(b, u);
}
static float getFloat(const uint8_t* p, size_t& off, size_t size, bool& ok) {
    uint32_t u = get32m(p, off, size, ok);
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}
static int floatCount(ParamType t) {
    switch (t) {
    case ParamType::Float:  return 1;
    case ParamType::Float2: return 2;
    case ParamType::Float3: return 3;
    case ParamType::Float4: return 4;
    default: return 0;
    }
}

std::vector<uint8_t> encodeMaterials(const Document& doc) {
    std::vector<uint8_t> out;
    put32m(out, 0x004D4154u); // "MAT\0"
    put32m(out, uint32_t(doc.materials.size()));
    for (const auto& m : doc.materials) {
        putStr(out, m.name);
        putStr(out, m.source);
        putStr(out, m.shaderSource);
        put32m(out, uint32_t(m.params.size()));
        for (const auto& p : m.params) {
            putStr(out, p.name);
            put8(out, uint8_t(p.type));
            int n = floatCount(p.type);
            for (int i = 0; i < n; ++i) putFloat(out, i < (int)p.value.size() ? p.value[i] : 0.0f);
            if (p.type == ParamType::Int)    put32m(out, uint32_t(p.intValue));
            if (p.type == ParamType::Bool)   put8(out, p.boolValue ? 1 : 0);
        }
        put32m(out, uint32_t(m.textures.size()));
        for (const auto& t : m.textures) {
            putStr(out, t.name);
            putStr(out, t.semantic);
            put32m(out, t.resource);
        }
        put32m(out, uint32_t(m.lobes.size()));
        for (const auto& l : m.lobes) {
            put8(out, uint8_t(l.type));
            putFloat(out, l.weight);
            put32m(out, uint32_t(l.bindings.size()));
            for (const auto& b : l.bindings) putStr(out, b);
        }
        put32m(out, uint32_t(m.variants.size()));
        for (const auto& v : m.variants) {
            putStr(out, v.name);
            put8(out, uint8_t(v.path));
            put16m(out, v.lobeMask);
            putStr(out, v.source);
        }
    }
    return out;
}

bool decodeMaterials(const std::vector<uint8_t>& data, Document& doc, std::string& err) {
    bool ok = true;
    size_t off = 0, size = data.size();
    const uint8_t* p = data.data();
    if (get32m(p, off, size, ok) != 0x004D4154u) { err = "bad material section magic"; return false; }
    uint32_t count = get32m(p, off, size, ok);
    if (!ok) { err = "truncated material section"; return false; }

    doc.materials.clear();
    for (uint32_t i = 0; i < count; ++i) {
        Material m;
        m.name = getStr(p, off, size, ok);
        m.source = getStr(p, off, size, ok);
        m.shaderSource = getStr(p, off, size, ok);
        uint32_t pc = get32m(p, off, size, ok);
        for (uint32_t j = 0; j < pc; ++j) {
            Param pa;
            pa.name = getStr(p, off, size, ok);
            pa.type = ParamType(get8m(p, off, size, ok));
            int n = floatCount(pa.type);
            for (int k = 0; k < n; ++k) pa.value.push_back(getFloat(p, off, size, ok));
            if (pa.type == ParamType::Int)  pa.intValue = int32_t(get32m(p, off, size, ok));
            if (pa.type == ParamType::Bool) pa.boolValue = get8m(p, off, size, ok) != 0;
            m.params.push_back(std::move(pa));
        }
        uint32_t tc = get32m(p, off, size, ok);
        for (uint32_t j = 0; j < tc; ++j) {
            TextureRef t;
            t.name = getStr(p, off, size, ok);
            t.semantic = getStr(p, off, size, ok);
            t.resource = get32m(p, off, size, ok);
            m.textures.push_back(std::move(t));
        }
        uint32_t lc = get32m(p, off, size, ok);
        for (uint32_t j = 0; j < lc; ++j) {
            BSDFLobe lobe;
            lobe.type = BSDFType(get8m(p, off, size, ok));
            lobe.weight = getFloat(p, off, size, ok);
            uint32_t bc = get32m(p, off, size, ok);
            for (uint32_t k = 0; k < bc; ++k)
                lobe.bindings.push_back(getStr(p, off, size, ok));
            m.lobes.push_back(std::move(lobe));
        }
        // Variant table was added after lobes; legacy containers may not have it.
        uint32_t vc = 0;
        if (off + 4 <= size) vc = get32m(p, off, size, ok);
        for (uint32_t j = 0; j < vc && ok; ++j) {
            ShaderVariant v;
            v.name = getStr(p, off, size, ok);
            v.path = ShaderPath(get8m(p, off, size, ok));
            v.lobeMask = get16m(p, off, size, ok);
            v.source = getStr(p, off, size, ok);
            m.variants.push_back(std::move(v));
        }
        doc.materials.push_back(std::move(m));
        if (!ok) { err = "truncated material section at material " + std::to_string(i); return false; }
    }
    return ok;
}

} // namespace unify
