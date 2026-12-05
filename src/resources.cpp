// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "unify/unify.h"

namespace unify {

static void put32r(std::vector<uint8_t>& b, uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(uint8_t((v >> (i * 8)) & 0xFF));
}
static void putStrR(std::vector<uint8_t>& b, const std::string& s) {
    put32r(b, uint32_t(s.size()));
    b.insert(b.end(), s.begin(), s.end());
}
static uint32_t get32r(const uint8_t* p, size_t& off, size_t size, bool& ok) {
    if (off + 4 > size) { ok = false; return 0; }
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= uint32_t(p[off + i]) << (i * 8);
    off += 4;
    return v;
}
static std::string getStrR(const uint8_t* p, size_t& off, size_t size, bool& ok) {
    uint32_t n = get32r(p, off, size, ok);
    if (!ok || off + n > size) { ok = false; return std::string(); }
    std::string s(reinterpret_cast<const char*>(p + off), n);
    off += n;
    return s;
}

std::vector<uint8_t> encodeResources(const Document& doc) {
    std::vector<uint8_t> out;
    put32r(out, 0x00534552u); // "RES\0"
    put32r(out, uint32_t(doc.resources.size()));
    for (const auto& r : doc.resources) {
        putStrR(out, r.name);
        putStrR(out, r.semantic);
        putStrR(out, r.file);
        put32r(out, r.format);
        put32r(out, uint32_t(r.data.size()));
        put32r(out, crc32(r.data));
        out.insert(out.end(), r.data.begin(), r.data.end());
    }
    return out;
}

bool decodeResources(const std::vector<uint8_t>& data, Document& doc, std::string& err) {
    bool ok = true;
    size_t off = 0, size = data.size();
    const uint8_t* p = data.data();
    if (get32r(p, off, size, ok) != 0x00534552u) { err = "bad resources section magic"; return false; }
    uint32_t count = get32r(p, off, size, ok);
    if (!ok) { err = "truncated resources section"; return false; }

    doc.resources.clear();
    for (uint32_t i = 0; i < count; ++i) {
        Resource r;
        r.name = getStrR(p, off, size, ok);
        r.semantic = getStrR(p, off, size, ok);
        r.file = getStrR(p, off, size, ok);
        r.format = get32r(p, off, size, ok);
        uint32_t n = get32r(p, off, size, ok);
        uint32_t crc = get32r(p, off, size, ok);
        if (!ok || off + n > size) { err = "truncated resource " + std::to_string(i); return false; }
        r.data.assign(p + off, p + off + n);
        off += n;
        if (crc32(r.data) != crc) { err = "resource CRC mismatch: " + r.name; return false; }
        doc.resources.push_back(std::move(r));
    }
    return ok;
}

} // namespace unify
