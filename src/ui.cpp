#include "ui.hpp"

#include <algorithm>
#include <cmath>

namespace zhitou {

const Palette& palette(bool dark) {
    static const Palette light{
        "#fdfdfb", "#f0f3ed", "#ffffff", "#e0e5de", "#e5ebe4", "#dcebe1",
        "#1b3029", "#3e5048", "#758179", "#1a694e", "#20674e", "#19583f",
        "#e86b56", "#bf512f"
    };
    static const Palette night{
        "#181e1c", "#1e2723", "#27312d", "#34413b", "#303e37", "#2c493d",
        "#f2f6ef", "#cfdbd4", "#97aaa0", "#9fd8b6", "#297557", "#358766",
        "#ff8973", "#f2ae83"
    };
    return dark ? night : light;
}

namespace {

const char* strokes(Icon icon) {
    switch (icon) {
    case Icon::Photos: return R"(<rect x="3" y="3" width="18" height="18" rx="4"/><circle cx="8.5" cy="8.5" r="1.6"/><path d="M3 16l4-4 5 5 5-7 4 5"/>)";
    case Icon::Heart: return R"(<path d="M12 20.5C9.4 18.4 2.5 14 2.5 8.6A5.2 5.2 0 0 1 12 5.9a5.2 5.2 0 0 1 9.5 2.7C21.5 14 14.6 18.4 12 20.5Z"/>)";
    case Icon::Liked: return R"(<path fill="#fff" d="M12 20.5C9.4 18.4 2.5 14 2.5 8.6A5.2 5.2 0 0 1 12 5.9a5.2 5.2 0 0 1 9.5 2.7C21.5 14 14.6 18.4 12 20.5Z"/>)";
    case Icon::Plus: return R"(<path d="M4.5 12h15M12 4.5v15"/>)";
    case Icon::Minus: return R"(<path d="M4.5 12h15"/>)";
    case Icon::Folder: return R"(<path d="M2.5 6.5a2 2 0 0 1 2-2H10l2.4 2.6h7.1a2 2 0 0 1 2 2v8.4a2 2 0 0 1-2 2h-15a2 2 0 0 1-2-2ZM3 10h18"/>)";
    case Icon::AddFolder: return R"(<path d="M2.5 6.5a2 2 0 0 1 2-2H10l2.4 2.6h7.1a2 2 0 0 1 2 2v8.4a2 2 0 0 1-2 2h-15a2 2 0 0 1-2-2ZM9 13h6m-3-3v6"/>)";
    case Icon::Refresh: return R"(<path d="M4 10a8.3 8.3 0 0 1 14.3-3.6L21 9m-5.3 0H21V3.7M20 14a8.3 8.3 0 0 1-14.3 3.6L3 15m5.3 0H3v5.3"/>)";
    case Icon::ArrowLeft: return R"(<path d="m15 5-7 7 7 7"/>)";
    case Icon::ArrowRight: return R"(<path d="m9 5 7 7-7 7"/>)";
    case Icon::Back: return R"(<path d="M20 12H4m7-7-7 7 7 7"/>)";
    case Icon::ArrowDown: return R"(<path d="m5 9 7 7 7-7"/>)";
    case Icon::Sort: return R"(<path d="M3 5h12M3 10h9M3 15h6M18 5v15m-4-4 4 4 4-4"/>)";
    case Icon::Search: return R"(<circle cx="10.5" cy="10.5" r="7"/><path d="m16 16 5 5"/>)";
    case Icon::Close: return R"(<path d="m5.5 5.5 13 13m0-13-13 13"/>)";
    case Icon::Check: return R"(<path d="m4 12 5.5 5.5L20 6"/>)";
    case Icon::Moon: return R"(<path d="M21 13A9 9 0 0 1 11 3a9 9 0 1 0 10 10Z"/>)";
    case Icon::Sun: return R"(<circle cx="12" cy="12" r="4.3"/><path d="M12 1.8v2.1M12 20v2.1M1.8 12H4M20 12h2.1M4.8 4.8l1.5 1.5m11.4 11.4 1.5 1.5m0-14.4-1.5 1.5M6.3 17.7l-1.5 1.5"/>)";
    case Icon::Keyboard: return R"(<rect x="2" y="5" width="20" height="14" rx="3"/><path d="M6 9h.1m3.9 0h.1m3.9 0h.1m3.9 0h.1M6 12h.1m3.9 0h.1m3.9 0h.1m3.9 0h.1M8 15.3h8"/>)";
    case Icon::More: return R"(<path stroke-width="3.2" d="M5 12h.1M12 12h.1M19 12h.1"/>)";
    case Icon::Info: return R"(<circle cx="12" cy="12" r="9"/><path d="M12 11v5m0-9v.4"/>)";
    case Icon::Large: return R"(<rect x="3" y="4" width="18" height="16" rx="2"/>)";
    case Icon::Medium: return R"(<rect x="3" y="3" width="7" height="7" rx="1"/><rect x="14" y="3" width="7" height="7" rx="1"/><rect x="3" y="14" width="7" height="7" rx="1"/><rect x="14" y="14" width="7" height="7" rx="1"/>)";
    case Icon::Small: return R"(<path stroke-width="3.7" d="M4 4h.3M12 4h.3M20 4h.3M4 12h.3M12 12h.3M20 12h.3M4 20h.3M12 20h.3M20 20h.3"/>)";
    case Icon::Fit: return R"(<path d="M3 8V3h5m8 0h5v5M3 16v5h5m8 0h5v-5"/><rect x="6.5" y="8" width="11" height="8" rx="1"/>)";
    case Icon::Expand: return R"(<path d="M3 9V3h6m6 0h6v6M3 15v6h6m6 0h6v-6"/>)";
    case Icon::Shrink: return R"(<path d="M9 3v6H3m12-6v6h6M9 21v-6H3m12 6v-6h6"/>)";
    case Icon::Copy: return R"(<rect x="8" y="8" width="13" height="13" rx="2"/><path d="M5 16a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h9a2 2 0 0 1 2 2"/>)";
    case Icon::Missing: return R"(<path d="M4 8v10a2 2 0 0 0 2 2h10M8 4h10a2 2 0 0 1 2 2v10M4 16l5-5m6 0 2-2 3 3M2 2l20 20"/>)";
    case Icon::Alert: return R"(<circle cx="12" cy="12" r="9"/><path d="M12 7v6m0 3v.2"/>)";
    }
    return "";
}

} // namespace

void Canvas::fill(const std::string& id, Box b, Color color, float radius) const {
    ui.rect(id).position(b.x, b.y).size(b.w, b.h).color(color).radius(radius).build();
}

void Canvas::label(const std::string& id, Box b, const std::string& text, float size,
                   Color color, Align align, int weight) const {
    ui.text(id).position(b.x, b.y).size(b.w, b.h).text(text)
        .fontFamily(weight < 600 ? bodyFont : "").fontSize(textSize(size))
        .fontWeight(weight).lineHeight(std::ceil(size * 1.42f))
        .maxWidth(b.w).maxLines(1).overflow(eui::overflow::Ellipsis)
        .horizontalAlign(align).verticalAlign(eui::VerticalAlign::Center).color(color).build();
}

void Canvas::symbol(const std::string& id, Box b, Icon icon, Color color) const {
    const float scale = std::max(1.f, dpi);
    const int px = int(std::round(b.w * scale));
    auto& texture = icons[{icon, px}];
    if (!texture) {
        auto svg = std::string(R"(<svg width="24" height="24" viewBox="0 0 24 24" fill="none" stroke="#fff" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round">)") +
            strokes(icon) + "</svg>";
        texture = makeIconTexture(std::move(svg), px);
    }
    ui.image(id).position(std::round(b.x * scale) / scale, std::round(b.y * scale) / scale)
        .size(px / scale, px / scale).texture(texture, static_cast<unsigned>(icon) + 1)
        .tint(color).contain().build();
}

void Canvas::tap(const std::string& id, Box b, const std::string& name, Action click,
                 Color normal, Color hover, float radius) const {
    ui.rect(id).position(b.x, b.y).size(b.w, b.h).radius(radius)
        .states(normal, hover, eui::mixColor(hover, p.title, .09f))
        .accessibleName(name).onClick(std::move(click)).build();
}

void Canvas::tool(const std::string& id, Box b, Icon icon, const std::string& name,
                  Action click, bool selected, float size, bool tip) const {
    tap(id, b, name, std::move(click), selected ? p.selected : clear,
        selected ? eui::mixColor(p.selected, p.accent, .10f) : p.hover);
    symbol(id + ".glyph", {b.cx() - size / 2, b.cy() - size / 2, size, size}, icon,
           selected ? p.accent : p.text);
    if (!tip) return;
    const auto widthHint = std::clamp(20.f + 4.6f * name.size(), 60.f, 160.f);
    const auto left = std::clamp(b.cx() - widthHint / 2, 4.f, std::max(4.f, width - widthHint - 4));
    const auto top = b.y > height / 2 ? b.y - 36 : b.y + b.h + 6;
    ui.stack(id + ".tip").position(left, top).size(widthHint, 28).zIndex(25)
        .hoverOpacityFrom(id).content([&] {
            fill(id + ".bubble", {0, 0, widthHint, 28}, "#24322cef", 6);
            label(id + ".hint", {0, 0, widthHint, 28}, name, 12, "#ffffff", Align::Center);
        }).build();
}

void Canvas::primary(const std::string& id, Box b, Icon icon, const std::string& name,
                     Action click, bool large) const {
    tap(id, b, name, std::move(click), p.solid, p.solidHover, large ? 11 : 9);
    const float size = large ? 16.f : 14.f, glyph = large ? 21.f : 18.f;
    float start = b.cx() - (size * (name.size() / 3) + glyph + 8) * .5f;
    symbol(id + ".icon", {start, b.cy() - glyph / 2, glyph, glyph}, icon, "#ffffff");
    label(id + ".name", {start + glyph + 8, b.y, size * (name.size() / 3) + 6, b.h},
          name, size, "#ffffff", Align::Left, 600);
}

void Canvas::popup(const std::string& id, Box b) const {
    ui.rect(id).position(b.x, b.y).size(b.w, b.h).radius(15).color(p.panel)
        .border(1, p.line).shadow(28, 8, "#0b201f22").blockPointer().build();
}

} // namespace zhitou
