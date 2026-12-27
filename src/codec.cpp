// SPDX-License-Identifier: MIT
#include "codec.hpp"
#include "exif.hpp"

#include "3rd/nanosvgrast.h"
#include "3rd/stb_image.h"
#include <png.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <fcntl.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <io.h>
#include <share.h>
#else
#include <unistd.h>
#endif

#if defined(_WIN32) && !defined(SPRIG_TEST_PORTABLE_CODEC)
#define SPRIG_WIC
#include <windows.h>
#include <wincodec.h>
#endif

namespace sprig {
namespace {
namespace fs = std::filesystem;
using Bytes = std::vector<unsigned char>;
constexpr std::size_t MiB = 1024 * 1024;
constexpr std::size_t maxPixels = 192 * MiB / 4;
constexpr std::size_t maxFileSize = 256 * MiB;

bool fits(int width, int height, std::size_t limit = maxPixels) {
    return width > 0 && height > 0 && width <= 262144 && height <= 262144 &&
           std::uint64_t(width) * height <= limit;
}

Bitmap blank(int w, int h) {
    return {w, h, Bytes(std::size_t(w) * h * 4)};
}

void fitEdge(int& width, int& height, int edge) {
    const int longest = std::max(width, height);
    if (edge <= 0) return; // Full-resolution requests must never silently downscale.
    if (edge < longest) {
        const double factor = double(edge) / longest;
        width = std::max(1, int(std::round(width * factor)));
        height = std::max(1, int(std::round(height * factor)));
    }
    // A square high-resolution photo may exceed the memory cap even after
    // fitting the GPU's longest edge. Permit a smaller read-only preview.
    if (!fits(width, height)) {
        const double factor = std::sqrt(double(maxPixels) / width / height);
        width = std::max(1, int(width * factor));
        height = std::max(1, int(height * factor));
    }
}

Bitmap orient(const Bitmap& src, int tag) {
    if (!src) return {};
    const bool transpose = tag >= 5 && tag <= 8;
    const bool reverseX = tag == 2 || tag == 3 || tag == 6 || tag == 7;
    const bool reverseY = tag == 3 || tag == 4 || tag == 7 || tag == 8;
    Bitmap result = transpose ? blank(src.height, src.width) : blank(src.width, src.height);
    for (int y = 0; y < src.height; ++y) {
        for (int x = 0; x < src.width; ++x) {
            int u = transpose ? y : x;
            int v = transpose ? x : y;
            if (reverseX) u = result.width - 1 - u;
            if (reverseY) v = result.height - 1 - v;
            std::memcpy(&result.rgba[(std::size_t(v) * result.width + u) * 4],
                        &src.rgba[(std::size_t(y) * src.width + x) * 4], 4);
        }
    }
    return result;
}

Bytes readFile(const fs::path& path, std::size_t limit) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    const auto size = input.tellg();
    if (size <= 0 || size > std::streamoff(limit)) return {};
    Bytes bytes(static_cast<std::size_t>(size));
    input.seekg(0);
    if (!input.read(reinterpret_cast<char*>(bytes.data()), size)) return {};
    return bytes;
}

// Area samples use premultiplied RGB, while the returned bitmap is straight RGBA.
Bitmap resize(const unsigned char* source, int w, int h, int edge, bool square = false) {
    const int stride = w;
    if (square) {
        const int side = std::min(w, h);
        source += (std::size_t((h-side)/2) * stride + (w-side)/2) * 4;
        w = h = side;
    }
    int ow = w, oh = h;
    fitEdge(ow, oh, edge);
    auto out = blank(ow, oh);
    if (ow == w && oh == h) {
        for (int y = 0; y < h; ++y)
            std::memcpy(out.rgba.data() + std::size_t(y)*w*4, source + std::size_t(y)*stride*4, w*4);
        return out;
    }
    // Measure coverage in units of 1/ow and 1/oh of a source pixel. Sharing
    // fractional boundary pixels keeps fine detail even at non-integer scales.
    const auto area = std::uint64_t(w) * h;
    for (int y = 0; y < oh; ++y) {
        auto y0 = std::int64_t(y)*h, y1 = y0+h;
        int top = int(y0/oh), bottom = int((y1+oh-1)/oh);
        for (int x = 0; x < ow; ++x) {
            auto x0 = std::int64_t(x)*w, x1 = x0+w;
            int left = int(x0/ow), right = int((x1+ow-1)/ow);
            std::uint64_t sums[4] = {};
            for (int j = top; j < bottom; ++j) {
                auto sy = std::int64_t(j)*oh;
                auto dy = std::min(y1, sy+oh) - std::max(y0, sy);
                const auto* p = source + (std::size_t(j)*stride + left)*4;
                for (int i = left; i < right; ++i, p += 4) {
                    auto sx = std::int64_t(i)*ow;
                    auto dx = std::min(x1, sx+ow) - std::max(x0, sx);
                    auto alpha = std::uint64_t(dx*dy) * p[3];
                    for (int c = 0; c < 3; ++c) sums[c] += p[c] * alpha;
                    sums[3] += alpha;
                }
            }
            auto* dest = out.rgba.data() + (std::size_t(y)*ow + x)*4;
            if (sums[3]) {
                for (int c = 0; c < 3; ++c) dest[c] = static_cast<unsigned char>((sums[c]+sums[3]/2)/sums[3]);
                dest[3] = static_cast<unsigned char>((sums[3]+area/2)/area);
            }
        }
    }
    return out;
}

Bitmap rasterize(char* data, int edge, DecodeInfo& info, bool square, bool display=false) {
    std::unique_ptr<NSVGimage, decltype(&nsvgDelete)> image(
        nsvgParse(data, "px", 96.f), nsvgDelete);
    if (!image || !image->shapes ||
        !(image->width > 0 && image->width <= 262144) ||
        !(image->height > 0 && image->height <= 262144)) return {};
    info.width = int(std::ceil(image->width));
    info.height = int(std::ceil(image->height));
    info.vectorImage = true;
    int w = info.width, h = info.height;
    if (square) w = h = edge;
    else if (display && std::max(w,h) < std::min(edge,2048)) {
        const float scale = std::min(edge,2048) / std::max(image->width,image->height);
        if (!std::isfinite(scale)) return {};
        w = std::max(1,int(std::round(image->width*scale)));
        h = std::max(1,int(std::round(image->height*scale)));
    }
    else fitEdge(w, h, edge);
    if (!fits(w, h)) return {};
    std::unique_ptr<NSVGrasterizer, decltype(&nsvgDeleteRasterizer)> raster(
        nsvgCreateRasterizer(), nsvgDeleteRasterizer);
    if (!raster) return {};
    auto result = blank(w, h);
    const float scale = square ? edge / std::min(image->width, image->height)
                               : std::min(w / image->width, h / image->height);
    if (!std::isfinite(scale) || scale * std::max(image->width,image->height) > 10000000) return {};
    const float tx = square ? (w - image->width * scale) / 2 : 0;
    const float ty = square ? (h - image->height * scale) / 2 : 0;
    nsvgRasterize(raster.get(), image.get(), tx, ty, scale,
                  result.rgba.data(), w, h, w * 4);
    return result;
}

using Pixels = std::unique_ptr<unsigned char, decltype(&stbi_image_free)>;

// Decode one GIF subrectangle at a time. This avoids allocating an unbounded
// stack of full-size frames and keeps disposal-to-previous independent of stb.
Bitmap readGif(const fs::path& path, int edge, DecodeInfo& info, bool animate, bool square) {
    const auto bytes = readFile(path, 64 * MiB);
    if (bytes.size() < 13 || std::memcmp(bytes.data(), "GIF", 3)) return {};
    const auto word = [&](std::size_t at) { return bytes[at] + bytes[at+1]*256; };
    const auto palette = [](unsigned flags) -> unsigned {
        return (flags & 0x80) ? 6u << (flags & 7) : 0u;
    };
    const int w = word(6), h = word(8);
    if (!fits(w, h, 96 * MiB / 4)) return {};
    info.width = w;
    info.height = h;
    const std::size_t header = 13 + palette(bytes[10]);
    if (header >= bytes.size()) return {};
    std::size_t pos = header;
    auto skipBlocks = [&] {
        while (pos < bytes.size()) {
            const int length = bytes[pos++];
            if (!length) return true;
            pos += length;
        }
        return false;
    };
    auto canvas = blank(w, h);
    Bitmap first;
    Bytes control;
    int delay = 100, disposal = 0;
    stbi_set_flip_vertically_on_load_thread(0);
    while (pos < bytes.size()) {
        unsigned code = bytes[pos++];
        if (code == 0x3b) break;
        if (code == 0x21 && pos < bytes.size()) {
            unsigned label = bytes[pos++];
            if (label == 0xf9) {
                if (pos + 6 > bytes.size() || bytes[pos] != 4 || bytes[pos+5]) break;
                control.assign(bytes.begin()+pos-2, bytes.begin()+pos+6);
                disposal = (bytes[pos+1] >> 2) & 7;
                delay = word(pos+2) * 10;
                if (delay < 20) delay = 100;
            }
            if (!skipBlocks()) break;
            continue;
        }
        if (code != 0x2c || pos+9 > bytes.size()) break;
        const auto next = info.delays.size() + 1;
        if (next > 2048 || first.rgba.size() * next > 128 * MiB ||
            canvas.rgba.size() * next > 512 * MiB) {
            info.extraFrames.clear();
            info.delays.clear();
            break;
        }
        const auto frame = pos - 1;
        const int x = word(pos), y = word(pos+2), fw = word(pos+4), fh = word(pos+6);
        if (!fw || !fh || x+fw > w || y+fh > h) break;
        pos += 9 + palette(bytes[pos+8]);
        if (pos >= bytes.size() || bytes[pos++] > 8 || !skipBlocks()) break;
        Bytes one(bytes.begin(), bytes.begin()+header);
        std::memcpy(one.data()+6, bytes.data()+frame+5, 4);
        one.insert(one.end(), control.begin(), control.end());
        const auto descriptor = one.size();
        one.insert(one.end(), bytes.begin()+frame, bytes.begin()+pos);
        std::memset(one.data()+descriptor+1, 0, 4);
        one.push_back(0x3b);
        int iw = 0, ih = 0;
        Pixels pix(stbi_load_from_memory(one.data(), int(one.size()), &iw, &ih, nullptr, 4),
                   stbi_image_free);
        if (!pix || iw != fw || ih != fh) break;
        Bytes previous;
        if (animate && disposal == 3) previous = canvas.rgba;
        for (int j = 0; j < fh; ++j) {
            auto* dst = canvas.rgba.data() + ((j+y)*w+x)*4;
            const auto* src = pix.get() + j*fw*4;
            for (int i = 0; i < fw; ++i, dst += 4, src += 4) {
                if (src[3]) std::memcpy(dst, src, 4);
            }
        }
        auto scaled = resize(canvas.rgba.data(), w, h, edge, square);
        if (!first) first = std::move(scaled);
        else info.extraFrames.push_back(std::move(scaled));
        if (!animate) break;
        info.delays.push_back(delay);
        if (disposal == 3) canvas.rgba.swap(previous);
        if (disposal == 2) {
            for (int j = 0; j < fh; ++j)
                std::memset(canvas.rgba.data() + ((j+y)*w+x)*4, 0, fw*4);
        }
        delay = 100;
        disposal = 0;
        control.clear();
    }
    if (info.extraFrames.empty()) info.delays.clear();
    return first;
}

#ifdef SPRIG_WIC
template<class T> struct ComPtr {
    T* p = nullptr;
    ComPtr() = default;
    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;
    ~ComPtr() { if (p) p->Release(); }
    T* operator->() const { return p; }
};

struct Factory {
    HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ComPtr<IWICImagingFactory> wic;
    Factory() {
        if (SUCCEEDED(init) || init == RPC_E_CHANGED_MODE)
            CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                             IID_PPV_ARGS(&wic.p));
    }
    ~Factory() {
        if (wic.p) { wic.p->Release(); wic.p = nullptr; }
        if (SUCCEEDED(init)) CoUninitialize();
    }
};

