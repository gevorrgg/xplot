#include "ui/widgets/Style.hpp"

#include "ui/widgets/Context.hpp"

#include <utility>

namespace gc::ui {

Style::Style(Style&& other) noexcept
    : m_vars(std::exchange(other.m_vars, 0)),
      m_colors(std::exchange(other.m_colors, 0)),
      m_fonts(std::exchange(other.m_fonts, 0)) {}

Style& Style::color(ImGuiCol part, const ImVec4& color) & {
    ImGui::PushStyleColor(part, color);
    ++m_colors;
    return *this;
}

Style& Style::font(ImFont* font) & {
    ImGui::PushFont(font);
    ++m_fonts;
    return *this;
}

Style& Style::var(ImGuiStyleVar variable, float value) & {
    ImGui::PushStyleVar(variable, value);
    ++m_vars;
    return *this;
}

Style& Style::var(ImGuiStyleVar variable, const ImVec2& value) & {
    ImGui::PushStyleVar(variable, value);
    ++m_vars;
    return *this;
}

void Style::restore() {
    for (; m_fonts > 0; --m_fonts) ImGui::PopFont();
    if (m_colors > 0) ImGui::PopStyleColor(std::exchange(m_colors, 0));
    if (m_vars > 0) ImGui::PopStyleVar(std::exchange(m_vars, 0));
}

float Style::px1(float points) {
    return to_pixels(points);
}

ImVec2 Style::px2(float x, float y) {
    return to_pixels(x, y);
}

}  // namespace gc::ui
