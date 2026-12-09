// Linux: X11 and Wayland do not report one reliable scale through SFML, so
// the default is 1; set GC_UI_SCALE to scale the interface.

#include "platform/DisplayScale.hpp"

#include <SFML/Window/VideoMode.hpp>

namespace gc::platform {

float detail::nativeDisplayScale(const sf::WindowBase&) { return 1.0f; }

sf::Vector2u usableScreenSize(const sf::WindowBase&) { return sf::VideoMode::getDesktopMode().size; }

void centerWindow(sf::WindowBase&) {}

void rescaleWindow(sf::WindowBase&, float) {}

bool minimumSizeIsInPoints() { return false; }

}  // namespace gc::platform
