// SPDX-License-Identifier: MIT
#include "resample.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace sprig {
namespace {
double lanczos(double d) {
    if (std::abs(d) < 1e-8) return 1;
    double x = d * 3.141592653589793;
    return 3 * std::sin(x) * std::sin(x / 3) / (x * x);
}

const auto linear = [] {
    std::array<float,256> values{};
    for (int i = 0; i < 256; ++i) {
        float s = i / 255.f;
        values[i] = s <= .04045f ? s / 12.92f : std::pow((s + .055f) / 1.055f, 2.4f);
    }
    return values;
}();

unsigned char encode(float v) {
    v = std::clamp(v, 0.f, 1.f);
    float s = v <= .0031308f ? 12.92f * v : 1.055f * std::pow(v, 1.f / 2.4f) - .055f;
    return static_cast<unsigned char>(s * 255 + .5f);
}

struct Pixel {
    float r, g, b, a;
    void add(Pixel p, float w) {
        r += p.r*w; g += p.g*w; b += p.b*w; a += p.a*w;
    }
};
} // namespace

LanczosAxis::LanczosAxis(int source, int destination, int start, int length) {
    const double scale = double(source) / destination;
    const double radius = std::max(1., scale);
    spans.reserve(length);
    weights.reserve(std::size_t(std::min(double(source), std::ceil(6 * radius))) * length);
    for (int pos = start; pos < start + length; ++pos) {
        const double center = (pos + .5) * scale - .5;
        int first = std::max(0, int(std::floor(center - 3 * radius)) + 1);
        int end = std::min(source, int(std::ceil(center + 3 * radius)));
        if (source == destination) { first = pos; end = pos+1; }
        int offset = int(weights.size());
        int lower = -1, upper = -1;
        if (destination > source) {
            const int k = int(std::floor(center));
            lower = std::max(k, 0);
            upper = std::min(k+1, source-1);
        }
        spans.push_back({first, end-first, offset, lower, upper});
        widest = std::max(widest, end-first);
        double sum = 0;
        for (int i = first; i < end; ++i) {
            double w = lanczos((i-center) / radius);
            sum += w;
            weights.push_back(float(w));
        }
        for (int i = offset; i < int(weights.size()); ++i) weights[i] /= float(sum);
    }
}

Bitmap resample(int width, int height, int outWidth, int outHeight, const ReadRow& read) {
    if (outWidth > width || outHeight > height || outWidth <= 0 || outHeight <= 0 ||
        std::size_t(outWidth) * outHeight > 48 * 1024 * 1024) return {};
    Bitmap out{outWidth, outHeight, std::vector<unsigned char>(std::size_t(outWidth)*outHeight*4)};
    if (width == outWidth && height == outHeight) {
        for (int y = 0; y < height; ++y) {
            auto row = read(y);
            if (!row) return {};
            std::memcpy(out.rgba.data()+std::size_t(y)*width*4, row, width*4);
        }
        return out;
    }
    const LanczosAxis horizontal(width, outWidth, 0, outWidth);
    const LanczosAxis vertical(height, outHeight, 0, outHeight);
    // Keep only the rows covered by one vertical filter footprint.
    std::vector<Pixel> input(width), rows(std::size_t(vertical.widest)*outWidth), sums(outWidth);
    auto line = [&](int y) { return rows.data() + std::size_t(y % vertical.widest)*outWidth; };
    int next = 0;
    for (int y = 0; y < outHeight; ++y) {
        const auto v = vertical.spans[y];
        for (; next < v.first+v.count; ++next) {
            auto src = read(next);
            if (!src) return {};
            for (auto& pixel : input) {
                float a = src[3] / 255.f;
                pixel = {linear[src[0]]*a, linear[src[1]]*a, linear[src[2]]*a, a};
                src += 4;
            }
            auto dest = line(next);
            for (int x = 0; x < outWidth; ++x) {
                const auto h = horizontal.spans[x];
                Pixel sum{};
                for (int i = 0; i < h.count; ++i)
                    sum.add(input[h.first+i], horizontal.weights[h.offset+i]);
                dest[x] = sum;
            }
        }
        std::fill(sums.begin(), sums.end(), Pixel{});
        for (int i = 0; i < v.count; ++i) {
            auto row = line(v.first+i);
            float w = vertical.weights[v.offset+i];
            for (int x = 0; x < outWidth; ++x) sums[x].add(row[x], w);
        }
        auto dest = out.rgba.data() + std::size_t(y)*outWidth*4;
        for (auto p : sums) {
            dest[3] = static_cast<unsigned char>(std::clamp(p.a,0.f,1.f)*255 + .5f);
            if (dest[3]) {
                dest[0] = encode(p.r / p.a);
                dest[1] = encode(p.g / p.a);
                dest[2] = encode(p.b / p.a);
            }
            dest += 4;
        }
    }
    return out;
}
} // namespace sprig
