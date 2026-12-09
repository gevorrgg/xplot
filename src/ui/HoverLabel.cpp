#include "ui/HoverLabel.hpp"

#include "ui/NumberFormat.hpp"
#include "ui/Theme.hpp"
#include "ui/widgets/Context.hpp"
#include "ui/widgets/Style.hpp"
#include "ui/widgets/Widgets.hpp"

#include <imgui.h>

#include <format>

namespace gc::ui {

void drawHoverLabel(const plot::CurvePoint& point) {
    constexpr ImGuiWindowFlags kFlags =
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;

    // Above and to the right of the point.
    ImGui::SetNextWindowPos({point.screen.x + px(12.0f), point.screen.y - px(12.0f)}, ImGuiCond_Always,
                            {0.0f, 1.0f});
    ImGui::SetNextWindowBgAlpha(0.96f);

    const Style bubble = Style()
                             .padding(10.0f, 6.0f)
                             .rounding(8.0f)
                             .borderPixels(px(1.0f))
                             .color(ImGuiCol_Border, point.color ? toImVec4(displayColor(*point.color)) : colors().text);
    if (ImGui::Begin("##hover", nullptr, kFlags)) {
        Text(std::format("({};  {})", formatNumber(point.coordinates.x), formatNumber(point.coordinates.y))).bold();
    }
    ImGui::End();
}

}  // namespace gc::ui
