#pragma once

#include "eui/dsl.h"
#include "eui/types.h"
#include "images.hpp"

#include <functional>
#include <map>
#include <string>

namespace zhitou {

using Color = eui::Color;
using Align = eui::HorizontalAlign;
using Action = std::function<void()>;
inline constexpr Color clear{0, 0, 0, 0};

struct Box {
    float x, y, w, h;
    float cx() const { return x + w * .5f; }
    float cy() const { return y + h * .5f; }
};

struct Palette {
    Color page, sidebar, panel, line, hover, selected, title, text, dim;
    Color accent, solid, solidHover, heart, warn;
};

const Palette& palette(bool dark);

enum class Icon {
    Photos, Heart, Liked, Plus, Folder, AddFolder, Refresh, ArrowLeft, ArrowRight,
    ArrowDown, Sort, Search, Close, Check, Moon, Sun, Keyboard, More, Info,
    Large, Medium, Small, Minus, Fit, Copy, Missing, Expand, Shrink, Alert, Back
};

using IconCache = std::map<std::pair<Icon, int>, Texture>;

// EUI sizes fonts by ascender-to-descender height, not the em square.
inline constexpr float textSize(float em) { return em * 1.25f; }
#ifdef _WIN32
inline constexpr char bodyFont[] = "Microsoft YaHei";
#else
inline constexpr char bodyFont[] = "";
#endif

struct Canvas {
    eui::Ui& ui;
    const Palette& p;
    float width, height, dpi;
    IconCache& icons;

    void fill(const std::string& id, Box b, Color color, float radius = 0) const;
    void label(const std::string& id, Box b, const std::string& text, float size,
               Color color, Align align = Align::Left, int weight = 400) const;
    void symbol(const std::string& id, Box b, Icon icon, Color color) const;
    void tap(const std::string& id, Box b, const std::string& name, Action click,
             Color normal, Color hover, float radius = 8) const;
    void tool(const std::string& id, Box b, Icon icon, const std::string& name,
              Action click, bool selected = false, float size = 19, bool tip = true) const;
    void primary(const std::string& id, Box b, Icon icon, const std::string& name,
                 Action click, bool large = false) const;
    void popup(const std::string& id, Box b) const;
};

} // namespace zhitou
