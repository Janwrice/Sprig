#include "gallery.hpp"
#include "navigation.hpp"

#include "eui/app.h"
#include "eui/async.h"
#include "eui/platform.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>

namespace zhitou {

Gallery& gallery() {
    static Gallery instance;
    return instance;
}

void Gallery::start() {
    cache_ = cacheLocation();
    cacheInvalid_ = loadLibrary(cache_, library_) == LoadResult::Invalid;
    if (cacheInvalid_) notice("无法读取 zhitou.cache，已保留原文件");
    scan();
}

void Gallery::shutdown() {
    icons_.clear();
    images_.release();
}

void Gallery::notice(std::string text) {
    ++noticeNumber_;
    notice_ = std::move(text);
}

void Gallery::save() {
    if (cacheInvalid_) {
        notice("缓存不可读，本次更改无法保存。请检查 zhitou.cache");
    } else if (!saveLibrary(cache_, library_)) {
        notice("无法保存相册，请将程序放在可写的文件夹");
    }
}

void Gallery::chooseFolder() {
    eui::platform::FileDialogOptions options;
    options.prompt = "选择照片文件夹";
    options.allowMultiple = true;
    options.parent = glfwGetCurrentContext();
    auto result = eui::platform::selectDirectoryDialog(options);
    if (result.selected()) addFolders(result.paths);
    else if (result.status == eui::platform::FileDialogStatus::Failed)
        notice("无法打开选择窗口，请将文件夹拖入相册");
}

void Gallery::addFolders(const std::vector<std::string>& paths) {
    if (dialog_ != Dialog::None || paths.empty()) return;
    std::optional<std::size_t> first;
    const auto previous = library_.folders.size();
    for (const auto& utf8 : paths) {
        try {
            const auto path = fs::u8path(utf8);
            std::error_code ec;
            if (!fs::is_directory(path, ec)) continue;
            const auto index = library_.add(path);
            if (!first && index < library_.folders.size()) first = index;
        } catch (const std::exception&) {
            // An unrepresentable path shouldn't prevent adding other folders.
        }
    }
    if (!first) {
        notice("请拖入可以访问的文件夹");
        return;
    }
    close();
    if (paths.size() == 1) switchSection(Section::Folder, *first);
    else switchSection(Section::All);
    if (library_.folders.size() == previous) {
        notice("文件夹已在相册中");
    } else {
        folderScroll_ = std::max(0., (double(*first) - 2) * 44);
        save();
    }
    scan();
}

void Gallery::scan() {
    close();
    app::async::cancel("gallery.scan");
    images_.reset();
    catalog_ = {};
    visible_.clear();
    starCount_ = 0;
    scanning_ = !library_.folders.empty();
    if (!scanning_) return;

    app::async::restart("gallery.scan", [folders = library_.folders](const app::async::CancelToken& token) {
        try {
            return std::make_shared<Catalog>(scanFolders(folders, [&] { return token.canceled(); }));
        } catch (const std::exception&) {
            return std::shared_ptr<Catalog>{};
        }
    }, [this](const app::async::Result<std::shared_ptr<Catalog>>& result) {
        scanning_ = false;
        if (result.ok && result.value) {
            catalog_ = std::move(*result.value);
            for (const auto& photo : catalog_.photos) starCount_ += library_.favorites.count(photo.path);
            filter(false);
            if (std::any_of(catalog_.albums.begin(), catalog_.albums.end(),
                            [](const Album& album) { return album.incomplete; }))
                notice("已跳过部分无法读取的文件或子目录");
        } else notice("读取文件夹失败，请刷新重试");
        app::requestUpdate();
    });
}

void Gallery::switchSection(Section section, std::size_t folder) {
    filter_ = {section, folder, ""};
    searchOpen_ = false;
    focusSearch_ = false;
    filter();
}

void Gallery::filter(bool reset) {
    visible_ = selectPhotos(catalog_, library_, filter_);
    if (reset) scroll_ = 0;
}

void Gallery::favorite(std::size_t index) {
    if (index >= catalog_.photos.size()) return;
    const auto& path = catalog_.photos[index].path;
    if (library_.favorites.count(path)) --starCount_;
    else ++starCount_;
    library_.toggleFavorite(path);
    if (filter_.section == Section::Favorites) {
        filter(false);
        if (visible_.empty()) close();
        else if (viewing_) open(std::min(*viewing_, visible_.size() - 1));
    }
    save();
}

void Gallery::focusFolder(std::size_t index) {
    if (index >= library_.folders.size()) return;
    dialogFolder_ = index;
    dialog_ = Dialog::Folder;
}

void Gallery::removeFolder() {
    dialog_ = Dialog::None;
    if (dialogFolder_ >= library_.folders.size()) return;
    library_.remove(dialogFolder_);
    switchSection(Section::All);
    scan();
    notice("已从相册移除，原文件未改动");
    save();
}

void Gallery::copyPath(const fs::path& path) {
    glfwSetClipboardString(glfwGetCurrentContext(), path.u8string().c_str());
    notice("路径已复制");
}

void Gallery::open(std::size_t position) {
    if (position >= visible_.size()) return;
    viewing_ = position;
    resetZoom();
    lastPhotoClick_ = -1;
}

void Gallery::revealCurrent() {
    if (!viewing_ || !rowHeight_ || !pageHeight_) return;
    const double y = double(*viewing_ / columns_) * rowHeight_;
    if (y < scroll_) scroll_ = y;
    else if (y + rowHeight_ > scroll_ + pageHeight_) scroll_ = y + rowHeight_ - pageHeight_;
}

void Gallery::close() {
    if (!viewing_) return;
    revealCurrent();
    viewing_.reset();
    info_ = immersive_ = false;
    images_.closePreview();
}

void Gallery::resetZoom() {
    zoom_ = 1;
    panX_ = panY_ = 0;
}

void Gallery::zoom(float factor) {
    const auto next = std::clamp(zoom_ * factor, 1.f, 12.f);
    panX_ *= next / zoom_;
    panY_ *= next / zoom_;
    zoom_ = next;
    if (zoom_ == 1) resetZoom();
}

void Gallery::key(const eui::KeyEvent& event) {
    if (!event.isDown()) return;
    using Key = eui::InputKey;
    const bool press = event.action == eui::KeyAction::Press;
    const auto key = event.key;
    if (dialog_ != Dialog::None) {
        if (key == Key::Escape) dialog_ = Dialog::None;
    } else if (press && key == Key::O && event.modifiers.shortcut()) {
        chooseFolder();
    } else if (viewing_) {
        if (key == Key::Escape) {
            if (immersive_) immersive_ = false;
            else close();
        } else if (auto target = photoTarget(key, *viewing_, visible_.size())) {
            if (*target != *viewing_) open(*target);
        } else if (key == Key::Equal || key == Key::NumpadAdd) zoom(1.25f);
        else if (key == Key::Minus || key == Key::NumpadSubtract) zoom(.8f);
        else if (key == Key::Digit0 || key == Key::Numpad0) resetZoom();
        else if (press && key == Key::F && !event.modifiers.shortcut()) favorite(visible_[*viewing_]);
        else if (press && key == Key::I) { info_ = !info_; immersive_ = false; }
        else if (press && key == Key::F11) immersive_ = !immersive_;
    } else if (press && key == Key::F && event.modifiers.shortcut() && !library_.folders.empty()) {
        focusSearch_ = searchOpen_ = true;
    } else if (press && key == Key::F5) {
        scan();
    } else if (press && key == Key::F1) {
        dialog_ = Dialog::Help;
    } else if (key == Key::Escape) {
        searchOpen_ = focusSearch_ = false;
        filter_.query.clear();
        filter();
    } else if (key == Key::PageDown) scroll_ += pageHeight_;
    else if (key == Key::PageUp) scroll_ = std::max(0., scroll_ - pageHeight_);
    else if (key == Key::Home) scroll_ = 0;
    else if (key == Key::End) scroll_ = double(visible_.size()) * rowHeight_;
    app::requestUpdate();
}

void Gallery::compose(eui::Ui& ui, const eui::Screen& screen) {
    images_.beginFrame();
    int pixels = 0;
    if (auto* window = glfwGetCurrentContext()) glfwGetFramebufferSize(window, &pixels, nullptr);
    const Canvas c{ui, palette(dark()), screen.width, screen.height, pixels / screen.width, icons_};
    const float left = screen.width < 690 ? 68.f :
        std::round(std::clamp(screen.width * .19f, 182.f, 244.f));
    ui.stack("app").size(c.width, c.height).clip().content([&] {
        c.fill("background", {0, 0, c.width, c.height}, c.p.page);
        if (viewing_) viewer(c);
        else {
            sidebar(c, left);
            browser(c, left);
        }
        if (dialog_ != Dialog::None) modal(c, left);
        if (!notice_.empty()) toast(c);
    }).build();
}

} // namespace zhitou
