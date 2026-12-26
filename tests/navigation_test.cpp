#include "navigation.hpp"

#include <iostream>

#define CHECK(test) do { if (!(test)) { std::cerr << "Failed: " << #test << '\n'; return 1; } } while (false)

int main() {
    using Key = eui::InputKey;
    using zhitou::photoTarget;
    for (auto k : {Key::Left, Key::PageUp, Key::Numpad4, Key::Numpad9}) {
        CHECK(photoTarget(k, 2, 5) == 1);
        CHECK(photoTarget(k, 0, 5) == 0);
    }
    for (auto k : {Key::Right, Key::PageDown, Key::Numpad6, Key::Numpad3}) {
        CHECK(photoTarget(k, 1, 16) == 2);
        CHECK(photoTarget(k, 15, 16) == 15);
    }
    for (auto k : {Key::Home, Key::Numpad7}) CHECK(photoTarget(k, 3, 5) == 0);
    for (auto k : {Key::End, Key::Numpad1}) CHECK(photoTarget(k, 2, 5) == 4);
    CHECK(!photoTarget(Key::End, 0, 0));
    CHECK(!photoTarget(Key::Right, 4, 3));
    CHECK(!photoTarget(Key::I, 3, 5));
    CHECK(!photoTarget(Key::F, 2, 5));
}
