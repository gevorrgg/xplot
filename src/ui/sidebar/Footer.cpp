#include "ui/sidebar/Footer.hpp"

#include "plot/Zoom.hpp"
#include "ui/NumberFormat.hpp"
#include "ui/widgets/Widgets.hpp"

#include <imgui.h>

#include <format>

namespace gc::ui {

void drawFooter(plot::Viewport& viewport, std::optional<plot::Vec2d> cursor) {
    ImGui::Separator();
    if (Button("Reset").tooltip("Back to the origin (Home key)")) viewport.reset();

    // Zoom buttons: an alternative to the mouse wheel, zooming around the
    // centre of the plot; held down, they keep zooming.
    const sf::Vector2f plotCenter = viewport.focusCenter();
    ImGui::SameLine();
    if (Button("−").id("zoomOut").square().repeat().tooltip("Zoom out (− key)")) {
        viewport.zoom(plotCenter, plot::zoom::factor(-plot::zoom::kPerStep));
    }
    ImGui::SameLine();
    if (Button("+").id("zoomIn").square().repeat().tooltip("Zoom in (+ key)")) {
        viewport.zoom(plotCenter, plot::zoom::factor(plot::zoom::kPerStep));
    }

    if (cursor) {
        ImGui::SameLine();
        Text(std::format("x = {}   y = {}", formatNumber(cursor->x), formatNumber(cursor->y)))
            .muted()
            .alignedToFrame();
    }
}

}  // namespace gc::ui
