// Linux: windows are sized in pixels and placed by the window manager.

#include "platform/WindowSizing.hpp"

#include <SFML/Window/VideoMode.hpp>

namespace gc::platform::detail {

sf::Vector2u usableScreenSize(const sf::WindowBase&) { return sf::VideoMode::getDesktopMode().size; }

void centerWindow(sf::WindowBase&) {}

void setMinimumSize(sf::WindowBase& window, sf::Vector2u pixels, float) { window.setMinimumSize(pixels); }

void enlargeWindow(sf::WindowBase&, float) {}  // the scale does not change while the app runs

}  // namespace gc::platform::detail
