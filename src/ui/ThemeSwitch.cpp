#include "ui/ThemeSwitch.hpp"

#include "ui/widgets/Containers.hpp"
#include "ui/widgets/Context.hpp"
#include "ui/widgets/Widgets.hpp"

#include <imgui.h>

#include <algorithm>

namespace gc::ui {
namespace {

/// Corner radius of the button's island, as the button that shows the sidebar.
constexpr float kRounding = 9.0f;

}  // namespace

void ThemeSwitch::followSystem(bool systemDark) {
    if (m_system == systemDark) return;
    m_system = systemDark;
    m_dark = systemDark;
}

float ThemeSwitch::opacity() const {
    // Smoothstep: starts and stops gently.
    const auto t = static_cast<float>(std::clamp(m_fade, 0.0, 1.0));
    return t * t * (3.0f - 2.0f * t);
}

sf::FloatRect ThemeSwitch::bounds(sf::Vector2f windowSize) const {
    const float size = to_pixels(kButtonSize);
    const float top = m_rowCenter ? *m_rowCenter - size / 2.0f : to_pixels(m_margin);
    return {{windowSize.x - to_pixels(m_margin) - size, top}, {size, size}};
}

bool ThemeSwitch::mouseInCorner(sf::Vector2f windowSize) const {
    if (!ImGui::IsMousePosValid()) return false;
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const float corner = to_pixels(kCornerSize);
    return mouse.x >= windowSize.x - corner && mouse.x <= windowSize.x && mouse.y >= 0.0f && mouse.y <= corner;
}

bool ThemeSwitch::covers(sf::Vector2f point, sf::Vector2f windowSize) const {
    return opacity() > 0.0f && bounds(windowSize).contains(point);
}

void ThemeSwitch::draw(double elapsed_seconds, sf::Vector2f windowSize) {
    const double dt = std::clamp(elapsed_seconds, 0.0, 0.1);
    m_mouseNear = mouseInCorner(windowSize);
    if (m_mouseNear) {
        m_stay = std::max(m_stay, kLingerSeconds);
    } else {
        m_stay = std::max(0.0, m_stay - dt);
    }
    const double step = dt / kFadeSeconds;
    m_fade = std::clamp(m_fade + (m_stay > 0.0 ? step : -step), 0.0, 1.0);

    const float alpha = opacity();
    if (alpha <= 0.0f) return;

    const sf::FloatRect box = bounds(windowSize);
    const Island island("##themeSwitch", {
        .bounds = box,
        .rounding = kRounding,
        .translucent = true,
        .shadow = true,
        .alpha = alpha,
        .padding = ImVec2{0.0f, 0.0f},
        .scrollbar = false,
    });

    const float icon = ImGui::GetFrameHeight();
    ImGui::SetCursorPos({(box.size.x - icon) / 2.0f, (box.size.y - icon) / 2.0f});
    if (IconButton(m_dark ? Icon::Sun : Icon::Moon, "theme").tooltip(m_dark ? "Light theme" : "Dark theme")) {
        toggle();
    }
}

}  // namespace gc::ui
