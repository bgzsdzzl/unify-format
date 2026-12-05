// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "unify/unify.h"
#include <cstring>

namespace unify {

static void put8s(std::vector<uint8_t>& b, uint8_t v) { b.push_back(v); }
static void put32s(std::vector<uint8_t>& b, uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(uint8_t((v >> (i * 8)) & 0xFF));
}
static void putStrS(std::vector<uint8_t>& b, const std::string& s) {
    put32s(b, uint32_t(s.size()));
    b.insert(b.end(), s.begin(), s.end());
}
static uint32_t get32s(const uint8_t* p, size_t& off, size_t size, bool& ok) {
    if (off + 4 > size) { ok = false; return 0; }
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= uint32_t(p[off + i]) << (i * 8);
    off += 4;
    return v;
}
static std::string getStrS(const uint8_t* p, size_t& off, size_t size, bool& ok) {
    uint32_t n = get32s(p, off, size, ok);
    if (!ok || off + n > size) { ok = false; return std::string(); }
    std::string s(reinterpret_cast<const char*>(p + off), n);
    off += n;
    return s;
}
static void putFloatS(std::vector<uint8_t>& b, float f) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    put32s(b, u);
}
static float getFloatS(const uint8_t* p, size_t& off, size_t size, bool& ok) {
    uint32_t u = get32s(p, off, size, ok);
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}

std::vector<uint8_t> encodeSkeleton(const Document& doc) {
    std::vector<uint8_t> out;
    put32s(out, 0x004C4B53u); // "SKL\0"
    put32s(out, uint32_t(doc.joints.size()));
    for (const auto& j : doc.joints) {
        putStrS(out, j.name);
        put32s(out, uint32_t(j.parent));
        for (float f : j.inverseBind) putFloatS(out, f);
    }
    put32s(out, uint32_t(doc.skins.size()));
    for (const auto& s : doc.skins) {
        putStrS(out, s.name);
        put32s(out, uint32_t(s.joints.size()));
        for (uint32_t j : s.joints) put32s(out, j);
        put32s(out, uint32_t(s.root));
        put32s(out, s.jointsAccessor);
        put32s(out, s.weightsAccessor);
    }
    return out;
}

bool decodeSkeleton(const std::vector<uint8_t>& data, Document& doc, std::string& err) {
    bool ok = true;
    size_t off = 0, size = data.size();
    const uint8_t* p = data.data();
    if (get32s(p, off, size, ok) != 0x004C4B53u) { err = "bad skeleton section magic"; return false; }
    uint32_t jc = get32s(p, off, size, ok);
    if (!ok) { err = "truncated skeleton section"; return false; }

    doc.joints.clear();
    for (uint32_t i = 0; i < jc; ++i) {
        Joint j;
        j.name = getStrS(p, off, size, ok);
        j.parent = int32_t(get32s(p, off, size, ok));
        for (float& f : j.inverseBind) f = getFloatS(p, off, size, ok);
        doc.joints.push_back(std::move(j));
    }
    uint32_t sc = get32s(p, off, size, ok);
    doc.skins.clear();
    for (uint32_t i = 0; i < sc; ++i) {
        Skin s;
        s.name = getStrS(p, off, size, ok);
        uint32_t n = get32s(p, off, size, ok);
        for (uint32_t k = 0; k < n; ++k) s.joints.push_back(get32s(p, off, size, ok));
        s.root = int32_t(get32s(p, off, size, ok));
        s.jointsAccessor = get32s(p, off, size, ok);
        s.weightsAccessor = get32s(p, off, size, ok);
        doc.skins.push_back(std::move(s));
        if (!ok) { err = "truncated skeleton section at skin " + std::to_string(i); return false; }
    }
    return ok;
}

} // namespace unify
