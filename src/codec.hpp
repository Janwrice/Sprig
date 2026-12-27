// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace sprig {

struct Bitmap {
    int width = 0, height = 0;
    std::vector<unsigned char> rgba; // Top to bottom, straight alpha.

    explicit operator bool() const {
        return width > 0 && height > 0 &&
               rgba.size() == std::size_t(width) * height * 4;
    }
};

struct DecodeInfo {
    int width = 0, height = 0; // Original size after applying EXIF orientation.
    std::vector<Bitmap> extraFrames; // GIF frames 1..N-1. decode returns frame 0.
    std::vector<int> delays; // Milliseconds per frame, including frame 0.
};

// UTF-8 paths. maxEdge = 0 requests full resolution. Failure returns an empty bitmap.
Bitmap decode(const std::string& path, int maxEdge = 0,
              DecodeInfo* info = nullptr, bool animate = false);
Bitmap rotated(const Bitmap& image, int clockwiseQuarterTurns);

// Writes only pixels, never overwrites an existing path.
bool savePngCopy(const Bitmap& image, const std::string& path);

} // namespace sprig