Bitmap readRaster(const fs::path& path, int edge, DecodeInfo& info, bool square) {
    thread_local Factory factory;
    auto* wic = factory.wic.p;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    UINT iw = 0, ih = 0;
    if (!wic || FAILED(wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
            WICDecodeMetadataCacheOnDemand, &decoder.p)) ||
        FAILED(decoder->GetFrame(0, &frame.p)) ||
        FAILED(frame->GetSize(&iw, &ih)) || !fits(int(iw), int(ih), 200000000)) return {};
    int w = info.width = int(iw), h = info.height = int(ih);
    IWICBitmapSource* source = frame.p;
    ComPtr<IWICBitmapClipper> clip;
    if (square && w != h) {
        const int side = std::min(w, h);
        WICRect rect{(w-side)/2, (h-side)/2, side, side};
        if (FAILED(wic->CreateBitmapClipper(&clip.p)) ||
            FAILED(clip->Initialize(source, &rect))) return {};
        source = clip.p;
        w = h = side;
    }
    const int croppedWidth = w, croppedHeight = h;
    fitEdge(w, h, edge);
    if (!fits(w, h)) return {};
    ComPtr<IWICBitmapScaler> scaler;
    if (w != croppedWidth || h != croppedHeight) {
        if (FAILED(wic->CreateBitmapScaler(&scaler.p)) ||
            FAILED(scaler->Initialize(source, w, h, WICBitmapInterpolationModeFant))) return {};
        source = scaler.p;
    }
    ComPtr<IWICFormatConverter> rgba;
    if (FAILED(wic->CreateFormatConverter(&rgba.p)) ||
        FAILED(rgba->Initialize(source, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone,
                                nullptr, 0.0, WICBitmapPaletteTypeCustom))) return {};
    auto result = blank(w, h);
    if (FAILED(rgba->CopyPixels(nullptr, w*4, UINT(result.rgba.size()), result.rgba.data())))
        return {};
    return result;
}
#else
Bitmap readRaster(const fs::path& path, int edge, DecodeInfo& info, bool square) {
    auto bytes = readFile(path, maxFileSize);
    if (bytes.empty()) return {};
    const auto n = int(bytes.size());
    int w = 0, h = 0;
    if (!stbi_info_from_memory(bytes.data(), n, &w, &h, nullptr) || !fits(w, h)) return {};
    stbi_set_flip_vertically_on_load_thread(0);
    Pixels pix(stbi_load_from_memory(bytes.data(), n, &w, &h, nullptr, 4), stbi_image_free);
    if (!pix || !fits(w,h)) return {};
    info.width = w;
    info.height = h;
    return resize(pix.get(), w, h, edge, square);
}
#endif

