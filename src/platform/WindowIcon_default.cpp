// Windows and Linux: the window manager takes the icon from the window.

#include "platform/WindowIcon.hpp"

#include <SFML/Graphics/Image.hpp>

namespace gc::platform {

void set_window_icon(sf::WindowBase& window, const std::filesystem::path& path) {
    if (sf::Image icon; icon.loadFromFile(path)) window.setIcon(icon.getSize(), icon.getPixelsPtr());
}

}  // namespace gc::platform
