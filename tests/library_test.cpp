#include "library.hpp"

#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace zhitou;

#define CHECK(test) do { if (!(test)) throw std::runtime_error(#test); } while (false)

struct Fixture {
    fs::path dir = fs::current_path() / fs::u8path("枝头 test " +
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Fixture() { CHECK(fs::create_directory(dir)); }
    ~Fixture() {
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
};

int main() try {
    Fixture fixture;
    const auto& base = fixture.dir;
    const auto sub = base / fs::u8path("春日 相册");
    fs::create_directory(sub);
    const auto a = base / "IMG_2.JPG";
    const auto b = sub / "img_10.jpg";
    const auto c = sub / fs::u8path("海边.png");
    std::ofstream(a) << "a";
    std::ofstream(b) << "bb";
    std::ofstream(c) << "ccc";
    std::ofstream(sub / "ignored.jpg.txt") << "ignored";
    auto now = fs::file_time_type::clock::now();
    fs::last_write_time(a, now - std::chrono::hours(2));
    fs::last_write_time(b, now - std::chrono::hours(1));
    fs::last_write_time(c, now);
    auto file = base / "zhitou.cache";
    Library lib;
    CHECK(loadLibrary(file, lib) == LoadResult::Missing);
    CHECK(lib.add(base) == 0);
    CHECK(lib.add(sub) == 1);
    CHECK(lib.add(sub / "..") == 0);
    CHECK(lib.add(sub / "") == 1);
    CHECK(lib.add(base / "offline") == 2);
    CHECK(lib.folders.size() == 3);
    CHECK(scanFolders(lib.folders, [] { return true; }).photos.empty());
    const auto catalog = scanFolders(lib.folders);
    CHECK(catalog.photos.size() == 3);
    CHECK(catalog.albums.size() == 3);
    CHECK(catalog.albums[0].indices.size() == 3);
    CHECK(catalog.albums[1].indices.size() == 2);
    CHECK(catalog.albums[2].offline);
    const auto all = selectPhotos(catalog, lib, {});
    CHECK(catalog.photos[all.front()].path == c);
    CHECK(catalog.photos[all.front()].bytes == 3);
    CHECK(catalog.photos[all.back()].path == a);
    CHECK(selectPhotos(catalog, lib, {Section::Folder, 1, "海"}).size() == 1);
    CHECK(selectPhotos(catalog, lib, {Section::Folder, 2, ""}).empty());
    lib.order = Order::Oldest;
    CHECK(catalog.photos[selectPhotos(catalog, lib, {}).front()].path == a);
    lib.order = Order::Name;
    auto match = selectPhotos(catalog, lib, {Section::All, 0, "IMG"});
    CHECK(match.size() == 2 && catalog.photos[match[0]].path == a);
    lib.order = Order::NameDescending;
    CHECK(catalog.photos[selectPhotos(catalog, lib, {Section::All, 0, "img"}).front()].path == b);

    lib.density = 2;
    lib.dark = true;
    lib.toggleFavorite(a);
    lib.toggleFavorite(c);
    CHECK(selectPhotos(catalog, lib, {Section::Favorites}).size() == 2);
    CHECK(saveLibrary(file, lib));
    Library restored;
    CHECK(loadLibrary(file, restored) == LoadResult::Loaded);
    CHECK(restored.folders == lib.folders && restored.favorites == lib.favorites);
    CHECK(restored.order == lib.order && restored.density == 2 && restored.dark);
    restored.remove(0);
    CHECK(restored.folders.size() == 2);
    CHECK(restored.favorites.size() == 1 && restored.favorites.count(c));
    CHECK(fs::exists(a) && fs::exists(b) && fs::exists(c));
    CHECK(saveLibrary(file, restored));
    CHECK(loadLibrary(file, lib) == LoadResult::Loaded && lib.folders == restored.folders);
    std::ofstream(file) << "Zhitou-1 0 1 1\nfolder \"truncated";
    CHECK(loadLibrary(file, lib) == LoadResult::Invalid && lib.folders == restored.folders);
    std::ofstream(file) << "Zhitou-1 7 3 0\nend\n";
    CHECK(loadLibrary(file, lib) == LoadResult::Invalid);
    CHECK(!saveLibrary(base / "no-parent" / "test.cache", lib));
    CHECK(!saveLibrary(sub, lib) && fs::is_directory(sub));
    CHECK(cacheLocation().filename() == "zhitou.cache");
    CHECK(cacheLocation().is_absolute());
    CHECK(formatSize(1024) == "1.0 KB");
    CHECK(!formatTime(now).empty());
    std::cout << "library: ok\n";
} catch (const std::exception& e) {
    std::cerr << "library: failed: " << e.what() << '\n';
    return 1;
}
