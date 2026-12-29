#pragma once

/// @file Icons.hpp
/// @brief Small line icons drawn with ImGui's draw list.

#include <imgui.h>

namespace gc::ui {

/// Icons drawn with lines and curves rather than a font: they need no icon
/// font and stay sharp at any scale.
enum class Icon {
    Sidebar,    ///< a window outline with a narrow left pane: show/hide the sidebar
    Eye,        ///< an open eye: the graph is shown
    EyeClosed,  ///< only the lower lid, a shut eye: the graph is hidden
    Play,       ///< a triangle pointing right: start an animation
    Pause,      ///< two bars: stop it
    Moon,       ///< a crescent: switch to the dark theme
    Sun,        ///< a disc with rays: switch to the light theme
};

/// Draws @p icon centred at @p center in @p color, at its natural size.
void draw_icon(ImDrawList* draw_list, Icon icon, ImVec2 center, ImU32 color);

}  // namespace gc::ui
