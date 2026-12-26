#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

namespace zhitou {

struct Bitmap {
    int width = 0, height = 0;
    int originalWidth = 0, originalHeight = 0;
    std::vector<std::uint8_t> rgba;
};

// Decodes frame zero and returns an upright, aspect-preserving raster.
// Failure is represented by an empty pixel buffer.
Bitmap decodePhoto(const std::filesystem::path& path, int maxEdge) noexcept;

} // namespace zhitou
