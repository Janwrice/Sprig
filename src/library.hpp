#pragma once

#include <filesystem>
#include <functional>
#include <set>
#include <string>
#include <vector>

namespace zhitou {
namespace fs = std::filesystem;

// Paths stay native until they cross the UI or cache boundary.
struct PathLess {
    bool operator()(const fs::path& a, const fs::path& b) const;
};
using Paths = std::set<fs::path, PathLess>;
bool samePath(const fs::path& a, const fs::path& b);
fs::path normalizeFolder(const fs::path& folder);
std::string displayName(const fs::path& folder);

enum class Order { Newest, Oldest, Name, NameDescending };
struct Library {
    std::vector<fs::path> folders;
    Paths favorites;
    Order order = Order::Newest;
    int density = 1;
    bool dark = false;

    std::size_t add(const fs::path& folder);
    void remove(std::size_t index);
    void toggleFavorite(const fs::path& path);
};

fs::path cacheLocation();
enum class LoadResult { Missing, Loaded, Invalid };
LoadResult loadLibrary(const fs::path& file, Library& library);
bool saveLibrary(const fs::path& file, const Library& library);

struct Photo {
    fs::path path;
    std::string name;
    std::string searchName;
    fs::file_time_type modified;
    std::uintmax_t bytes;
};

struct Album {
    std::vector<std::size_t> indices;
    bool offline = false;
    bool incomplete = false;
};

struct Catalog {
    std::vector<Photo> photos;
    std::vector<Album> albums;
};

enum class Section { All, Favorites, Folder };
struct Filter {
    Section section = Section::All;
    std::size_t folder = 0;
    std::string query;
};

Catalog scanFolders(const std::vector<fs::path>& folders,
                    const std::function<bool()>& canceled = {});
std::vector<std::size_t> selectPhotos(const Catalog& catalog, const Library& library,
                                      const Filter& filter);
std::string formatTime(fs::file_time_type value);
std::string formatSize(std::uintmax_t bytes);

} // namespace zhitou
