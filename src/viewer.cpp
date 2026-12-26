#include "gallery.hpp"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>

namespace zhitou {

void Gallery::viewer(const Canvas& c) {
    const auto position = *viewing_;
    const auto index = visible_[position];
    const auto& photo = catalog_.photos[index];
    const bool liked = library_.favorites.count(photo.path) != 0;
    const auto& full = images_.preview(index, photo.path);
    const auto& p = c.p;
    const float w = c.width, h = c.height;
    const float header = immersive_ ? 0.f : 64.f;
    const float footer = immersive_ || visible_.size() == 1 || h < 450 ? 0.f : 88.f;
    const float panel = !immersive_ && info_ ? std::min(300.f, w * .34f) : 0;
    const float usable = w - panel;
    const float stageHeight = h - header - footer;
    c.fill("view.black", {0, 0, w, h}, "#101413");

    auto stage = c.ui.stack("view.stage").position(0, header).size(usable, stageHeight).clip()
        .onScroll([this](const auto& event) {
            double steps = event.pixelY != 0 ? event.pixelY / 60 : event.y;
            zoom(float(std::pow(1.18, std::clamp(steps, -5., 5.))));
        })
        .onDrag([this](const auto& event) {
            panX_ += float(event.deltaX);
            panY_ += float(event.deltaY);
        })
        .onClick([this] {
            auto now = glfwGetTime();
            if (now - lastPhotoClick_ < .34) {
                if (zoom_ > 1) resetZoom();
                else zoom(2);
                lastPhotoClick_ = -1;
            } else lastPhotoClick_ = now;
        }).tabStop(false).cursor(eui::CursorShape::Arrow);
    stage.content([&] {
        Texture tex = full.texture;
        if (!tex && !full.failed) tex = images_.thumbnail(index, photo.path).texture;
        if (tex) {
            const auto& desc = tex->descriptor();
            const auto scale = std::min(usable / desc.width, stageHeight / desc.height) * zoom_;
            const float pictureW = desc.width * scale, pictureH = desc.height * scale;
            const float maxX = std::max(0.f, (pictureW - usable) / 2);
            const float maxY = std::max(0.f, (pictureH - stageHeight) / 2);
            panX_ = std::clamp(panX_, -maxX, maxX);
            panY_ = std::clamp(panY_, -maxY, maxY);
            c.ui.image("view.photo").position((usable - pictureW) / 2 + panX_,
                                               (stageHeight - pictureH) / 2 + panY_)
                .size(pictureW, pictureH).texture(tex, index + 1).contain().build();
        } else if (full.failed) {
            c.symbol("view.missing", {usable / 2 - 20, stageHeight / 2 - 62, 40, 40}, Icon::Missing, p.dim);
            c.label("view.error", {0, stageHeight / 2 - 9, usable, 30},
                    "无法显示这张照片", 18, p.title, Align::Center);
            c.label("view.reason", {12, stageHeight / 2 + 28, usable - 24, 26},
                    "请检查文件是否仍在原处，以及系统是否支持此格式。", 13, p.dim, Align::Center);
        } else {
            c.label("view.loading", {0, stageHeight / 2 - 15, usable, 30},
                    "正在载入…", 14, p.dim, Align::Center);
        }
    }).build();

    if (immersive_) {
        c.tap("view.shrink", {w - 57, 14, 42, 42}, "退出专注看图", [this] { immersive_ = false; },
              "#10191580", "#101915cc", 21);
        c.symbol("view.shrink.icon", {w - 46, 25, 20, 20}, Icon::Shrink, "#fff");
        return;
    }

    c.fill("view.header", {0, 0, w, header}, "#19201d");
    c.tool("view.back", {16, 13, 38, 38}, Icon::Back, "返回相册", [this] { close(); });
    const auto page = std::to_string(position + 1) + " / " + std::to_string(visible_.size());
    const float tools = w - 325;
    c.label("view.name", {66, 0, std::max(50.f, tools - 186), header}, photo.name, 15, p.title);
    c.label("view.page", {tools - 121, 0, 102, header}, page, 14, p.dim, Align::Right);
    c.tool("view.less", {tools, 14, 36, 36}, Icon::Minus, "缩小", [this] { zoom(.8f); });
    c.tap("view.scale", {tools + 36, 14, 64, 36}, "还原缩放", [this] { resetZoom(); }, clear, p.hover);
    c.label("view.scale.label", {tools + 36, 14, 64, 36},
            std::to_string(int(std::round(zoom_ * 100))) + "%", 14, p.title, Align::Center);
    c.tool("view.more", {tools + 100, 14, 36, 36}, Icon::Plus, "放大", [this] { zoom(1.25f); });
    c.tool("view.fit", {tools + 139, 14, 36, 36}, Icon::Fit, "适应窗口", [this] { resetZoom(); });
    c.fill("view.line", {w - 140, 21, 1, 22}, p.line);
    c.tool("view.like", {w - 130, 14, 36, 36}, liked ? Icon::Liked : Icon::Heart,
           liked ? "取消收藏" : "收藏", [this, index] { favorite(index); }, liked);
    c.tool("view.info", {w - 90, 14, 36, 36}, Icon::Info, "照片信息", [this] { info_ = !info_; }, info_);
    c.tool("view.full", {w - 50, 14, 36, 36}, Icon::Expand, "专注看图", [this] { immersive_ = true; });
    const float center = header + stageHeight / 2;
    auto arrow = [&](const std::string& id, float x, std::size_t target) {
        c.tap(id, {x, center - 21, 42, 42}, target < position ? "上一张" : "下一张",
              [this, target] { open(target); }, "#19221fb0", "#34463eec", 21);
        c.symbol(id + ".icon", {x + 10, center - 11, 22, 22},
                 target < position ? Icon::ArrowLeft : Icon::ArrowRight, "#ffffff");
    };
    if (position > 0) arrow("view.prev", 18, position - 1);
    if (position + 1 < visible_.size()) arrow("view.next", usable - 60, position + 1);
    if (footer) filmstrip(c, {0, h - footer, usable, footer});
    if (panel) details(c, {usable, header, panel, h - header}, photo, full);
}

void Gallery::filmstrip(const Canvas& c, Box b) {
    const auto maxCount = std::min(13, std::max(1, int((b.w - 24) / 72)));
    const auto count = std::min<std::size_t>(visible_.size(), maxCount);
    const auto first = std::min(visible_.size() - count,
                               *viewing_ > count / 2 ? *viewing_ - count / 2 : 0);
    c.fill("strip", b, "#19201d");
    const auto x0 = b.cx() - float(count) * 36;
    for (std::size_t i = 0; i < count; ++i) {
        const auto pos = first + i, index = visible_[pos];
        const auto& photo = catalog_.photos[index];
        const auto& thumb = images_.thumbnail(index, photo.path);
        const auto id = "strip." + std::to_string(i);
        const float x = x0 + float(i) * 72 + 6, y = b.cy() - 24;
        if (pos == *viewing_) {
            c.ui.rect(id + ".ring").position(x - 4, y - 4).size(68, 56).radius(9)
                .color(clear).border(2, "#a9e3be").build();
        }
        if (thumb.texture)
            c.ui.image(id + ".image").position(x, y).size(60, 48).texture(thumb.texture, index + 1)
                .radius(6).cover().build();
        else c.fill(id + ".bg", {x, y, 60, 48}, c.p.hover, 6);
        c.tap(id + ".click", {x, y, 60, 48}, photo.name, [this, pos] { open(pos); },
              pos == *viewing_ ? clear : Color("#08101054"), clear, 6);
    }
}

void Gallery::details(const Canvas& c, Box b, const Photo& photo, const Picture& picture) {
    const auto& p = c.p;
    c.fill("meta.panel", b, p.sidebar);
    c.fill("meta.divider", {b.x, b.y, 1, b.h}, p.line);
    const float x = b.x + 23, w = b.w - 46;
    c.label("meta.header", {x, b.y + 21, w, 34}, "照片信息", 19, p.title, Align::Left, 600);
    const float step = std::clamp((b.h - 192) / 4, 51.f, 72.f);
    auto field = [&](int row, const std::string& name, const std::string& value) {
        const float y = b.y + 73 + step * row;
        const auto id = "meta." + std::to_string(row);
        c.label(id + ".name", {x, y, w, 18}, name, 12, p.dim);
        c.label(id + ".value", {x, y + 20, w, 24}, value, 14, p.title);
    };
    field(0, "文件名", photo.name);
    field(1, "尺寸", picture.originalWidth ?
          std::to_string(picture.originalWidth) + " × " + std::to_string(picture.originalHeight) : "—");
    field(2, "文件大小", formatSize(photo.bytes));
    field(3, "修改时间", formatTime(photo.modified));
    const auto pathY = b.y + 73 + step * 4;
    c.label("meta.path.name", {x, pathY, w, 18}, "所在文件夹", 12, p.dim);
    const auto pathH = std::max(18.f, b.y + b.h - pathY - 100);
    c.ui.text("meta.path").position(x, pathY + 22).size(w, pathH)
        .fontFamily(bodyFont).fontSize(textSize(13)).lineHeight(20).color(p.text).text(photo.path.parent_path().u8string())
        .wrap().maxLines(std::max(1, int(pathH / 20))).maxWidth(w).overflow(eui::overflow::Ellipsis).build();
    c.primary("meta.copy", {x, b.y + b.h - 60, w, 38}, Icon::Copy,
              "复制文件路径", [this] { copyPath(catalog_.photos[visible_[*viewing_]].path); });
}

} // namespace zhitou
