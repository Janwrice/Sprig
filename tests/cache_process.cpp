#include "library.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

using namespace zhitou;

#define CHECK(test) do { if (!(test)) { std::cerr << "Failed: " << #test << '\n'; return 1; } } while (false)

// CTest launches this probe twice in a private executable directory, with
// different working directories, just as a shortcut and Explorer might.
int main(int argc, char** argv) {
    CHECK(argc == 2);
    const auto cache = cacheLocation();
    const auto home = cache.parent_path();
    CHECK(home.is_absolute() && home != fs::current_path());
    CHECK(home.filename() == "cache-probe");
    CHECK(cache.filename() == "zhitou.cache");
    const auto root = home / fs::u8path("春天 2026");
    const auto sub = root / fs::u8path("枝上");
    const auto original = sub / fs::u8path("日光 01.jpg");
    Library library;
    if (std::string(argv[1]) == "write") {
        fs::create_directories(sub);
        std::ofstream(original) << "fixture";
        CHECK(library.add(root) == 0 && library.add(sub) == 1);
        library.toggleFavorite(original);
        library.order = Order::Name;
        library.density = 0;
        library.dark = true;
        CHECK(saveLibrary(cache, library));
        CHECK(fs::is_regular_file(home / "zhitou.cache"));
    } else {
        CHECK(std::string(argv[1]) == "read");
        CHECK(loadLibrary(cache, library) == LoadResult::Loaded);
        CHECK(library.folders.size() == 2 && library.favorites.count(original));
        CHECK(library.order == Order::Name && library.density == 0 && library.dark);
        const auto catalog = scanFolders(library.folders);
        CHECK(catalog.albums.size() == 2 && catalog.photos.size() == 1);
        CHECK(selectPhotos(catalog, library, {Section::Favorites}).size() == 1);
        CHECK(selectPhotos(catalog, library, {Section::Folder, 1, "日光"}).size() == 1);
        CHECK(samePath(catalog.photos[0].path, original));
        CHECK(fs::remove(cache));
        CHECK(fs::remove(original));
        CHECK(fs::remove(sub));
        CHECK(fs::remove(root));
    }
}
