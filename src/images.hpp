#pragma once

#include "decode.hpp"
#include "eui/image.h"

#include <array>
#include <memory>
#include <string>
#include <unordered_map>

namespace zhitou {

using Texture = std::shared_ptr<const eui::GpuImage>;
Texture makeIconTexture(std::string svg, int pixels);

struct Picture {
    Texture texture;
    int originalWidth = 0, originalHeight = 0;
    bool failed = false;
};

// Only the UI thread touches this cache. The workers return plain RGBA data
// through EUI's completion queue, with a separate slot for the large preview.
class Images {
public:
    void beginFrame();
    const Picture& thumbnail(std::size_t id, const std::filesystem::path& path);
    const Picture& preview(std::size_t id, const std::filesystem::path& path);
    void closePreview();
    void reset();
    void release();

private:
    struct Entry {
        Picture picture;
        std::shared_ptr<Bitmap> pixels;
        std::uint64_t used = 0;
        std::size_t bytes = 0;
        bool loading = false;
    };

    static void upload(Entry& entry);
    void load(Entry& entry, const std::filesystem::path& path, int slot);

    std::unordered_map<std::size_t, Entry> thumbs_;
    std::array<bool, 3> busy_{};
    std::uint64_t frame_ = 0;
    std::size_t bytes_ = 0;
    std::size_t previewId_ = static_cast<std::size_t>(-1);
    Entry preview_;
};

} // namespace zhitou
