#include "ui/ThemeSwitch.hpp"

#include "ui/widgets/Containers.hpp"
#include "ui/widgets/Context.hpp"
#include "ui/widgets/Widgets.hpp"

#include <imgui.h>

#include <algorithm>

namespace gc::ui {
namespace {

/// Corner radius of the button's island, as the button that shows the sidebar.
constexpr float rounding = 9.0f;

}  // namespace

void ThemeSwitch::follow_system(bool system_dark) {
    if (m_is_system_dark == system_dark) return;
    m_is_system_dark = system_dark;
    m_is_dark = system_dark;
}

float ThemeSwitch::opacity() const {
    // Smoothstep: starts and stops gently.
    const auto fade_progress = static_cast<float>(std::clamp(m_fade_progress, 0.0, 1.0));
    return fade_progress * fade_progress * (3.0f - 2.0f * fade_progress);
}

sf::FloatRect ThemeSwitch::bounds(sf::Vector2f window_size) const {
    const float button_size = to_pixels(logical_button_size);
    const float top = m_row_center ? *m_row_center - button_size / 2.0f : to_pixels(m_margin);
    return {{window_size.x - to_pixels(m_margin) - button_size, top}, {button_size, button_size}};
}

bool ThemeSwitch::is_mouse_in_corner(sf::Vector2f window_size) const {
    if (!ImGui::IsMousePosValid()) return false;
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const float corner_size = to_pixels(logical_corner_size);
    return mouse.x >= window_size.x - corner_size && mouse.x <= window_size.x && mouse.y >= 0.0f &&
           mouse.y <= corner_size;
}

bool ThemeSwitch::covers(sf::Vector2f point, sf::Vector2f window_size) const {
    return opacity() > 0.0f && bounds(window_size).contains(point);
}

void ThemeSwitch::draw(double elapsed_seconds, sf::Vector2f window_size) {
    const double clamped_seconds = std::clamp(elapsed_seconds, 0.0, 0.1);
    m_is_mouse_near = is_mouse_in_corner(window_size);
    if (m_is_mouse_near) {
        m_seconds_left = std::max(m_seconds_left, linger_seconds);
    } else {
        m_seconds_left = std::max(0.0, m_seconds_left - clamped_seconds);
    }
    const double fade_step = clamped_seconds / fade_seconds;
    m_fade_progress =
        std::clamp(m_fade_progress + (m_seconds_left > 0.0 ? fade_step : -fade_step), 0.0, 1.0);

    const float alpha = opacity();
    if (alpha <= 0.0f) return;

    const sf::FloatRect button_bounds = bounds(window_size);
    const Island island("##themeSwitch", {
                                             .bounds = button_bounds,
                                             .rounding = rounding,
                                             .translucent = true,
                                             .shadow = true,
                                             .alpha = alpha,
                                             .padding = ImVec2{0.0f, 0.0f},
                                             .scrollbar = false,
                                         });

    const float icon_size = ImGui::GetFrameHeight();
    ImGui::SetCursorPos(
        {(button_bounds.size.x - icon_size) / 2.0f, (button_bounds.size.y - icon_size) / 2.0f});
    if (IconButton(m_is_dark ? Icon::Sun : Icon::Moon, "theme")
            .tooltip(m_is_dark ? "Light theme" : "Dark theme")) {
        toggle();
    }
}

}  // namespace gc::ui
