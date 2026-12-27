// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace sprig {

struct Exif {
    int orientation = 1;
    std::vector<std::pair<std::string, std::string>> fields;
};

// UTF-8 paths. A missing or malformed tag leaves the corresponding field unset.
Exif readExif(const std::string& path);
int readOrientation(const std::string& path);

} // namespace sprig
