#include "ui/widgets/Style.hpp"

#include "ui/widgets/Context.hpp"

#include <utility>

namespace gc::ui {

Style::Style(Style&& other) noexcept
    : m_variable_count(std::exchange(other.m_variable_count, 0)),
      m_color_count(std::exchange(other.m_color_count, 0)),
      m_font_count(std::exchange(other.m_font_count, 0)) {}

Style& Style::color(ImGuiCol part, const ImVec4& color) & {
    ImGui::PushStyleColor(part, color);
    ++m_color_count;
    return *this;
}

Style& Style::font(ImFont* font) & {
    ImGui::PushFont(font);
    ++m_font_count;
    return *this;
}

Style& Style::style_variable(ImGuiStyleVar variable, float value) & {
    ImGui::PushStyleVar(variable, value);
    ++m_variable_count;
    return *this;
}

Style& Style::style_variable(ImGuiStyleVar variable, const ImVec2& value) & {
    ImGui::PushStyleVar(variable, value);
    ++m_variable_count;
    return *this;
}

void Style::restore() {
    for (; m_font_count > 0; --m_font_count) ImGui::PopFont();
    if (m_color_count > 0) ImGui::PopStyleColor(std::exchange(m_color_count, 0));
    if (m_variable_count > 0) ImGui::PopStyleVar(std::exchange(m_variable_count, 0));
}

float Style::scale_number(float points) {
    return to_pixels(points);
}

ImVec2 Style::scale_vector(float x, float y) {
    return to_pixels(x, y);
}

}  // namespace gc::ui
