// Shared by all platforms: what size a window should have.

#include "platform/WindowSizing.hpp"

#include <algorithm>

namespace gc::platform {
namespace {

sf::Vector2u to_pixels(sf::Vector2u points, float scale);
void limit_size(sf::WindowBase& window, sf::Vector2u minimum, float scale);

}  // namespace

void open_at_size(sf::WindowBase& window, sf::Vector2u size, sf::Vector2u minimum, float scale) {
    const sf::Vector2u pixels =
        fit_to_screen(to_pixels(size, scale), detail::usable_screen_size(window));
    if (window.getSize() != pixels) {
        window.setSize(pixels);
        detail::center_window(window);
    }
    limit_size(window, minimum, scale);
}

void adapt_to_scale(sf::WindowBase& window, sf::Vector2u minimum, float old_scale,
                    float new_scale) {
    limit_size(window, minimum, new_scale);
    detail::enlarge_window(window, new_scale / old_scale);
}

sf::Vector2u fit_to_screen(sf::Vector2u size, sf::Vector2u usable_screen) {
    // Nine tenths: the rest is for the window's frame and some space around.
    const sf::Vector2u largest_size = usable_screen / 10u * 9u;
    if (largest_size.x == 0 || largest_size.y == 0) return size;  // the screen is not known
    return {std::min(size.x, largest_size.x), std::min(size.y, largest_size.y)};
}

namespace {

sf::Vector2u to_pixels(sf::Vector2u points, float scale) {
    return sf::Vector2u(sf::Vector2f(points) * scale);
}

void limit_size(sf::WindowBase& window, sf::Vector2u minimum, float scale) {
    // On a small screen the limit gives way, or the window could not fit.
    detail::set_minimum_size(
        window, fit_to_screen(to_pixels(minimum, scale), detail::usable_screen_size(window)),
        scale);
}

}  // namespace
}  // namespace gc::platform