std::string extension(const fs::path& path) {
    auto ext = path.extension().u8string();
    for (char& c : ext) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return ext;
}
Bitmap decodeImpl(const std::string& path, int maxEdge, DecodeInfo* info, bool display, bool square) {
    if (info) *info = {};
    try {
        const auto file = fs::u8path(path);
        std::error_code ec;
        if (maxEdge < 0 || fs::file_size(file, ec) > maxFileSize || ec) return {};
        DecodeInfo details;
        const auto ext = extension(file);
        Bitmap bitmap;
        if (ext == ".svg") {
            auto data = readFile(file, 8 * MiB);
            if (data.empty()) return {};
            data.push_back(0);
            bitmap = rasterize(reinterpret_cast<char*>(data.data()), maxEdge, details, square, display);
        }
        else if (ext == ".gif") bitmap = readGif(file, maxEdge, details, info && display, square);
        else {
            bitmap = readRaster(file, maxEdge, details, square);
            if (bitmap) {
                const auto tag = readOrientation(path);
                if (tag >= 2 && tag <= 8) {
                    bitmap = orient(bitmap, tag);
                    if (tag >= 5) std::swap(details.width, details.height);
                }
            }
        }
        if (bitmap && info) *info = std::move(details);
        return bitmap;
    } catch (const std::exception&) {
        return {};
    }
}

} // namespace

