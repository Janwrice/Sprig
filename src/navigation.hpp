#pragma once

#include "eui/types.h"

#include <cstddef>
#include <optional>

namespace zhitou {

// Windows can report the same navigation scan code without the extended
// flag, in which case GLFW delivers the corresponding numeric keypad key.
inline std::optional<std::size_t> photoTarget(eui::InputKey key, std::size_t current,
                                              std::size_t count) {
    using Key = eui::InputKey;
    if (current >= count) return std::nullopt;
    switch (key) {
    case Key::Left:  case Key::PageUp:   case Key::Numpad4: case Key::Numpad9:
        return current > 0 ? current - 1 : current;
    case Key::Right: case Key::PageDown: case Key::Numpad6: case Key::Numpad3:
        return current + 1 < count ? current + 1 : current;
    case Key::Home:  case Key::Numpad7: return 0;
    case Key::End:   case Key::Numpad1: return count - 1;
    default: return std::nullopt;
    }
}

} // namespace zhitou
