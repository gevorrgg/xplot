// Linux: windows are sized in pixels and placed by the window manager.

#include "platform/WindowSizing.hpp"

#include <SFML/Window/VideoMode.hpp>

namespace gc::platform::detail {

sf::Vector2u usable_screen_size(const sf::WindowBase&) {
    return sf::VideoMode::getDesktopMode().size;
}

void center_window(sf::WindowBase&) {}

void set_minimum_size(sf::WindowBase& window, sf::Vector2u pixels, float) {
    window.setMinimumSize(pixels);
}

void enlarge_window(sf::WindowBase&, float) {}  // the scale does not change while the app runs

}  // namespace gc::platform::detail
