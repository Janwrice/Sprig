// SPDX-License-Identifier: MIT
#pragma once
#include "codec.hpp"
#include <functional>

namespace sprig {
// A slice of a full destination axis. The GPU uses the same pixel centers and
// normalized coefficients as the thumbnail decoder, even when panned offscreen.
struct LanczosAxis {
    struct Span {
        int first, count, offset;
        int lower, upper; // Neighbors for magnification limiting, or -1.
    };
    std::vector<Span> spans;
    std::vector<float> weights;
    int widest = 0;
    LanczosAxis(int source, int destination, int start, int length);
};

// Downscale straight sRGB data in row order. A decoder can supply strips
// without allocating the full source bitmap. A null row aborts the resize.
using ReadRow = std::function<const unsigned char*(int)>;
Bitmap resample(int width, int height, int outWidth, int outHeight, const ReadRow& read);
} // namespace sprig
