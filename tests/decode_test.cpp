#include "decode.hpp"

#include <filesystem>
#include <iostream>

#define CHECK(test) do { if (!(test)) { std::cerr << "Failed: " << #test << '\n'; return 1; } } while (false)

int main(int argc, char** argv) {
    CHECK(argc == 2);
    using zhitou::decodePhoto;
    const auto dir = std::filesystem::u8path(argv[1]);
    const auto jpeg = dir / "rotated.jpg";
    const auto png = dir / "reference.png";
    auto image = decodePhoto(jpeg, 40);
    CHECK(image.originalWidth == 48 && image.originalHeight == 80);
    CHECK(image.width == 24 && image.height == 40);
    CHECK(image.rgba.size() == 24 * 40 * 4);
    // EXIF 6: the red left half goes on top and the blue half on the bottom.
    CHECK(image.rgba[0] > 170 && image.rgba[2] < 60 && image.rgba[3] == 255);
    CHECK(image.rgba[image.rgba.size() - 2] > 180);
    image = decodePhoto(png, 4096);
    CHECK(image.width == 80 && image.height == 48);
    CHECK(image.rgba[0] == 210 && image.rgba[1] == 12 && image.rgba[2] == 16);
    CHECK(decodePhoto(png, 1).rgba.size() == 4);
    CHECK(decodePhoto(png, 0).rgba.empty());
    CHECK(decodePhoto(dir / "missing.jpg", 32).rgba.empty());
    CHECK(decodePhoto(dir.parent_path() / "decode_test.cpp", 100).rgba.empty());
    std::cout << "decode: ok\n";
}
