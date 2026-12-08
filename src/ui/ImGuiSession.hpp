#pragma once

/// @file ImGuiSession.hpp
/// @brief RAII owner of the ImGui context bound to an SFML window.

#include <SFML/Graphics/RenderWindow.hpp>

namespace gc::ui {

/// Initializes ImGui-SFML for @p window on construction and shuts it down
/// on destruction. Exactly one session may exist at a time.
class ImGuiSession {
public:
    /// @param window     the window ImGui draws into and takes input from.
    /// @param pixelScale physical pixels per logical point; scales the theme.
    /// @throws std::runtime_error if ImGui-SFML fails to initialize.
    ImGuiSession(sf::RenderWindow& window, float pixelScale);
    ~ImGuiSession();

    ImGuiSession(const ImGuiSession&) = delete;
    ImGuiSession& operator=(const ImGuiSession&) = delete;
};

}  // namespace gc::ui
