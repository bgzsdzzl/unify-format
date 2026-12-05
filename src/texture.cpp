// SPDX-FileCopyrightText: 2026 bgzsdzzl
// SPDX-License-Identifier: LGPL-3.0-or-later
#define STB_IMAGE_IMPLEMENTATION
#include "stb/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb/stb_image_write.h"

#include "unify/unify.h"

namespace unify {

bool compressTextureIfSmaller(const std::vector<uint8_t>& src,
                              std::vector<uint8_t>& out, uint32_t& format) {
    int w = 0, h = 0, channels = 0;
    stbi_uc* pixels = stbi_load_from_memory(
        src.data(), int(src.size()), &w, &h, &channels, 4);
    if (!pixels) {
        out = src;
        format = 1; // raw original bytes
        return false;
    }

    int pngSize = 0;
    unsigned char* png = stbi_write_png_to_mem(pixels, 0, w, h, 4, &pngSize);
    stbi_image_free(pixels);

    if (png && pngSize > 0 && size_t(pngSize) < src.size()) {
        out.assign(png, png + pngSize);
        format = 2; // PNG, lossless, universally supported
        STBIW_FREE(png);
        return true;
    }
    if (png) STBIW_FREE(png);
    out = src;
    format = 1;
    return false;
}

} // namespace unify
