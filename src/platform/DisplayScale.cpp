// Shared by all platforms: the GC_UI_SCALE override, the sanity clamp and
// the size of a window that fits its screen.

#include "platform/DisplayScale.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

namespace gc::platform {

float displayScale(const sf::WindowBase& window) {
    if (const char* override = std::getenv("GC_UI_SCALE")) {
        try {
            const float scale = std::stof(override);
            if (std::isfinite(scale)) return std::clamp(scale, 0.5f, 4.0f);
        } catch (const std::exception&) {
            // Not a number: ignore it and detect the scale.
        }
    }
    return std::clamp(detail::nativeDisplayScale(window), 0.5f, 4.0f);
}

sf::Vector2u fitToScreen(sf::Vector2u size, sf::Vector2u usable) {
    // Nine tenths: the rest is for the window's frame and some space around.
    const sf::Vector2u most = usable / 10u * 9u;
    if (most.x == 0 || most.y == 0) return size;  // the screen is not known
    return {std::min(size.x, most.x), std::min(size.y, most.y)};
}

}  // namespace gc::platform
