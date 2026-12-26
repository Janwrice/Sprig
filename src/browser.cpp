#include "gallery.hpp"
#include "embedded.hpp"

#include "components/input.h"
#include "components/virtuallist.h"

#include <algorithm>
#include <cmath>

namespace zhitou {
namespace {

components::ScrollStyle scrollStyle(const Palette& p) {
    components::ScrollStyle style;
    style.track = clear;
    style.thumb = eui::mixColor(p.page, p.dim, .4f);
    style.thumbHover = p.dim;
    style.thumbPressed = p.accent;
    return style;
}

const char* sortNames[] = {"最近修改", "最早修改", "名称升序", "名称降序"};

} // namespace

void Gallery::sidebar(const Canvas& c, float width) {
    const auto& p = c.p;
    const bool narrow = width < 100;
    const float inset = narrow ? 12 : 15;
    const float w = width - 2 * inset;
    c.fill("side", {0, 0, width, c.height}, p.sidebar);
    c.fill("side.line", {width - 1, 0, 1, c.height}, p.line);
    c.ui.svg("brand.mark").position(narrow ? 14 : 25, 26).size(40, 40)
        .source(art::mark).contain().build();
    if (!narrow)
        c.label("brand.name", {78, 20, w - 58, 51}, "枝头", 25, p.title, Align::Left, 700);

    auto item = [&](const std::string& id, Section section, float y, Icon icon,
                    const std::string& name, std::size_t count) {
        const bool active = filter_.section == section;
        const auto color = active ? p.accent : p.text;
        c.tap(id, {inset, y, w, 44}, name, [this, section] { switchSection(section); },
              active ? p.selected : clear, active ? p.selected : p.hover, 10);
        c.symbol(id + ".icon", {inset + (narrow ? 12 : 14), y + 12, 20, 20}, icon, color);
        if (!narrow) {
            c.label(id + ".label", {inset + 46, y, w - 86, 44}, name, 15, color);
            if (count > 0) c.label(id + ".count", {width - inset - 60, y, 46, 44},
                                    std::to_string(count), 13, active ? p.accent : p.dim, Align::Right);
        }
    };
    item("nav.all", Section::All, 94, Icon::Photos, "全部照片", catalog_.photos.size());
    item("nav.star", Section::Favorites, 143, Icon::Heart, "我的收藏", starCount_);
    c.fill("side.divider", {inset + 7, 207, w - 14, 1}, p.line);
    if (!narrow) c.label("folders.label", {inset + 13, 222, w - 60, 32}, "文件夹", 13, p.dim);
    c.tool("folders.new", {width - inset - (narrow ? 38 : 34), 222, 32, 32},
           Icon::Plus, "添加文件夹", [this] { chooseFolder(); }, false, 18);

    const float listHeight = std::max(1.f, c.height - 337);
    if (library_.folders.empty() && !narrow) {
        c.tap("side.start", {inset, 264, w, 42}, "添加文件夹", [this] { chooseFolder(); }, clear, p.hover);
        c.symbol("side.start.icon", {inset + 14, 276, 18, 18}, Icon::AddFolder, p.dim);
        c.label("side.start.title", {inset + 44, 264, w - 47, 42}, "添加文件夹", 14, p.dim);
    }
    folderScroll_ = std::clamp(folderScroll_, 0., std::max(0., library_.folders.size() * 44. - listHeight));
    components::virtualList(c.ui, "folders.list").position(inset, 262).size(w, listHeight)
        .itemCount(library_.folders.size()).rowHeight(44).step(44)
        .offset(folderScroll_).onPreciseChange([this](double v) { folderScroll_ = v; })
        .scrollbarWidth(4).scrollbarGap(3).style(scrollStyle(p))
        .row([&](eui::Ui&, const std::string& id, std::int64_t index, float rowW, float) {
            auto i = static_cast<std::size_t>(index);
            const auto& folder = library_.folders[i];
            const bool active = filter_.section == Section::Folder && filter_.folder == i;
            const auto* album = i < catalog_.albums.size() ? &catalog_.albums[i] : nullptr;
            const auto color = album && album->offline ? p.warn : active ? p.accent : p.text;
            const auto name = displayName(folder);
            c.ui.rect(id + ".hit").size(rowW, 40).radius(9)
                .states(active ? p.selected : clear, active ? p.selected : p.hover, p.selected)
                .accessibleName(folder.u8string())
                .onClick([this, i] { switchSection(Section::Folder, i); })
                .onContextMenu([this, i](const auto&, const auto&) { focusFolder(i); }).build();
            c.symbol(id + ".glyph", {narrow ? (rowW - 18) / 2 : 14, 11, 18, 18},
                     album && album->offline ? Icon::Alert : Icon::Folder, color);
            if (narrow) return;
            c.label(id + ".title", {44, 0, rowW - 84, 40}, name, 14, color);
            if (active) {
                c.tool(id + ".options", {rowW - 35, 5, 30, 30}, Icon::More, "文件夹选项",
                       [this, i] { focusFolder(i); }, false, 17, false);
            } else if (album && !album->offline) {
                c.label(id + ".size", {rowW - 46, 0, 32, 40}, std::to_string(album->indices.size()),
                        12, p.dim, Align::Right);
            }
        }).build();

    c.fill("side.bottom.line", {inset + 7, c.height - 72, w - 14, 1}, p.line);
    if (narrow) {
        c.tool("side.help", {14, c.height - 57, 40, 40}, Icon::Keyboard, "快捷键",
               [this] { dialog_ = Dialog::Help; });
    } else {
        c.tap("side.help", {inset, c.height - 56, w - 48, 38}, "快捷键",
              [this] { dialog_ = Dialog::Help; }, clear, p.hover);
        c.symbol("side.help.icon", {inset + 14, c.height - 47, 19, 19}, Icon::Keyboard, p.text);
        c.label("side.help.name", {inset + 44, c.height - 56, w - 92, 38}, "快捷键", 14, p.text);
        c.tool("side.mode", {width - inset - 40, c.height - 56, 38, 38},
               library_.dark ? Icon::Sun : Icon::Moon, library_.dark ? "浅色模式" : "深色模式",
               [this] { library_.dark = !library_.dark; save(); });
    }
}

void Gallery::search(const Canvas& c, Box b) {
    components::InputStyle style;
    style.background = c.p.sidebar;
    style.focused = c.p.panel;
    style.border = clear;
    style.focusBorder = c.p.accent;
    style.text = c.p.text;
    style.placeholder = c.p.dim;
    style.cursor = c.p.accent;
    style.shadow = {};
    style.radius = 9;
    components::input(c.ui, "search").position(b.x, b.y).size(b.w, b.h)
        .style(style).value(filter_.query).placeholder("搜索照片名称").accessibleName("搜索照片名称")
        .fontSize(textSize(14)).fontFamily(bodyFont).inset(36).onChange([this](const std::string& value) {
            filter_.query = value;
            filter();
        }).onEnter([this] { if (!visible_.empty()) open(0); }).build();
    c.symbol("search.icon", {b.x + 11, b.cy() - 8.5f, 17, 17}, Icon::Search, c.p.dim);
    if (!filter_.query.empty() || searchOpen_) {
        c.tool("search.clear", {b.x + b.w - 34, b.cy() - 14, 28, 28}, Icon::Close, "清除搜索",
               [this] {
                   filter_.query.clear();
                   searchOpen_ = false;
                   filter();
               }, false, 14, false);
    }
    if (focusSearch_) {
        c.ui.requestFocus("search.hit");
        focusSearch_ = false;
    }
}

void Gallery::browser(const Canvas& c, float left) {
    const auto& p = c.p;
    const auto pad = c.width - left < 720 ? 22.f : 34.f;
    float x = left + pad, w = c.width - x - pad;
    const bool folder = filter_.section == Section::Folder && filter_.folder < library_.folders.size();
    const auto title = folder ? displayName(library_.folders[filter_.folder]) :
                       filter_.section == Section::Favorites ? "我的收藏" : "全部照片";
    const bool hasFolders = !library_.folders.empty();
    const bool wide = w >= 590;
    const bool expanded = !wide && (searchOpen_ || !filter_.query.empty());
    const float right = x + w;
    const auto addWidth = w >= 440 ? 134.f : 38.f;
    float titleWidth = w;
    if (hasFolders) {
        const float addX = right - addWidth;
        if (addWidth > 40)
            c.primary("top.new", {addX, 28, addWidth, 38}, Icon::Plus, "添加文件夹", [this] { chooseFolder(); });
        else
            c.tool("top.new", {addX, 28, 38, 38}, Icon::AddFolder, "添加文件夹", [this] { chooseFolder(); });

        c.tool("top.refresh", {addX - 49, 28, 38, 38}, Icon::Refresh, "刷新相册", [this] { scan(); });
        if (wide || expanded) {
            float fieldWidth = expanded ? w - addWidth - 60 : std::clamp(w * .25f, 188.f, 246.f);
            search(c, {addX - fieldWidth - 60, 28, fieldWidth, 38});
            titleWidth = w - addWidth - fieldWidth - 79;
        } else {
            c.tool("top.search", {addX - 93, 28, 38, 38}, Icon::Search, "搜索",
                   [this] { focusSearch_ = searchOpen_ = true; });
            titleWidth = w - addWidth - 104;
        }
    }
    if (!expanded) {
        c.label("top.title", {x, 21, titleWidth, 50}, title, 26, p.title, Align::Left, 700);
    }
    if (!hasFolders) {
        empty(c, {x, 65, w, c.height - 89});
        return;
    }

    c.fill("top.line", {x, 88, w, 1}, p.line);
    if (scanning_) {
        c.label("scan.text", {x, c.height / 2 - 14, w, 28}, "正在读取照片…", 16, p.dim, Align::Center);
        return;
    }

    c.tap("sort", {x - 6, 102, 120, 34}, "排序方式", [this] { dialog_ = Dialog::Sort; }, clear, p.hover);
    c.symbol("sort.icon", {x + 2, 110, 18, 18}, Icon::Sort, p.text);
    c.label("sort.name", {x + 28, 102, 63, 34}, sortNames[static_cast<int>(library_.order)], 14, p.text);
    c.symbol("sort.arrow", {x + 93, 112, 14, 14}, Icon::ArrowDown, p.text);
    const auto count = std::to_string(visible_.size()) + " 张";
    c.fill("sort.line", {x + 126, 112, 1, 14}, p.line);
    c.label("top.count", {x + 141, 102, std::max(40.f, w - 260), 34}, count, 14, p.dim);

    const Icon sizes[] = {Icon::Large, Icon::Medium, Icon::Small};
    const char* names[] = {"大缩略图", "中缩略图", "小缩略图"};
    for (int i = 0; i < 3; ++i) {
        c.tool("size." + std::to_string(i), {right - 110 + 38 * float(i), 102, 34, 34},
               sizes[i], names[i], [this, i] {
                   if (library_.density == i) return;
                   library_.density = i;
                   scroll_ = 0;
                   save();
               }, library_.density == i, 17);
    }
    if (visible_.empty()) empty(c, {x, 154, w, c.height - 176});
    else grid(c, {x, 151, w, c.height - 151});
}

void Gallery::grid(const Canvas& c, Box b) {
    constexpr float preferredWidths[]{296, 212, 150};
    const int density = library_.density;
    const float gap = density == 2 ? 12 : 16;
    columns_ = std::max(1, int(std::round((b.w + gap) / (preferredWidths[density] + gap))));
    const auto rows = (visible_.size() + columns_ - 1) / columns_;
    const float tileW = (b.w + gap) / columns_ - gap;
    const float tileH = std::round(tileW * .72f);
    rowHeight_ = tileH + (density == 2 ? 42.f : 49.f);
    pageHeight_ = b.h;
    scroll_ = std::clamp(scroll_, 0., std::max(0., double(rowHeight_) * rows - b.h));
    components::virtualList(c.ui, "grid").position(b.x, b.y).size(b.w + 16, b.h)
        .itemCount(rows).rowHeight(rowHeight_).offset(scroll_).step(rowHeight_ * .48f)
        .onPreciseChange([this](double v) { scroll_ = v; })
        .overscanViewports(.1f).scrollbarWidth(6).scrollbarGap(10)
        .style(scrollStyle(c.p)).row([&](eui::Ui&, const std::string& id, std::int64_t row, float, float) {
            for (int col = 0; col < columns_; ++col) {
                const auto position = std::size_t(row * columns_ + col);
                if (position >= visible_.size()) break;
                const float x = std::round((tileW + gap) * col);
                const float right = std::round((tileW + gap) * (col + 1)) - gap;
                tile(c, id + "." + std::to_string(col), {x, 0, right - x, tileH}, position);
            }
        }).build();
}

void Gallery::tile(const Canvas& c, const std::string& id, Box b, std::size_t position) {
    auto index = visible_[position];
    const auto& photo = catalog_.photos[index];
    const auto& thumb = images_.thumbnail(index, photo.path);
    const bool liked = library_.favorites.count(photo.path) != 0;
    const float radius = library_.density == 2 ? 7.f : 10.f;
    c.fill(id + ".paper", b, c.p.sidebar, radius);
    if (thumb.texture) {
        c.ui.image(id + ".photo").position(b.x, b.y).size(b.w, b.h)
            .texture(thumb.texture, index + 1).cover().radius(radius).build();
    } else if (thumb.failed) {
        c.symbol(id + ".failed", {b.cx() - 12, b.cy() - 20, 24, 24}, Icon::Missing, c.p.dim);
        c.label(id + ".error", {b.x, b.cy() + 8, b.w, 20}, "无法读取", 12, c.p.dim, Align::Center);
    }
    const float cy = b.y + b.h + 18;
    c.label(id + ".name", {b.x + 2, cy - 14, b.w - 33, 28}, photo.name,
            library_.density == 2 ? 12 : 13, c.p.text);
    c.tap(id + ".open", b, photo.name, [this, position] { open(position); }, clear, "#071d1615", radius);
    c.tap(id + ".name.hit", {b.x, b.y + b.h, b.w - 30, 32}, photo.name,
          [this, position] { open(position); }, clear, clear);
    c.tap(id + ".heart", {b.x + b.w - 28, cy - 14, 28, 28}, liked ? "取消收藏" : "收藏",
          [this, index] { favorite(index); }, clear, c.p.hover);
    c.symbol(id + ".heart.icon", {b.x + b.w - 22, cy - 8, 16, 16},
             liked ? Icon::Liked : Icon::Heart, liked ? c.p.heart : c.p.dim);
}

void Gallery::empty(const Canvas& c, Box b) {
    const auto& p = c.p;
    const bool favorites = filter_.section == Section::Favorites;
    const bool noFolders = library_.folders.empty();
    const bool folder = filter_.section == Section::Folder && filter_.folder < catalog_.albums.size();
    const bool offline = folder && catalog_.albums[filter_.folder].offline;
    const bool searching = !filter_.query.empty();
    const bool welcome = noFolders && !favorites;
    const float artWidth = std::clamp(std::min({b.w * .66f, (b.h - 176) * 1.6f, 350.f}), 140.f, 350.f);
    const float artHeight = welcome ? artWidth * .625f : 78.f;
    const float y = std::max(b.y, b.cy() - (artHeight + 159) / 2 - (welcome ? 17 : 10));
    const auto cx = b.cx();
    if (welcome) {
        c.ui.svg("empty.art").position(cx - artWidth / 2, y).size(artWidth, artHeight)
            .source(art::postcards).cover().build();
    } else {
        c.fill("empty.badge", {cx - 39, y, 78, 78}, p.selected, 39);
        c.symbol("empty.icon", {cx - 17, y + 22, 34, 34},
            searching ? Icon::Search : favorites ? Icon::Heart : offline ? Icon::Alert : Icon::Folder,
            p.accent);
    }
    const float titleY = y + artHeight + 20;
    const char* heading = searching ? "没有找到匹配的照片" :
        favorites ? "还没有收藏照片" : welcome ? "从一个文件夹开始" :
        offline ? "暂时无法访问文件夹" : "这里还没有照片";
    const char* caption = searching ? "换个文件名试试，或清除搜索条件。" :
        favorites ? "点击照片旁的爱心，就能在这里找到它。" :
        welcome ? "选择或拖入照片文件夹，原图会留在原处。" :
        offline ? "请检查文件夹位置或重新连接存储设备。" :
        "添加照片后刷新，子文件夹也会一起扫描。";
    c.label("empty.title", {b.x, titleY, b.w, 38}, heading, welcome ? 24 : 21, p.title, Align::Center, 650);
    c.label("empty.subtitle", {b.x, titleY + 45, b.w, 26}, caption, 15, p.dim, Align::Center);
    const Box button{cx - 86, titleY + 97, 172, 46};
    if (searching)
        c.primary("empty.clear", button, Icon::Close, "清除搜索", [this] {
            filter_.query.clear(); filter();
        }, true);
    else if (noFolders)
        c.primary("empty.add", button, Icon::AddFolder, "添加文件夹", [this] { chooseFolder(); }, true);
    else if (favorites)
        c.primary("empty.all", button, Icon::Photos, "全部照片", [this] { switchSection(Section::All); }, true);
    else
        c.primary("empty.scan", button, Icon::Refresh, "刷新相册", [this] { scan(); }, true);
}

void Gallery::modal(const Canvas& c, float left) {
    const auto& p = c.p;
    const bool sort = dialog_ == Dialog::Sort;
    const bool help = dialog_ == Dialog::Help;
    const bool removing = dialog_ == Dialog::Remove;
    const auto dismiss = [this] { dialog_ = Dialog::None; };
    c.ui.stack("overlay").size(c.width, c.height).zIndex(60)
        .focusScope().onDismiss(dismiss).content([&] {
            c.ui.rect("overlay.bg").size(c.width, c.height).color(sort ? clear : Color("#071a1666"))
                .onClick(dismiss).tabStop(false).cursor(eui::CursorShape::Arrow)
                .onScroll([](const auto&) {}).build();
            if (sort) {
                const float x = left + (c.width - left < 720 ? 16.f : 28.f);
                c.popup("order.panel", {x, 141, 174, 170});
                for (int i = 0; i < 4; ++i) {
                    const std::string id = "order." + std::to_string(i);
                    const bool active = static_cast<int>(library_.order) == i;
                    const float y = 149 + i * 39.f;
                    c.tap(id, {x + 8, y, 158, 36}, sortNames[i], [this, i] {
                        library_.order = static_cast<Order>(i);
                        dialog_ = Dialog::None;
                        filter();
                        save();
                    }, active ? p.selected : clear, p.hover);
                    c.label(id + ".name", {x + 22, y, 100, 36}, sortNames[i], 14, active ? p.accent : p.text);
                    if (active) c.symbol(id + ".ok", {x + 136, y + 10, 16, 16}, Icon::Check, p.accent);
                }
                return;
            }

            const float w = std::min(c.width - 44, help ? 460.f : 422.f);
            const float h = help ? 422 : removing ? 233 : 278;
            const float x = std::round((c.width - w) / 2), y = std::round((c.height - h) / 2);
            c.popup("dialog.panel", {x, y, w, h});
            c.tool("dialog.close", {x + w - 51, y + 15, 34, 34}, Icon::Close, "关闭", dismiss, false, 18, false);
            c.label("dialog.title", {x + 26, y + 16, w - 86, 34},
                    help ? "快捷键" : removing ? "从相册移除文件夹？" : "文件夹信息",
                    20, p.title, Align::Left, 650);

            if (help) {
#ifdef __APPLE__
                const char* openKey = "Command + O";
                const char* findKey = "Command + F";
#else
                const char* openKey = "Ctrl + O";
                const char* findKey = "Ctrl + F";
#endif
                const char* actions[] = {"添加文件夹", "搜索文件名", "刷新相册", "上一张 / 下一张",
                                         "收藏或取消收藏", "照片信息", "放大 / 缩小", "还原缩放",
                                         "专注看图", "返回 / 关闭"};
                const char* keys[] = {openKey, findKey, "F5", "←   /   →", "F", "I",
                                      "+   /   −    或滚轮", "0   或双击", "F11", "Esc"};
                for (int i = 0; i < 10; ++i) {
                    const std::string id = "shortcut." + std::to_string(i);
                    const float top = y + 60 + i * 34.f;
                    c.label(id + ".action", {x + 27, top, w / 2, 34}, actions[i], 14, p.text);
                    c.label(id + ".key", {x + w / 2, top, w / 2 - 27, 34}, keys[i], 14, p.accent, Align::Right);
                    if (i < 9) c.fill(id + ".line", {x + 27, top + 33, w - 54, 1}, p.line);
                }
                return;
            }
            const auto& path = library_.folders[dialogFolder_];
            c.symbol("dialog.folder", {x + 26, y + 72, 20, 20}, Icon::Folder, p.accent);
            c.label("dialog.name", {x + 55, y + 67, w - 90, 30}, displayName(path), 16, p.title);
            if (removing) {
                c.label("dialog.caption", {x + 26, y + 102, w - 52, 48},
                        "只移除相册中的记录，不会删除原图。", 14, p.text);
                c.tap("dialog.cancel", {x + w - 219, y + 170, 82, 38}, "取消", dismiss, p.sidebar, p.hover);
                c.label("dialog.cancel.text", {x + w - 219, y + 170, 82, 38}, "取消", 14, p.text, Align::Center);
                c.tap("dialog.remove", {x + w - 126, y + 170, 100, 38}, "确认移除",
                      [this] { removeFolder(); }, "#b94c36", "#a7402a");
                c.label("dialog.remove.text", {x + w - 126, y + 170, 100, 38},
                        "确认移除", 14, "#ffffff", Align::Center);
            } else {
                c.ui.text("dialog.path").position(x + 26, y + 108).size(w - 52, 62)
                    .text(path.u8string()).fontFamily(bodyFont).fontSize(textSize(13)).lineHeight(20).wrap()
                    .maxLines(3).overflow(eui::overflow::Ellipsis).maxWidth(w - 52).color(p.dim).build();
                if (dialogFolder_ < catalog_.albums.size()) {
                    auto& album = catalog_.albums[dialogFolder_];
                    c.label("dialog.status", {x + 26, y + 170, w - 52, 24},
                            album.offline ? "暂时无法访问" :
                            std::to_string(album.indices.size()) + " 张照片，包含子文件夹",
                            13, album.offline ? p.warn : p.dim);
                }
                c.tap("dialog.ask", {x + 16, y + 214, 124, 38}, "从相册移除",
                      [this] { dialog_ = Dialog::Remove; }, clear, p.hover);
                c.label("dialog.ask.text", {x + 16, y + 214, 124, 38},
                        "从相册移除", 14, p.warn, Align::Center);
                c.primary("dialog.copy", {x + w - 151, y + 214, 125, 38}, Icon::Copy,
                          "复制路径", [this] { copyPath(library_.folders[dialogFolder_]); });
            }
        }).build();
}

void Gallery::toast(const Canvas& c) {
    const float w = std::min(c.width - 24, std::max(180.f, 42.f + 5.3f * notice_.size()));
    c.ui.stack("toast." + std::to_string(noticeNumber_))
        .position((c.width - w) / 2, c.height - 70).size(w, 42)
        .zIndex(90).onTimer(3.2f, [this] { notice_.clear(); }).content([&] {
            c.fill("toast.bg", {0, 0, w, 42}, "#243a31f5", 12);
            c.label("toast.text", {7, 0, w - 14, 42}, notice_, 14, "#ffffff", Align::Center);
        }).build();
}

} // namespace zhitou