Bitmap decode(const std::string& path, int maxEdge, DecodeInfo* info, bool forDisplay) {
    return decodeImpl(path, maxEdge, info, forDisplay, false);
}

Bitmap decodeThumbnail(const std::string& path, int edge) {
    if (edge < 1 || edge > 4096) return {};
    return decodeImpl(path, edge, nullptr, false, true);
}

Bitmap renderIcon(std::string svg, int pixels) {
    if (pixels < 1 || pixels > 768 || svg.empty()) return {};
    DecodeInfo info;
    auto high = rasterize(svg.data(), pixels * 4, info, true);
    if (!high) return {};
    return resize(high.rgba.data(), high.width, high.height, pixels);
}

Bitmap rotated(const Bitmap& image, int turns) {
    try {
        static constexpr int tags[] = {1, 6, 3, 8};
        return orient(image, tags[(turns % 4 + 4) % 4]);
    } catch (const std::exception&) {
        return {};
    }
}

bool savePngCopy(const Bitmap& image, const std::string& path) {
    try {
        const auto file = fs::u8path(path);
        if (!image || !fits(image.width, image.height) || extension(file) != ".png" ||
            path.find('\0') != std::string::npos) return false;
        // Require a fresh path atomically, even on runtimes without C11 "x"
        // mode, and even if another process creates it after the save dialog.
#ifdef _WIN32
        if (file.filename().native().find(L':') != std::wstring::npos) return false;
        int fd = -1;
        if (_wsopen_s(&fd, file.c_str(), _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY,
                      _SH_DENYRW, _S_IREAD | _S_IWRITE)) return false;
        auto* output = _fdopen(fd, "wb");
        if (!output) _close(fd);
#else
        int fd = open(file.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (fd < 0) return false;
        auto* output = fdopen(fd, "wb");
        if (!output) close(fd);
#endif
        if (output) {
            png_image png{};
            png.version = PNG_IMAGE_VERSION;
            png.width = image.width;
            png.height = image.height;
            png.format = PNG_FORMAT_RGBA;
            const bool written = png_image_write_to_stdio(&png, output, 0, image.rgba.data(),
                                                           0, nullptr) != 0;
            png_image_free(&png);
            if (std::fclose(output) == 0 && written) return true;
        }
        std::error_code ec;
        fs::remove(file, ec);
    } catch (const std::exception&) {}
    return false;
}
} // namespace sprig
