// Linux: X11 and Wayland do not tell through SFML. A still window is not
// drawn anyway.

#include "platform/WindowVisibility.hpp"

namespace gc::platform {

bool is_window_visible(const sf::WindowBase&) {
    return true;
}

}  // namespace gc::platform
