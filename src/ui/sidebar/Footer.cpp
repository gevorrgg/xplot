#include "ui/sidebar/Footer.hpp"

#include "plot/view/Zoom.hpp"
#include "ui/Theme.hpp"
#include "ui/widgets/Widgets.hpp"

#include <imgui.h>

#include <cmath>
#include <format>
#include <string>

namespace gc::ui {

void draw_footer(plot::Viewport& viewport, const std::optional<PointText>& cursor) {
    ImGui::Separator();
    if (Button("Reset").tooltip("Back to the origin (Home key)")) viewport.reset();

    // Zoom buttons: an alternative to the mouse wheel, zooming around the
    // centre of the plot; held down, they keep zooming.
    const sf::Vector2f plot_center = viewport.focus_center();
    ImGui::SameLine();
    if (Button("−").id("zoomOut").square().repeat().tooltip("Zoom out (− key)")) {
        viewport.zoom(plot_center, plot::zoom::compute_factor(-plot::zoom::exponent_per_step));
    }
    ImGui::SameLine();
    if (Button("+").id("zoomIn").square().repeat().tooltip("Zoom in (+ key)")) {
        viewport.zoom(plot_center, plot::zoom::compute_factor(plot::zoom::exponent_per_step));
    }

    if (cursor) {
        ImGui::SameLine();
        // One below the other, centred on the buttons: zoomed in far, both are
        // too long for one line. Painted, not laid out: a little taller than
        // the buttons, they would make the panel scroll.
        const ImVec2 text_position = ImGui::GetCursorScreenPos();
        const float row_center_y = text_position.y + ImGui::GetFrameHeight() / 2.0f;
        const std::string text = std::format("x = {}\ny = {}", cursor->x, cursor->y);
        ImGui::GetWindowDrawList()->AddText(
            {text_position.x, std::round(row_center_y - ImGui::GetTextLineHeight())},
            ImGui::GetColorU32(ui::colors().text_muted), text.c_str());
        ImGui::NewLine();
    }
}

}  // namespace gc::ui
