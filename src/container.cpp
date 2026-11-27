#include "unify/unify.h"
#include <fstream>
#include <iterator>

namespace unify {

uint32_t crc32(const uint8_t* data, size_t len) {
    static uint32_t table[256];
    static bool ready = false;
    if (!ready) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k)
                c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            table[i] = c;
        }
        ready = true;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i)
        c = table[(c ^ data[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

uint32_t crc32(const std::vector<uint8_t>& d) { return crc32(d.data(), d.size()); }

static void put16(std::vector<uint8_t>& b, uint16_t v) {
    b.push_back(uint8_t(v & 0xFF));
    b.push_back(uint8_t((v >> 8) & 0xFF));
}
static void put32(std::vector<uint8_t>& b, uint32_t v) {
    for (int i = 0; i < 4; ++i) b.push_back(uint8_t((v >> (i * 8)) & 0xFF));
}
static uint16_t get16(const uint8_t* p) {
    return uint16_t(p[0]) | uint16_t(uint16_t(p[1]) << 8);
}
static uint32_t get32(const uint8_t* p) {
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= uint32_t(p[i]) << (i * 8);
    return v;
}

bool writeContainer(const std::string& path, const std::vector<Section>& sections, std::string& err) {
    if (sections.size() > 65535) { err = "too many sections"; return false; }

    static const uint8_t magic[8] = { 'U','N','I','F','Y','\r','\n',0x1A };
    std::vector<uint8_t> out;
    out.reserve(64 * 1024);
    out.insert(out.end(), magic, magic + 8);
    put16(out, kVersion);
    put16(out, 0);
    put32(out, uint32_t(sections.size()));

    uint32_t offset = 16 + uint32_t(20 * sections.size());
    std::vector<uint8_t> table;
    for (const auto& s : sections) {
        uint32_t size = uint32_t(s.data.size());
        uint32_t crc = crc32(s.data);
        put16(table, s.id);
        put16(table, 0);
        put32(table, offset);
        put32(table, size);
        put32(table, crc);
        put32(table, 0); // reserved, 20-byte entry
        offset += size;
    }
    out.insert(out.end(), table.begin(), table.end());
    for (const auto& s : sections) out.insert(out.end(), s.data.begin(), s.data.end());
    put32(out, crc32(out.data(), out.size()));

    std::ofstream f(path, std::ios::binary);
    if (!f) { err = "cannot open output file: " + path; return false; }
    f.write(reinterpret_cast<const char*>(out.data()), std::streamsize(out.size()));
    if (!f) { err = "write failed: " + path; return false; }
    return true;
}

bool readContainer(const std::string& path, std::vector<Section>& sections, std::string& err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { err = "cannot open file: " + path; return false; }
    std::vector<uint8_t> buf((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (buf.size() < 20) { err = "file too small"; return false; }

    static const uint8_t magic[8] = { 'U','N','I','F','Y','\r','\n',0x1A };
    for (int i = 0; i < 8; ++i) {
        if (buf[i] != magic[i]) { err = "bad magic"; return false; }
    }
    uint16_t version = get16(buf.data() + 8);
    if (version != kVersion) { err = "unsupported version: " + std::to_string(version); return false; }

    uint32_t n = get32(buf.data() + 12);
    size_t tableEnd = 16 + size_t(20) * n;
    if (n > 65535 || tableEnd + 4 > buf.size()) { err = "bad section table"; return false; }

    uint32_t storedCrc = get32(buf.data() + buf.size() - 4);
    if (crc32(buf.data(), buf.size() - 4) != storedCrc) { err = "file CRC mismatch"; return false; }

    sections.clear();
    for (uint32_t i = 0; i < n; ++i) {
        const uint8_t* t = buf.data() + 16 + size_t(i) * 20;
        uint16_t id = get16(t);
        uint32_t off = get32(t + 4);
        uint32_t size = get32(t + 8);
        uint32_t crc = get32(t + 12);
        if (size_t(off) + size > buf.size() - 4) { err = "section out of range"; return false; }
        if (crc32(buf.data() + off, size) != crc) { err = "section CRC mismatch"; return false; }
        Section s;
        s.id = id;
        s.data.assign(buf.begin() + off, buf.begin() + off + size);
        sections.push_back(std::move(s));
    }
    return true;
}

} // namespace unify
