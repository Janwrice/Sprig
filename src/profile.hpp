// SPDX-License-Identifier: MIT
#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace sprig {
enum class SortKey { Modified, Name };
struct Order {
    SortKey key = SortKey::Modified;
    bool ascending = false;
};

struct Preferences {
    int tile = 198;
    bool grouped = true, timeline = true, collapsed = false;
    bool dark = false, showNames = false;
    Order order;
    bool load(const std::filesystem::path& folder);
    bool save(const std::filesystem::path& folder) const;
};

struct LegacyAlbum {
    Preferences prefs;
    std::vector<std::string> roots, favorites;
};

// Explicit --profile sessions bypass default discovery and legacy import.
struct Profile {
    std::string folder;
    std::shared_ptr<const LegacyAlbum> legacy;
};
Profile chooseProfile(const std::filesystem::path& executableDir,
                      const std::filesystem::path& userData);
} // namespace sprig
