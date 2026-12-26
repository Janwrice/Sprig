#include "decode.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>

#if defined(_WIN32) && !defined(ZHITOU_TEST_PORTABLE_DECODER)
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#else
#include "3rd/stb_image.h"
#include <cstdio>
#endif

namespace zhitou {
namespace {

using Path = std::filesystem::path;

bool dimensions(Bitmap& out, unsigned width, unsigned height, int edge) {
    if (!width || !height || edge < 1 || edge > 8192 ||
        std::uint64_t(width) * height > 200'000'000) return false;
    const double ratio = std::min(1.0, double(edge) / std::max(width, height));
    out.originalWidth = static_cast<int>(width);
    out.originalHeight = static_cast<int>(height);
    out.width = std::max(1, static_cast<int>(std::round(width * ratio)));
    out.height = std::max(1, static_cast<int>(std::round(height * ratio)));
    return true;
}

void orient(Bitmap& image, int orientation) {
    if (orientation < 2 || orientation > 8) return;
    const int w = image.width, h = image.height;
    if (orientation >= 5) {
        std::swap(image.width, image.height);
        std::swap(image.originalWidth, image.originalHeight);
    }
    std::vector<std::uint8_t> pixels(image.rgba.size());
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int dx = x, dy = y;
            switch (orientation) {
            case 2: dx = w - 1 - x; break;
            case 3: dx = w - 1 - x; dy = h - 1 - y; break;
            case 4: dy = h - 1 - y; break;
            case 5: dx = y; dy = x; break;
            case 6: dx = h - 1 - y; dy = x; break;
            case 7: dx = h - 1 - y; dy = w - 1 - x; break;
            case 8: dx = y; dy = w - 1 - x; break;
            }
            std::memcpy(&pixels[(dy * image.width + dx) * 4], &image.rgba[(y * w + x) * 4], 4);
        }
    }
    image.rgba.swap(pixels);
}

#if defined(_WIN32) && !defined(ZHITOU_TEST_PORTABLE_DECODER)

using Microsoft::WRL::ComPtr;

struct Imaging {
    HRESULT initialized = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ComPtr<IWICImagingFactory> factory;

    Imaging() {
        if (SUCCEEDED(initialized) || initialized == RPC_E_CHANGED_MODE) {
            CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                             IID_PPV_ARGS(factory.GetAddressOf()));
        }
    }
    ~Imaging() {
        factory.Reset();
        if (SUCCEEDED(initialized)) CoUninitialize();
    }
};

int readOrientation(IWICBitmapFrameDecode* frame) {
    ComPtr<IWICMetadataQueryReader> metadata;
    if (FAILED(frame->GetMetadataQueryReader(&metadata))) return 1;
    for (const wchar_t* key : {L"/app1/ifd/{ushort=274}", L"/ifd/{ushort=274}"}) {
        PROPVARIANT value{};
        const HRESULT hr = metadata->GetMetadataByName(key, &value);
        const int orientation = value.vt == VT_UI2 ? value.uiVal : 0;
        PropVariantClear(&value);
        if (SUCCEEDED(hr) && orientation >= 1 && orientation <= 8) return orientation;
    }
    return 1;
}

Bitmap decode(const Path& path, int edge) {
    thread_local Imaging imaging;
    auto* factory = imaging.factory.Get();
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    Bitmap image;
    UINT width = 0, height = 0;
    if (!factory || FAILED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                 WICDecodeMetadataCacheOnDemand, &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&width, &height)) ||
        !dimensions(image, width, height, edge)) return {};

    IWICBitmapSource* source = frame.Get();
    ComPtr<IWICBitmapScaler> scaler;
    if (image.width != int(width) || image.height != int(height)) {
        // Scale before RGBA conversion so WIC can use native JPEG subsampling.
        if (FAILED(factory->CreateBitmapScaler(&scaler)) ||
            FAILED(scaler->Initialize(source, image.width, image.height, WICBitmapInterpolationModeFant)))
            return {};
        source = scaler.Get();
    }
    ComPtr<IWICFormatConverter> converter;
    if (FAILED(factory->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(source, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone,
                                     nullptr, 0, WICBitmapPaletteTypeCustom))) return {};
    image.rgba.resize(image.width * image.height * 4u);
    if (FAILED(converter->CopyPixels(nullptr, image.width * 4, static_cast<UINT>(image.rgba.size()),
                                     image.rgba.data()))) return {};
    orient(image, readOrientation(frame.Get()));
    return image;
}

