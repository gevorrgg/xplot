#include "ui/HoverLabel.hpp"

#include "ui/Theme.hpp"
#include "ui/widgets/Context.hpp"
#include "ui/widgets/Style.hpp"
#include "ui/widgets/Widgets.hpp"

#include <imgui.h>

#include <format>

namespace gc::ui {

void draw_hover_label(const plot::CurvePoint& point, const PointText& coordinates) {
    constexpr ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;

    // Above and to the right of the point.
    ImGui::SetNextWindowPos({point.screen.x + to_pixels(12.0f), point.screen.y - to_pixels(12.0f)},
                            ImGuiCond_Always, {0.0f, 1.0f});
    ImGui::SetNextWindowBgAlpha(0.96f);

    const Style bubble =
        Style()
            .padding(10.0f, 6.0f)
            .rounding(8.0f)
            .border_pixels(to_pixels(1.0f))
            .color(ImGuiCol_Border, point.color ? ui::to_im_vec4(ui::display_color(*point.color))
                                                : ui::colors().text);
    if (ImGui::Begin("##hover", nullptr, flags)) {
        Text(std::format("({};  {})", coordinates.x, coordinates.y)).bold();
    }
    ImGui::End();
}

}  // namespace gc::ui
