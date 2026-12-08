// Shared by all platforms: the GC_UI_SCALE override and the sanity clamp.

#include "platform/DisplayScale.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>

namespace gc::platform {

float displayScale(const sf::WindowBase& window) {
    if (const char* override = std::getenv("GC_UI_SCALE")) {
        try {
            return std::clamp(std::stof(override), 0.5f, 4.0f);
        } catch (const std::exception&) {
            // Not a number: ignore it and detect the scale.
        }
    }
    return std::clamp(detail::nativeDisplayScale(window), 0.5f, 4.0f);
}

}  // namespace gc::platform