#else

// stb_image leaves EXIF transforms to callers. Read only JPEG APP1 / IFD0,
// never follow offsets outside the current (at most 64 KiB) segment.
int readOrientation(std::FILE* file) {
    auto byte = [&] { return std::fgetc(file); };
    if (byte() != 0xff || byte() != 0xd8) return 1;
    while (byte() == 0xff) {
        int marker = byte();
        while (marker == 0xff) marker = byte();
        if (marker == EOF || marker == 0xda || marker == 0xd9) break;
        const int hi = byte(), lo = byte();
        const int len = hi * 256 + lo - 2;
        if (lo == EOF || len < 0) break;
        if (marker != 0xe1 || len < 16) {
            if (std::fseek(file, len, SEEK_CUR)) break;
            continue;
        }
        std::vector<std::uint8_t> data(len);
        if (std::fread(data.data(), 1, data.size(), file) != data.size()) break;
        if (std::memcmp(data.data(), "Exif\0\0", 6)) continue;
        const bool little = data[6] == 'I' && data[7] == 'I';
        if (!little && !(data[6] == 'M' && data[7] == 'M')) break;
        auto u16 = [&](std::size_t p) -> std::uint32_t {
            return little ? data[p] + 256u * data[p + 1] : 256u * data[p] + data[p + 1];
        };
        if (u16(8) != 42) break;
        std::uint32_t offset = little ? u16(10) + 65536u * u16(12) : 65536u * u16(10) + u16(12);
        if (offset > data.size() - 8) break;
        const auto count = u16(6 + offset);
        std::size_t p = offset + 8;
        for (std::uint32_t i = 0; i < count && p + 12 <= data.size(); ++i, p += 12) {
            if (u16(p) == 274 && u16(p + 2) == 3) return int(u16(p + 8));
        }
        break;
    }
    return 1;
}

Bitmap decode(const Path& path, int edge) {
#ifdef _WIN32
    auto* raw = _wfopen(path.c_str(), L"rb");
#else
    auto* raw = std::fopen(path.c_str(), "rb");
#endif
    std::unique_ptr<std::FILE, decltype(&std::fclose)> file(raw, std::fclose);
    if (!raw) return {};
    const int orientation = readOrientation(raw);
    std::rewind(raw);
    int w, h, channels;
    Bitmap image;
    if (!stbi_info_from_file(raw, &w, &h, &channels) || !dimensions(image, w, h, edge) ||
        std::int64_t(w) * h > 90'000'000) return {};

    std::rewind(raw);
    stbi_set_flip_vertically_on_load_thread(0);
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> source(
        stbi_load_from_file(raw, &w, &h, &channels, STBI_rgb_alpha), stbi_image_free);
    if (!source || w != image.originalWidth || h != image.originalHeight) return {};
    image.rgba.resize(image.width * image.height * 4u);
    if (image.width == w && image.height == h) {
        std::memcpy(image.rgba.data(), source.get(), image.rgba.size());
    } else {
        // Box filter. Sample at most 8x8 source pixels per destination pixel.
        for (int y = 0; y < image.height; ++y) {
            int y0 = int(std::int64_t(y) * h / image.height);
            int y1 = int(std::int64_t(y + 1) * h / image.height);
            for (int x = 0; x < image.width; ++x) {
                int x0 = int(std::int64_t(x) * w / image.width);
                int x1 = int(std::int64_t(x + 1) * w / image.width);
                unsigned sum[4]{}, count = 0;
                for (int j = y0; j < y1; j += (y1 - y0 + 7) / 8) {
                    for (int i = x0; i < x1; i += (x1 - x0 + 7) / 8) {
                        auto pixel = source.get() + (j * w + i) * 4;
                        for (int c = 0; c < 4; ++c) sum[c] += pixel[c];
                        ++count;
                    }
                }
                auto dest = image.rgba.data() + (y * image.width + x) * 4;
                for (int c = 0; c < 4; ++c)
                    dest[c] = static_cast<std::uint8_t>((sum[c] + count / 2) / count);
            }
        }
    }
    orient(image, orientation);
    return image;
}

#endif
} // namespace

Bitmap decodePhoto(const Path& path, int maxEdge) noexcept {
    try {
        return decode(path, maxEdge);
    } catch (const std::exception&) {
        return {};
    }
}

} // namespace zhitou
