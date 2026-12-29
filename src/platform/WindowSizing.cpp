// Shared by all platforms: what size a window should have.

#include "platform/WindowSizing.hpp"

#include <algorithm>

namespace gc::platform {
namespace {

sf::Vector2u toPixels(sf::Vector2u points, float scale) { return sf::Vector2u(sf::Vector2f(points) * scale); }

void limitSize(sf::WindowBase& window, sf::Vector2u minimum, float scale) {
    // On a small screen the limit gives way, or the window could not fit.
    detail::setMinimumSize(window, fitToScreen(toPixels(minimum, scale), detail::usableScreenSize(window)), scale);
}

}  // namespace

void openAtSize(sf::WindowBase& window, sf::Vector2u size, sf::Vector2u minimum, float scale) {
    const sf::Vector2u pixels = fitToScreen(toPixels(size, scale), detail::usableScreenSize(window));
    if (window.getSize() != pixels) {
        window.setSize(pixels);
        detail::centerWindow(window);
    }
    limitSize(window, minimum, scale);
}

void adaptToScale(sf::WindowBase& window, sf::Vector2u minimum, float oldScale, float newScale) {
    limitSize(window, minimum, newScale);
    detail::enlargeWindow(window, newScale / oldScale);
}

sf::Vector2u fitToScreen(sf::Vector2u size, sf::Vector2u usable_screen) {
    // Nine tenths: the rest is for the window's frame and some space around.
    const sf::Vector2u largest_size = usable_screen / 10u * 9u;
    if (largest_size.x == 0 || largest_size.y == 0) return size;  // the screen is not known
    return {std::min(size.x, largest_size.x), std::min(size.y, largest_size.y)};
}

}  // namespace gc::platform
