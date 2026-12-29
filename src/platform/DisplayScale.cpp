// Shared by all platforms: the GC_UI_SCALE override and the sanity clamp.

#include "platform/DisplayScale.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

namespace gc::platform {

float display_scale(const sf::WindowBase& window) {
    if (const char* override = std::getenv("GC_UI_SCALE")) {
        try {
            const float scale = std::stof(override);
            if (std::isfinite(scale)) return std::clamp(scale, 0.5f, 4.0f);
        } catch (const std::exception&) {
            // Not a number: ignore it and detect the scale.
        }
    }
    return std::clamp(detail::native_display_scale(window), 0.5f, 4.0f);
}

}  // namespace gc::platform
