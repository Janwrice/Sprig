// SPDX-License-Identifier: GPL-3.0-or-later
#include "exif.hpp"

#include <cassert>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>

namespace fs = std::filesystem;
using namespace std::string_literals;

static std::string bytes(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    assert(in);
    return {std::istreambuf_iterator<char>(in), {}};
}

int main(int argc, char** argv) {
    assert(argc == 2);
    const auto fixture = fs::u8path(argv[1]);
    const auto original = bytes(fixture);
    const auto when = fs::last_write_time(fixture);
    assert(sprig::readOrientation(fixture.u8string()) == 6);
    const auto result = sprig::readExif(fixture.u8string());
    assert(result.orientation == 6);
    assert(result.fields.size() == 24);
    const std::map<std::string, std::string> tags(result.fields.begin(), result.fields.end());
    assert(tags.at("拍摄时间") == "2025-04-18 09:32:05 +08:00");
    assert(tags.at("相机品牌") == "Sprig Lab");
    assert(tags.at("相机型号") == "Sprig S1");
    assert(tags.at("光圈") == "f/2.8");
    assert(tags.at("曝光时间") == "1/125 s");
    assert(tags.at("曝光补偿") == "-0.33 EV");
    assert(tags.at("ISO 感光度") == "200");
    assert(tags.at("焦距") == "35 mm");
    assert(tags.at("纬度") == "30.25° N");
    assert(tags.at("经度") == "120.15° E");
    assert(tags.at("海拔") == "21.5 m");
    assert(tags.at("定位时间") == "01:32:05 UTC");
    assert(bytes(fixture) == original && fs::last_write_time(fixture) == when);

    const auto unique = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto tmp = fs::temp_directory_path() / fs::u8path("枝头-" + std::to_string(unique) + ".jpg");
    assert(!fs::exists(tmp));
    assert(sprig::readExif(tmp.u8string()).fields.empty());
    auto check = [&](const std::string& data) {
        std::ofstream(tmp, std::ios::binary).write(data.data(), data.size());
        auto info = sprig::readExif(tmp.u8string());
        assert(sprig::readOrientation(tmp.u8string()) == info.orientation);
        assert(data == bytes(tmp));
        return info;
    };
    // Big-endian TIFF with a single, inline SHORT (orientation = 8).
    auto tiff = "MM\0*\0\0\0\x08\0\x01\x01\x12\0\x03\0\0\0\x01\0\x08\0\0\0\0\0\0"s;
    assert(tiff.size() == 26 && check(tiff).orientation == 8);
    auto png = "\x89PNG\r\n\x1a\n\0\0\0\x1a"s + "eXIf" + tiff + "\0\0\0\0"s;
    assert(check(png).orientation == 8);
    // Odd-length RIFF chunk, padding, then a bare TIFF or an Exif prefix.
    auto riff = "RIFF\x30\0\0\0WEBPJUNK\x01\0\0\0z\0EXIF\x1a\0\0\0"s + tiff;
    assert(check(riff).orientation == 8);
    auto prefixed = "RIFF\x2c\0\0\0WEBPEXIF\x20\0\0\0Exif\0\0"s + tiff;
    assert(check(prefixed).orientation == 8);
    auto jpeg = "\xff\xd8\xff\xe1\0\x06XMP!\xff\xe1\0\x22" "Exif\0\0"s + tiff;
    assert(check(jpeg).orientation == 8);
    for (std::size_t n = 0; n < jpeg.size(); ++n)
        assert(check(jpeg.substr(0, n)).fields.empty());
    assert(check("RIFF\xff\xff\xff\xffWEBP"s).fields.empty());
    assert(check("II*\0\xff\xff\xff\xff\0\0\0\0"s).fields.empty());
    assert(check(png.substr(0, png.size() - 1)).fields.empty());
    assert(check(riff.substr(0, riff.size() - 1)).fields.empty());
    // Reject overlarge field counts, invalid directions, and out-of-block values.
    auto invalid = tiff;
    invalid[19] = 9;
    assert(check(invalid).orientation == 1);
    invalid = tiff;
    invalid.replace(14, 4, 4, '\xff');
    assert(check(invalid).fields.empty());
    invalid = tiff;
    invalid.replace(8, 2, 2, '\xff');
    assert(check(invalid).fields.empty());
    auto outside = jpeg;
    auto p = outside.size() - 26;
    outside.replace(p + 10, 12, "\x01\x0f\0\x02\0\0\0\x06\0\0\0\x1a"s);
    assert(check(outside + "Brand\0"s).fields.empty());
    // Null denominator, and a UTF-16LE XP title nested in a big-endian TIFF.
    auto rational = "II*\0\x08\0\0\0\x01\0\x12\x01\x05\0\x01\0\0\0\x1a\0\0\0\0\0\0\0\x01\0\0\0\0\0\0\0"s;
    assert(check(rational).fields.empty());
    auto title = tiff;
    title.replace(10, 12, "\x9c\x9b\0\x01\0\0\0\x06\0\0\0\x1a"s);
    assert(check(title + "\x9d\x67\x34\x59\0\0"s).fields.at(0).second == "枝头");
    // A camera may supply only APEX shutter and aperture values.
    auto apex = tiff;
    apex.replace(10, 12, "\x87\x69\0\x04\0\0\0\x01\0\0\0\x1a"s);
    apex += "\0\x03"s;
    apex += "\x90\0\0\x07\0\0\0\x04" "0232"s;
    apex += "\x92\x01\0\x0a\0\0\0\x01\0\0\0\x44"s;
    apex += "\x92\x02\0\x05\0\0\0\x01\0\0\0\x4c"s;
    apex += "\0\0\0\0"s;
    apex += "\0\0\0\x07\0\0\0\x01\0\0\0\x03\0\0\0\x01"s;
    auto fallback = check(apex);
    assert(fallback.fields.at(0).second == "1/128 s");
    assert(fallback.fields.at(1).second == "f/2.83");
    assert(fallback.fields.at(2).second == "2.32");
    fs::remove(tmp);
    std::cout << "EXIF tests passed (" << tags.size() << " JPEG fields).\n";
}
