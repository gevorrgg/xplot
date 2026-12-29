#pragma once

/// @file WindowIcon.hpp
/// @brief The icon in the title bar and taskbar.

#include <SFML/Window/WindowBase.hpp>

#include <filesystem>

namespace gc::platform {

/// Sets @p window's title-bar and taskbar icon from the PNG at @p path, on
/// platforms where the program sets it at run time (Windows, Linux). A macOS
/// app gets its Dock icon from the bundle, so there this does nothing.
/// A missing or unreadable file leaves the default icon.
void set_window_icon(sf::WindowBase& window, const std::filesystem::path& path);

}  // namespace gc::platform
