#pragma once

#include "images.hpp"
#include "library.hpp"
#include "ui.hpp"

#include <optional>

namespace zhitou {

class Gallery {
public:
    void start();
    void shutdown();
    void compose(eui::Ui& ui, const eui::Screen& screen);
    void key(const eui::KeyEvent& event);
    void addFolders(const std::vector<std::string>& paths);
    bool dark() const { return library_.dark || viewing_.has_value(); }

private:
    enum class Dialog { None, Help, Folder, Remove, Sort };

    Library library_;
    fs::path cache_;
    bool cacheInvalid_ = false;
    Catalog catalog_;
    Filter filter_;
    Images images_;
    IconCache icons_;
    std::vector<std::size_t> visible_;
    std::size_t starCount_ = 0;
    bool scanning_ = false;
    double scroll_ = 0, folderScroll_ = 0;
    float pageHeight_ = 0, rowHeight_ = 0;
    int columns_ = 1;
    Dialog dialog_ = Dialog::None;
    std::size_t dialogFolder_ = 0;
    std::string notice_;
    unsigned noticeNumber_ = 0;
    bool focusSearch_ = false, searchOpen_ = false;

    std::optional<std::size_t> viewing_;
    bool info_ = false, immersive_ = false;
    float zoom_ = 1, panX_ = 0, panY_ = 0;
    double lastPhotoClick_ = -1;

    void save();
    void notice(std::string text);
    void chooseFolder();
    void scan();
    void switchSection(Section section, std::size_t folder = 0);
    void filter(bool reset = true);
    void favorite(std::size_t index);
    void removeFolder();
    void focusFolder(std::size_t index);
    void copyPath(const fs::path& path);
    void open(std::size_t position);
    void close();
    void zoom(float factor);
    void resetZoom();
    void revealCurrent();

    void sidebar(const Canvas& canvas, float width);
    void browser(const Canvas& canvas, float left);
    void search(const Canvas& canvas, Box box);
    void grid(const Canvas& canvas, Box box);
    void tile(const Canvas& canvas, const std::string& id, Box box, std::size_t position);
    void empty(const Canvas& canvas, Box box);
    void viewer(const Canvas& canvas);
    void filmstrip(const Canvas& canvas, Box box);
    void details(const Canvas& canvas, Box box, const Photo& photo, const Picture& picture);
    void modal(const Canvas& canvas, float left);
    void toast(const Canvas& canvas);
};

Gallery& gallery();

} // namespace zhitou
