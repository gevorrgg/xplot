// Linux: X11 and Wayland do not report one reliable scale through SFML, so
// the default is 1; set GC_UI_SCALE to scale the interface.

#include "platform/DisplayScale.hpp"

namespace gc::platform::detail {

float native_display_scale(const sf::WindowBase&) {
    return 1.0f;
}

}  // namespace gc::platform::detail
