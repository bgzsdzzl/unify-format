// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#include "unify/unify.h"
#include "LzmaLib.h"

namespace unify {

constexpr size_t kLzmaPropsSize = LZMA_PROPS_SIZE; // 5

bool lzmaCompress(const uint8_t* in, size_t len, std::vector<uint8_t>& out,
                  std::vector<uint8_t>& propsOut) {
    out.clear();
    propsOut.assign(kLzmaPropsSize, 0);
    size_t cap = len + len / 3 + 64;
    out.resize(cap);
    size_t destLen = cap;
    size_t propsSize = kLzmaPropsSize;
    int rc = LzmaCompress(out.data(), &destLen, in, len,
                          propsOut.data(), &propsSize,
                          9 /*level*/, 1 << 24 /*dict*/, 3, 0, 2, 32, 1);
    if (rc != SZ_OK) { out.clear(); return false; }
    out.resize(destLen);
    return true;
}

bool lzmaDecompress(const uint8_t* in, size_t len, const uint8_t* props, size_t propsSize,
                    size_t origLen, std::vector<uint8_t>& out) {
    out.assign(origLen, 0);
    size_t destLen = origLen;
    size_t srcLen = len;
    int rc = LzmaUncompress(out.data(), &destLen, in, &srcLen, props, propsSize);
    if (rc != SZ_OK || destLen != origLen) { out.clear(); return false; }
    return true;
}

} // namespace unify
