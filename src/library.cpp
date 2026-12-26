#include "library.hpp"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <map>
#include <sstream>
#include <string_view>

#ifdef _WIN32
#include <windows.h>
#endif

namespace zhitou {

bool PathLess::operator()(const fs::path& a, const fs::path& b) const {
#ifdef _WIN32
    return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_LESS_THAN;
#else
    return a < b;
#endif
}

bool samePath(const fs::path& a, const fs::path& b) {
    return !PathLess{}(a, b) && !PathLess{}(b, a);
}

fs::path normalizeFolder(const fs::path& folder) {
    std::error_code ec;
    auto absolute = fs::absolute(folder, ec);
    if (ec) return {};
    auto result = fs::weakly_canonical(absolute, ec);
    if (ec) result = absolute.lexically_normal();
    if (!result.has_filename() && result.has_relative_path()) result = result.parent_path();
    return result.make_preferred();
}

std::string displayName(const fs::path& folder) {
    return folder.has_filename() ? folder.filename().u8string() : folder.u8string();
}

std::size_t Library::add(const fs::path& folder) {
    const auto path = normalizeFolder(folder);
    const auto it = std::find_if(folders.begin(), folders.end(),
                                 [&](const auto& p) { return samePath(p, path); });
    const auto index = static_cast<std::size_t>(it - folders.begin());
    if (!path.empty() && it == folders.end()) folders.push_back(path);
    return index;
}

void Library::remove(std::size_t index) {
    if (index >= folders.size()) return;
    folders.erase(folders.begin() + index);
    // Keep a star if the photo is still reachable via another selected root.
    Paths roots(folders.begin(), folders.end());
    for (auto it = favorites.begin(); it != favorites.end();) {
        auto parent = it->parent_path();
        while (parent.has_relative_path() && !roots.count(parent)) parent = parent.parent_path();
        if (roots.count(parent)) ++it;
        else it = favorites.erase(it);
    }
}

void Library::toggleFavorite(const fs::path& path) {
    if (favorites.erase(path) == 0) favorites.insert(path);
}

static std::string fold(std::string text) {
    for (char& ch : text) {
        if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
    }
    return text;
}

static bool supported(const fs::path& file) {
    static constexpr std::string_view types[] = {
        ".jpg", ".jpeg", ".jpe", ".jfif", ".png", ".bmp", ".gif",
#ifdef _WIN32
        ".webp", ".heic", ".heif", ".tif", ".tiff", ".avif",
#endif
    };
    const auto ext = fold(file.extension().u8string());
    return std::find(std::begin(types), std::end(types), ext) != std::end(types);
}

static bool linkedDirectory(const fs::path& path) {
#ifdef _WIN32
    // Also skip NTFS junctions, which filesystem::is_symlink may not identify.
    return (GetFileAttributesW(path.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
#else
    (void)path;
    return false;
#endif
}

Catalog scanFolders(const std::vector<fs::path>& folders, const std::function<bool()>& canceled) {
    Catalog result;
    std::map<fs::path, std::size_t, PathLess> known;
    for (const auto& root : folders) {
        auto& album = result.albums.emplace_back();
        std::vector<fs::path> pending{root};
        // An unreadable child must not prevent visiting siblings.
        while (!pending.empty()) {
            if (canceled && canceled()) return {};
            auto dir = std::move(pending.back());
            pending.pop_back();
            std::error_code ec;
            fs::directory_iterator it(dir, ec);
            if (ec) {
                if (dir == root) album.offline = true;
                else album.incomplete = true;
                continue;
            }
            while (it != fs::directory_iterator()) {
                if (canceled && canceled()) return {};
                const auto& file = it->path();
                const auto kind = it->symlink_status(ec);
                if (ec) {
                    album.incomplete = true;
                } else if (fs::is_directory(kind)) {
                    if (!linkedDirectory(file)) pending.push_back(file);
                } else if (fs::is_regular_file(kind) && supported(file)) {
                    auto found = known.find(file);
                    if (found != known.end()) {
                        album.indices.push_back(found->second);
                    } else {
                        const auto modified = it->last_write_time(ec);
                        if (!ec) {
                            const auto size = it->file_size(ec);
                            if (!ec) {
                                auto name = file.filename().u8string();
                                auto index = result.photos.size();
                                result.photos.push_back({file, name, fold(name), modified, size});
                                known.emplace(file, index);
                                album.indices.push_back(index);
                            }
                        }
                        if (ec) album.incomplete = true;
                    }
                }
                it.increment(ec);
                if (ec) {
                    album.incomplete = true;
                    break;
                }
            }
        }
    }
    return result;
}

// Compare numeric runs by length before digits. No integer conversion or
// overflow, even for long camera-generated names.
static bool naturalLess(std::string_view a, std::string_view b) {
    std::size_t i = 0, j = 0;
    auto digit = [](char c) { return c >= '0' && c <= '9'; };
    while (i < a.size() && j < b.size()) {
        if (digit(a[i]) && digit(b[j])) {
            while (i < a.size() && a[i] == '0') ++i;
            while (j < b.size() && b[j] == '0') ++j;
            const auto startA = i, startB = j;
            while (i < a.size() && digit(a[i])) ++i;
            while (j < b.size() && digit(b[j])) ++j;
            const auto lenA = i - startA, lenB = j - startB;
            if (lenA != lenB) return lenA < lenB;
            const int cmp = a.substr(startA, lenA).compare(b.substr(startB, lenB));
            if (cmp != 0) return cmp < 0;
        } else {
            if (a[i] != b[j]) return static_cast<unsigned char>(a[i]) < static_cast<unsigned char>(b[j]);
            ++i;
            ++j;
        }
    }
    if (i == a.size() && j == b.size()) return a < b;
    return i == a.size();
}

std::vector<std::size_t> selectPhotos(const Catalog& catalog, const Library& library,
                                      const Filter& filter) {
    std::vector<std::size_t> matches;
    const auto query = fold(filter.query);
    auto consider = [&](std::size_t i) {
        const auto& photo = catalog.photos[i];
        if (filter.section == Section::Favorites && !library.favorites.count(photo.path)) return;
        if (query.empty() || photo.searchName.find(query) != std::string::npos) matches.push_back(i);
    };
    if (filter.section == Section::Folder) {
        if (filter.folder < catalog.albums.size()) {
            for (auto i : catalog.albums[filter.folder].indices) consider(i);
        }
    } else {
        for (std::size_t i = 0; i < catalog.photos.size(); ++i) consider(i);
    }
    std::sort(matches.begin(), matches.end(), [&](std::size_t i, std::size_t j) {
        const auto& a = catalog.photos[i];
        const auto& b = catalog.photos[j];
        if (a.modified != b.modified) {
            if (library.order == Order::Newest) return a.modified > b.modified;
            if (library.order == Order::Oldest) return a.modified < b.modified;
        }
        if (a.searchName != b.searchName) {
            if (library.order == Order::NameDescending) return naturalLess(b.searchName, a.searchName);
            return naturalLess(a.searchName, b.searchName);
        }
        return a.path < b.path;
    });
    return matches;
}

std::string formatTime(fs::file_time_type value) {
    using namespace std::chrono;
    using Clock = fs::file_time_type::clock;
    auto when = system_clock::to_time_t(system_clock::now() +
        duration_cast<system_clock::duration>(value - Clock::now()));
    std::tm local{};
#ifdef _WIN32
    if (localtime_s(&local, &when) != 0) return "—";
#else
    if (!localtime_r(&when, &local)) return "—";
#endif
    std::ostringstream stream;
    stream << std::put_time(&local, "%Y-%m-%d  %H:%M");
    return stream.str();
}

std::string formatSize(std::uintmax_t bytes) {
    const char* units[] = {"B", "KB", "MB", "GB", "TB"};
    double size = static_cast<double>(bytes);
    std::size_t unit = 0;
    while (size >= 1024 && unit < 4) {
        ++unit;
        size /= 1024;
    }
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(unit ? 1 : 0) << size << " " << units[unit];
    return stream.str();
}

} // namespace zhitou
