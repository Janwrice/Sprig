// SPDX-License-Identifier: GPL-3.0-or-later
#include "exif.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <optional>
#include <system_error>

namespace sprig {
namespace {

using Byte = std::uint8_t;
using Bytes = std::vector<Byte>;
using Offset = std::uint64_t;

std::uint16_t u16(const Byte* p, bool le) {
    return le ? p[0] | (p[1] << 8) : (p[0] << 8) | p[1];
}

std::uint32_t u32(const Byte* p, bool le) {
    auto a = std::uint32_t(u16(p, le)), b = std::uint32_t(u16(p + 2, le));
    return le ? a | (b << 16) : (a << 16) | b;
}

// Never read image data into memory. Even standalone TIFF can have its IFD
// after a very large strip, so use bounded random access rather than a prefix.
struct Reader {
    std::ifstream in;
    Offset length = 0;

    explicit Reader(const std::filesystem::path& path)
        : in(path, std::ios::binary | std::ios::ate) {
        auto end = in.tellg();
        if (end > 0) length = static_cast<Offset>(end);
    }

    bool read(Offset pos, Byte* data, std::size_t n) {
        if (pos > length || n > length - pos) return false;
        return bool(in.seekg(static_cast<std::streamoff>(pos))
                       .read(reinterpret_cast<char*>(data), n));
    }
};

struct Block {
    Offset start = 0, length = 0;
};

// All TIFF offsets must be relative to, and end within, this one metadata
// block. The container may also hold XMP, previews or unrelated image chunks.
Block locate(Reader& file) {
    Byte h[12];
    if (!file.read(0, h, 12)) return {};
    if (!std::memcmp(h, "MM\0*", 4) || !std::memcmp(h, "II*\0", 4))
        return {0, file.length};
    constexpr unsigned maxChunks = 4096;
    if (h[0] == 0xff && h[1] == 0xd8) {
        Offset pos = 2;
        for (unsigned i = 0; i < maxChunks && file.read(pos, h, 4); ++i) {
            if (h[0] != 0xff || h[1] == 0xda || h[1] == 0xd9) break;
            if (h[1] == 0xff) { ++pos; continue; }
            if (h[1] == 1 || (h[1] >= 0xd0 && h[1] <= 0xd7)) {
                pos += 2;
                continue;
            }
            const unsigned size = u16(h + 2, false);
            if (size < 2 || size > file.length - pos - 2) break;
            if (h[1] == 0xe1 && size >= 16 && file.read(pos + 4, h, 6)
                && !std::memcmp(h, "Exif\0\0", 6))
                return {pos + 10, size - 8};
            pos += size + 2;
        }
    } else if (!std::memcmp(h, "\x89PNG\r\n\x1a\n", 8)) {
        Offset pos = 8;
        for (unsigned i = 0; i < maxChunks && file.read(pos, h, 8); ++i) {
            const Offset size = u32(h, false);
            if (size + 12 > file.length - pos || !std::memcmp(h + 4, "IEND", 4)) break;
            if (!std::memcmp(h + 4, "eXIf", 4)) return {pos + 8, size};
            pos += size + 12;
        }
    } else if (!std::memcmp(h, "RIFF", 4) && !std::memcmp(h + 8, "WEBP", 4)) {
        const Offset end = Offset(u32(h + 4, true)) + 8;
        if (end > file.length) return {};
        Offset pos = 12;
        for (unsigned i = 0; i < maxChunks && pos + 8 <= end && file.read(pos, h, 8); ++i) {
            const Offset size = u32(h + 4, true);
            pos += 8;
            if (size > end - pos) break;
            if (!std::memcmp(h, "EXIF", 4)) {
                if (size >= 6 && file.read(pos, h, 6) && !std::memcmp(h, "Exif\0\0", 6))
                    return {pos + 6, size - 6};
                return {pos, size};
            }
            pos += size + (size & 1);
        }
    }
    return {};
}

// Text is untrusted, including nominally ASCII values containing UTF-8.
void append(std::string& out, unsigned cp) {
    if (cp < 32 || (cp >= 127 && cp < 160)) cp = ' ';
    if ((cp >= 0xd800 && cp <= 0xdfff) || cp > 0x10ffff) cp = 0xfffd;
    if (cp < 0x80) {
        out += static_cast<char>(cp);
        return;
    }
    int tail = cp < 0x800 ? 1 : cp < 0x10000 ? 2 : 3;
    out += static_cast<char>((0xff << (7 - tail)) | (cp >> (tail * 6)));
    while (tail--) out += static_cast<char>(0x80 | ((cp >> (tail * 6)) & 63));
}

std::string decodeText(const Bytes& data, std::size_t i = 0, bool wide = false, bool le = true) {
    std::string out;
    if (wide && i + 2 <= data.size()) {
        auto bom = u16(data.data() + i, false);
        if (bom == 0xfffe || bom == 0xfeff) {
            le = bom == 0xfffe;
            i += 2;
        }
    }
    while (i < data.size() && out.size() < 1024) {
        unsigned cp;
        if (wide) {
            if (i + 2 > data.size()) break;
            cp = u16(data.data() + i, le);
            i += 2;
            if (cp >= 0xd800 && cp <= 0xdbff && i + 2 <= data.size()) {
                auto low = u16(data.data() + i, le);
                if (low >= 0xdc00 && low <= 0xdfff) {
                    cp = 0x10000 + ((cp - 0xd800) << 10) + low - 0xdc00;
                    i += 2;
                }
            }
        } else {
            cp = data[i++];
            if (cp >= 0xc2 && cp <= 0xf4) {
                unsigned n = cp < 0xe0 ? 1 : cp < 0xf0 ? 2 : 3;
                unsigned decoded = cp & (63 >> n);
                unsigned j = 0;
                while (j < n && i + j < data.size() && (data[i + j] & 0xc0) == 0x80) {
                    decoded = (decoded << 6) | (data[i + j++] & 63);
                }
                if (j == n && decoded >= (n == 1 ? 128u : n == 2 ? 2048u : 65536u)) {
                    cp = decoded;
                    i += j;
                }
            }
        }
        if (!cp) break;
        append(out, cp);
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

struct Field {
    unsigned type = 0;
    bool le = false;
    Bytes data;

    std::optional<double> number(unsigned index = 0) const {
        const auto* p = data.data();
        if (index == 0) {
            if (type == 1) return p[0];
            if (type == 3) return u16(p, le);
            if (type == 4) return u32(p, le);
            if (type == 9) return static_cast<std::int32_t>(u32(p, le));
        }
        if ((type == 5 || type == 10) && index < data.size() / 8) {
            auto value = [&](const Byte* q) -> double {
                auto v = u32(q, le);
                return type == 10 ? double(static_cast<std::int32_t>(v)) : double(v);
            };
            p += index * 8;
            if (auto den = value(p + 4)) return value(p) / den;
        }
        return {};
    }

    std::string text() const {
        if (type == 2 || type == 129) return decodeText(data);
        if (type == 7 && data.size() > 8) {
            if (!std::memcmp(data.data(), "UNICODE\0", 8)) return decodeText(data, 8, true, le);
            if (!std::memcmp(data.data(), "ASCII\0\0\0", 8) ||
                !std::memcmp(data.data(), "\0\0\0\0\0\0\0\0", 8)) return decodeText(data, 8);
        }
        return {};
    }
};

struct Tiff {
    Reader& file;
    Block block;
    bool le;

    bool read(Offset pos, Byte* data, std::size_t n) const {
        if (pos > block.length || n > block.length - pos) return false;
        return file.read(block.start + pos, data, n);
    }
};

// Only follow the primary, Exif and GPS directories, once each. Do not
// traverse linked IFD chains or maker-specific structures.
struct Directory {
    const Tiff& tiff;
    Bytes entries;

    Directory(const Tiff& t, Offset pos) : tiff(t) {
        Byte n[2];
        if (pos < 8 || !t.read(pos, n, 2)) return;
        auto count = u16(n, t.le);
        if (!count || count > 1024) return;
        entries.resize(12 * count);
        if (!t.read(pos + 2, entries.data(), entries.size())) entries.clear();
    }

    Field get(unsigned tag) const {
        const bool le = tiff.le;
        for (std::size_t i = 0; i < entries.size(); i += 12) {
            auto p = entries.data() + i;
            if (u16(p, le) != tag) continue;
            auto type = u16(p + 2, le);
            unsigned width;
            switch (type) {
            case 1: case 2: case 7: case 129: width = 1; break;
            case 3: width = 2; break;
            case 4: case 9: width = 4; break;
            case 5: case 10: width = 8; break;
            default: return {};
            }
            auto n = Offset(u32(p + 4, le)) * width;
            if (!n || n > 4096) return {};
            Field f{type, le, Bytes(static_cast<std::size_t>(n))};
            if (n <= 4) std::copy_n(p + 8, f.data.size(), f.data.begin());
            else if (!tiff.read(u32(p + 8, le), f.data.data(), f.data.size())) return {};
            return f;
        }
        return {};
    }

    Offset pointer(unsigned tag) const {
        const auto f = get(tag);
        return f.type == 4 && f.data.size() == 4 ? u32(f.data.data(), f.le) : 0;
    }
};

std::string decimal(double v, int precision = 2) {
    char buffer[48];
    int n = std::snprintf(buffer, sizeof buffer, "%.*f", precision, v);
    if (n <= precision || n >= int(sizeof buffer)) return {};
    std::string s(buffer, n);
    // The UI uses a decimal point even when the process locale differs.
    auto separator = s.find_first_not_of("-0123456789");
    if (separator == std::string::npos || separator >= s.size() - precision) return {};
    s.replace(separator, s.size() - precision - separator, ".");
    while (s.back() == '0') s.pop_back();
    if (s.back() == '.') s.pop_back();
    if (s == "-0") return "0";
    return s;
}

std::string timestamp(const Directory& dir, unsigned tag, unsigned subSec = 0, unsigned zone = 0) {
    auto s = dir.get(tag).text();
    if (s.size() >= 10 && s[4] == ':' && s[7] == ':') s[4] = s[7] = '-';
    if (s.empty()) return {};
    if (subSec) {
        auto extra = dir.get(subSec).text();
        if (!extra.empty()) s += "." + extra;
    }
    if (zone) {
        auto offset = dir.get(zone).text();
        if (!offset.empty()) s += " " + offset;
    }
    return s;
}

std::string location(const Directory& gps, unsigned tag, unsigned limit) {
    auto v = gps.get(tag);
    auto d = v.number(), m = v.number(1), s = v.number(2);
    if (!d || !m || !s || *m < 0 || *m >= 60 || *s < 0 || *s >= 60) return {};
    auto degrees = *d + *m / 60 + *s / 3600;
    if (degrees < 0 || degrees > limit) return {};
    auto ref = gps.get(tag - 1).text();
    if (limit == 90 ? ref != "N" && ref != "S" : ref != "E" && ref != "W") return {};
    return decimal(degrees, 6) + "° " + ref;
}

void details(Exif& exif, const Directory& main, const Directory& camera, const Directory& gps) {
    auto add = [&](const char* label, std::string value) {
        if (!value.empty()) exif.fields.emplace_back(label, std::move(value));
    };
    auto number = [&](unsigned tag, const char* label, const char* unit = "") {
        if (auto v = camera.get(tag).number()) add(label, decimal(*v) + unit);
    };
    auto choice = [&](unsigned tag, const char* label, std::initializer_list<const char*> names) {
        auto v = camera.get(tag).number();
        if (v && *v >= 0 && *v < names.size() && *v == std::floor(*v))
            add(label, names.begin()[static_cast<std::size_t>(*v)]);
    };

    add("拍摄时间", timestamp(camera, 0x9003, 0x9291, 0x9011));
    add("相机品牌", main.get(0x10f).text());
    add("相机型号", main.get(0x110).text());
    add("镜头品牌", camera.get(0xa433).text());
    add("镜头型号", camera.get(0xa434).text());
    auto exposure = camera.get(0x829a).number();
    if (!exposure) {
        if (auto tv = camera.get(0x9201).number(); tv && std::abs(*tv) <= 30)
            exposure = std::exp2(-*tv);
    }
    if (exposure && *exposure > 0) {
        double speed = std::round(1 / *exposure);
        if (*exposure < 1 && std::abs(speed * *exposure - 1) < 0.005)
            add("曝光时间", "1/" + decimal(speed) + " s");
        else add("曝光时间", decimal(*exposure, 6) + " s");
    }
    auto aperture = camera.get(0x829d).number();
    if (!aperture) {
        if (auto av = camera.get(0x9202).number(); av && std::abs(*av) <= 20)
            aperture = std::exp2(*av / 2);
    }
    if (aperture && *aperture > 0) add("光圈", "f/" + decimal(*aperture));
    auto iso = camera.get(0x8827).number();
    if (!iso || *iso == 65535) iso = camera.get(0x8833).number();
    if (iso) add("ISO 感光度", decimal(*iso));
    number(0x8831, "标准感光度");
    number(0x8832, "推荐曝光指数");
    number(0xa215, "曝光指数");
    number(0x920a, "焦距", " mm");
    if (auto v = camera.get(0xa405).number(); v && *v > 0) add("等效焦距", decimal(*v) + " mm");
    number(0x9204, "曝光补偿", " EV");
    choice(0xa402, "曝光模式", {"自动", "手动", "包围曝光"});
    choice(0x8822, "曝光程序", {"未定义", "手动", "程序自动", "光圈优先", "快门优先",
                                    "创意", "运动", "人像", "风景"});
    choice(0x9207, "测光模式", {"未知", "平均", "中央重点", "点测", "多点", "矩阵", "局部"});
    choice(0xa403, "白平衡", {"自动", "手动"});
    if (auto v = camera.get(0x9209).number(); v && *v >= 0 && *v <= 65535)
        add("闪光灯", (static_cast<int>(*v) & 1) ? "已闪光" : "未闪光");
    if (auto v = camera.get(0xa001).number())
        add("色彩空间", *v == 1 ? "sRGB" : *v == 2 ? "Adobe RGB" : "未标定");
    choice(0xa406, "场景类型", {"标准", "风景", "人像", "夜景"});
    choice(0xa408, "对比度", {"标准", "柔和", "强烈"});
    choice(0xa409, "饱和度", {"标准", "低", "高"});
    choice(0xa40a, "锐度", {"标准", "柔和", "锐利"});
    if (auto v = camera.get(0xa404).number(); v && *v > 0) add("数码变焦", decimal(*v) + "×");
    auto distance = camera.get(0x9206);
    if (auto v = distance.number(); v && *v > 0) {
        bool far = distance.type == 5 && u32(distance.data.data(), distance.le) == 0xffffffff;
        add("对焦距离", far ? "无穷远" : decimal(*v) + " m");
    }
    choice(0xa40c, "主体距离", {"未知", "微距", "近景", "远景"});
    add("纬度", location(gps, 2, 90));
    add("经度", location(gps, 4, 180));
    if (auto h = gps.get(6).number())
        add("海拔", decimal(gps.get(5).number() == 1 ? -*h : *h) + " m");
    add("定位日期", timestamp(gps, 29));
    auto clock = gps.get(7);
    if (auto h = clock.number(), m = clock.number(1), s = clock.number(2);
        h && m && s && *h >= 0 && *h < 24 && *m >= 0 && *m < 60 && *s >= 0 && *s < 61) {
        auto digits = [](double v) { return (v < 10 ? "0" : "") + decimal(v); };
        add("定位时间", digits(*h) + ":" + digits(*m) + ":" + digits(*s) + " UTC");
    }
    add("坐标基准", gps.get(18).text());
    add("卫星信息", gps.get(8).text());
    if (auto v = gps.get(11).number()) add("精度因子", decimal(*v));
    if (auto v = gps.get(13).number()) {
        auto unit = gps.get(12).text();
        add("移动速度", decimal(*v) + (unit == "M" ? " mph" : unit == "N" ? " kn" : " km/h"));
    }
    add("定位方式", gps.get(27).text());
    add("地区信息", gps.get(28).text());
    if (auto v = gps.get(17).number()) add("拍摄方位", decimal(*v) + "°");
    if (auto v = gps.get(31).number()) add("水平误差", decimal(*v) + " m");

    add("作者", main.get(0x13b).text());
    add("文档名", main.get(0x10d).text());
    add("主机名称", main.get(0x13c).text());
    add("版权", main.get(0x8298).text());
    add("图片描述", main.get(0x10e).text());
    add("用户备注", camera.get(0x9286).text());
    add("软件", main.get(0x131).text());
    add("数字化时间", timestamp(camera, 0x9004, 0x9292, 0x9012));
    add("EXIF 修改", timestamp(main, 0x132));
    add("相机所有者", camera.get(0xa430).text());
    add("机身序列号", camera.get(0xa431).text());
    add("镜头序列号", camera.get(0xa435).text());
    if (auto version = camera.get(0x9000).data; version.size() == 4 &&
        std::all_of(version.begin(), version.end(), [](Byte c) { return c >= '0' && c <= '9'; })) {
        auto s = decodeText(version);
        s.insert(2, ".");
        add("EXIF 版本", s.front() == '0' ? s.substr(1) : s);
    }
    constexpr const char* xp[] = {"标题", "备注", "Windows 作者", "关键词", "主题"};
    for (unsigned i = 0; i < 5; ++i) add(xp[i], decodeText(main.get(0x9c9b + i).data, 0, true));
    if (auto v = main.get(0x4746).number()) add("星级", decimal(*v));
}

Exif parse(const std::string& path, bool onlyOrientation) {
    Exif result;
    if (path.empty() || path.find('\0') != std::string::npos) return result;
    Reader file{std::filesystem::u8path(path)};
    Tiff t{file, locate(file), false};
    Byte header[8];
    if (!t.read(0, header, 8)) return result;
    t.le = !std::memcmp(header, "II*\0", 4);
    if (!t.le && std::memcmp(header, "MM\0*", 4)) return result;
    const Directory main(t, u32(header + 4, t.le));
    const auto angle = main.get(0x112).number();
    const bool valid = angle && *angle >= 1 && *angle <= 8 && std::floor(*angle) == *angle;
    if (valid) result.orientation = static_cast<int>(*angle);
    if (onlyOrientation) return result;
    details(result, main, Directory(t, main.pointer(0x8769)), Directory(t, main.pointer(0x8825)));
    if (valid) {
        constexpr const char* labels[] = {"正常", "水平镜像", "旋转 180°", "垂直镜像",
                                          "转置", "顺时针 90°", "反向转置", "逆时针 90°"};
        result.fields.emplace_back("方向", labels[result.orientation - 1]);
    }
    return result;
}

} // namespace

Exif readExif(const std::string& path) {
    try { return parse(path, false); }
    catch (const std::system_error&) { return {}; }
}

int readOrientation(const std::string& path) {
    try { return parse(path, true).orientation; }
    catch (const std::system_error&) { return 1; }
}

} // namespace sprig
