// macOS: the Dock icon comes from the bundle (Assets.car, AppIcon.icns).

#include "platform/WindowIcon.hpp"

namespace gc::platform {

void set_window_icon(sf::WindowBase&, const std::filesystem::path&) {}

}  // namespace gc::platform
