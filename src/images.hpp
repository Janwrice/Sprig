// SPDX-License-Identifier: MIT
#pragma once
#include "codec.hpp"
#include "exif.hpp"
#include "library.hpp"
#include "eui/image.h"
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>

namespace sprig {
using Texture = std::shared_ptr<const eui::GpuImage>;
Texture upload(const Bitmap& bitmap, Texture reuse = {});

struct Picture {
    std::string path;
    Bitmap bitmap;
    DecodeInfo info;
    Exif exif;
    Texture texture, reduced;
    int mipLevel = 0;
    std::uint64_t bytes = 0;
    std::string modified, created;
    bool loaded = false;
};

// Only the UI thread owns GPU objects. Workers receive the latest visible set
// and never need to touch the library, widgets, or OpenGL context.
class Images {
public:
    explicit Images(const std::string& profile);
    ~Images();
    void show(std::string path, bool reload = false);
    void retryFailed();
    void poll();
    const Texture* thumbnail(const Photo&, int edge);
    Texture samplePhoto(float pixelWidth,float pixelHeight);
    void finishFrame();
    bool busy();
    Picture current;
private:
    struct Job { std::string path, key; int edge; std::uint64_t serial; };
    struct Result { Job job; Picture image; };
    struct Entry { Texture texture; std::uint64_t used, bytes; };
    void run();
    std::string dir;
    std::uint64_t serial=0, frame=0, memory=0;
    std::vector<Job> next;
    std::unordered_map<std::string,Entry> cache;
    std::mutex mutex;
    std::condition_variable signal;
    bool stop=false;
    std::unordered_set<std::string> active;
    std::deque<Job> pending;
    std::deque<Result> ready;
    std::vector<std::thread> workers;
};
} // namespace sprig
