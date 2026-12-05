// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "unify/unify.h"

namespace unify {

static void put8a(std::vector<uint8_t>& b, uint8_t v) { b.push_back(v); }
static void put32a(std::vector<uint8_t>& b, uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(uint8_t((v >> (i * 8)) & 0xFF));
}
static void putStrA(std::vector<uint8_t>& b, const std::string& s) {
    put32a(b, uint32_t(s.size()));
    b.insert(b.end(), s.begin(), s.end());
}
static uint32_t get32a(const uint8_t* p, size_t& off, size_t size, bool& ok) {
    if (off + 4 > size) { ok = false; return 0; }
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= uint32_t(p[off + i]) << (i * 8);
    off += 4;
    return v;
}
static uint8_t get8a(const uint8_t* p, size_t& off, size_t size, bool& ok) {
    if (off + 1 > size) { ok = false; return 0; }
    return p[off++];
}
static std::string getStrA(const uint8_t* p, size_t& off, size_t size, bool& ok) {
    uint32_t n = get32a(p, off, size, ok);
    if (!ok || off + n > size) { ok = false; return std::string(); }
    std::string s(reinterpret_cast<const char*>(p + off), n);
    off += n;
    return s;
}

std::vector<uint8_t> encodeAnimation(const Document& doc) {
    std::vector<uint8_t> out;
    put32a(out, 0x004D4E41u); // "ANM\0"
    put32a(out, uint32_t(doc.animations.size()));
    for (const auto& a : doc.animations) {
        putStrA(out, a.name);
        put32a(out, uint32_t(a.samplers.size()));
        for (const auto& s : a.samplers) {
            put32a(out, s.timeAccessor);
            put32a(out, s.valueAccessor);
            put8a(out, uint8_t(s.interpolation));
        }
        put32a(out, uint32_t(a.channels.size()));
        for (const auto& c : a.channels) {
            put32a(out, c.targetJoint);
            put8a(out, uint8_t(c.path));
            put32a(out, c.sampler);
        }
    }
    return out;
}

bool decodeAnimation(const std::vector<uint8_t>& data, Document& doc, std::string& err) {
    bool ok = true;
    size_t off = 0, size = data.size();
    const uint8_t* p = data.data();
    if (get32a(p, off, size, ok) != 0x004D4E41u) { err = "bad animation section magic"; return false; }
    uint32_t ac = get32a(p, off, size, ok);
    if (!ok) { err = "truncated animation section"; return false; }

    doc.animations.clear();
    for (uint32_t i = 0; i < ac; ++i) {
        Animation a;
        a.name = getStrA(p, off, size, ok);
        uint32_t sc = get32a(p, off, size, ok);
        for (uint32_t k = 0; k < sc; ++k) {
            Sampler s;
            s.timeAccessor = get32a(p, off, size, ok);
            s.valueAccessor = get32a(p, off, size, ok);
            s.interpolation = Interpolation(get8a(p, off, size, ok));
            a.samplers.push_back(s);
        }
        uint32_t cc = get32a(p, off, size, ok);
        for (uint32_t k = 0; k < cc; ++k) {
            Channel c;
            c.targetJoint = get32a(p, off, size, ok);
            c.path = AnimPath(get8a(p, off, size, ok));
            c.sampler = get32a(p, off, size, ok);
            a.channels.push_back(c);
        }
        doc.animations.push_back(std::move(a));
        if (!ok) { err = "truncated animation section at clip " + std::to_string(i); return false; }
    }
    return ok;
}

} // namespace unify
