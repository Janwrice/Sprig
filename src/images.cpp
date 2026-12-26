#include "images.hpp"

#include <glad/glad.h>
#include "eui/app.h"
#include "eui/async.h"
#include "3rd/nanosvg.h"
#include "3rd/nanosvgrast.h"

#include <algorithm>
#include <string>

namespace zhitou {
namespace {

struct GlTexture {
    GLuint id = 0;
    GlTexture() { glGenTextures(1, &id); }
    ~GlTexture() { glDeleteTextures(1, &id); }
};

Texture makeTexture(const Bitmap& image) {
    auto device = eui::image::gpuDevice();
    if (device.api != eui::GpuApi::OpenGL || image.rgba.empty()) return {};
    auto owner = std::make_shared<GlTexture>();
    if (!owner->id) return {};

    // Leave the renderer's bindings and pixel-unpack state as we found them.
    GLint previous = 0, buffer = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
    glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &buffer);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
    constexpr GLenum params[] = {GL_UNPACK_ALIGNMENT, GL_UNPACK_ROW_LENGTH,
                                  GL_UNPACK_SKIP_ROWS, GL_UNPACK_SKIP_PIXELS};
    GLint saved[4];
    for (int i = 0; i < 4; ++i) {
        glGetIntegerv(params[i], &saved[i]);
        glPixelStorei(params[i], i == 0 ? 4 : 0);
    }
    glBindTexture(GL_TEXTURE_2D, owner->id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image.width, image.height, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, image.rgba.data());
    glBindTexture(GL_TEXTURE_2D, previous);
    for (int i = 0; i < 4; ++i) glPixelStorei(params[i], saved[i]);
    glBindBuffer(GL_PIXEL_UNPACK_BUFFER, buffer);

    eui::GpuImageDescriptor desc;
    desc.device = device;
    desc.texture = owner->id;
    desc.width = image.width;
    desc.height = image.height;
    return eui::image::importGpuImage(desc, std::move(owner));
}

std::string taskKey(int slot) {
    return slot < 0 ? "gallery.preview" : "gallery.thumb." + std::to_string(slot);
}

} // namespace

Texture makeIconTexture(std::string svg, int pixels) {
    // Render each monochrome symbol once at the display's pixel density.
    // Supersampling keeps sub-pixel strokes on small toolbar buttons legible.
    using Document = std::unique_ptr<NSVGimage, decltype(&nsvgDelete)>;
    using Rasterizer = std::unique_ptr<NSVGrasterizer, decltype(&nsvgDeleteRasterizer)>;
    Document doc(nsvgParse(svg.data(), "px", 96), nsvgDelete);
    Rasterizer raster(nsvgCreateRasterizer(), nsvgDeleteRasterizer);
    if (!doc || !raster || !doc->width || pixels < 1 || pixels > 512) return {};
    const int size = 4 * pixels;
    std::vector<std::uint8_t> data(size * size * 4);
    nsvgRasterize(raster.get(), doc.get(), 0, 0, size / doc->width,
                  data.data(), size, size, size * 4);
    Bitmap bitmap;
    bitmap.width = bitmap.height = pixels;
    bitmap.rgba.assign(pixels * pixels * 4, 255);
    for (int y = 0; y < pixels; ++y) {
        for (int x = 0; x < pixels; ++x) {
            unsigned alpha = 0;
            for (int j = 0; j < 4; ++j)
                for (int i = 0; i < 4; ++i)
                    alpha += data[((y * 4 + j) * size + x * 4 + i) * 4 + 3];
            bitmap.rgba[(y * pixels + x) * 4 + 3] = static_cast<std::uint8_t>((alpha + 8) / 16);
        }
    }
    return makeTexture(bitmap);
}

void Images::beginFrame() {
    constexpr std::size_t budget = 96 * 1024 * 1024;
    while (bytes_ > budget || thumbs_.size() > 512) {
        auto oldest = thumbs_.end();
        for (auto it = thumbs_.begin(); it != thumbs_.end(); ++it) {
            if (it->second.loading || it->second.used == frame_) continue;
            if (oldest == thumbs_.end() || it->second.used < oldest->second.used) oldest = it;
        }
        if (oldest == thumbs_.end()) break;
        bytes_ -= oldest->second.bytes;
        thumbs_.erase(oldest);
    }
    ++frame_;
}

void Images::load(Entry& entry, const std::filesystem::path& path, int slot) {
    entry.loading = true;
    if (slot >= 0) busy_[slot] = true;
    // Loading entries cannot be evicted. reset() and closePreview() cancel
    // their EUI generations before invalidating references.
    app::async::restart(taskKey(slot), [path, slot] {
        return std::make_shared<Bitmap>(decodePhoto(path, slot < 0 ? 4096 : 448));
    }, [this, &entry, slot](const app::async::Result<std::shared_ptr<Bitmap>>& result) {
        if (slot >= 0) busy_[slot] = false;
        entry.loading = false;
        if (result.ok && result.value && !result.value->rgba.empty()) {
            entry.pixels = result.value;
            entry.bytes = entry.pixels->rgba.size();
            if (slot >= 0) bytes_ += entry.bytes;
        } else entry.picture.failed = true;
        app::requestUpdate();
    });
}

void Images::upload(Entry& entry) {
    if (!entry.pixels) return;
    auto& picture = entry.picture;
    picture.originalWidth = entry.pixels->originalWidth;
    picture.originalHeight = entry.pixels->originalHeight;
    picture.texture = makeTexture(*entry.pixels);
    picture.failed = !picture.texture;
    entry.pixels.reset();
}

const Picture& Images::thumbnail(std::size_t id, const std::filesystem::path& path) {
    auto& entry = thumbs_[id];
    entry.used = frame_;
    upload(entry);
    if (!entry.picture.texture && !entry.picture.failed && !entry.loading) {
        auto free = std::find(busy_.begin(), busy_.end(), false);
        if (free != busy_.end()) load(entry, path, static_cast<int>(free - busy_.begin()));
    }
    return entry.picture;
}

const Picture& Images::preview(std::size_t id, const std::filesystem::path& path) {
    if (previewId_ != id) {
        closePreview();
        previewId_ = id;
        load(preview_, path, -1);
    }
    upload(preview_);
    return preview_.picture;
}

void Images::closePreview() {
    if (preview_.loading) app::async::cancel(taskKey(-1));
    previewId_ = static_cast<std::size_t>(-1);
    preview_ = {};
}

void Images::reset() {
    closePreview();
    for (std::size_t i = 0; i < busy_.size(); ++i)
        if (busy_[i]) app::async::cancel(taskKey(static_cast<int>(i)));
    release();
}

void Images::release() {
    preview_ = {};
    thumbs_.clear();
    busy_.fill(false);
    bytes_ = 0;
}

} // namespace zhitou
