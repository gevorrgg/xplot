#include "ui/HoverLabel.hpp"

#include "ui/NumberFormat.hpp"
#include "ui/Theme.hpp"

#include <imgui.h>

namespace gc::ui {

void drawHoverLabel(const plot::CurvePoint& point, const Fonts& fonts, float pixelScale) {
    const auto px = [pixelScale](float points) { return points * pixelScale; };

    constexpr ImGuiWindowFlags kFlags =
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;

    // Above and to the right of the point.
    ImGui::SetNextWindowPos({point.screen.x + px(12.0f), point.screen.y - px(12.0f)}, ImGuiCond_Always,
                            {0.0f, 1.0f});
    ImGui::SetNextWindowBgAlpha(0.96f);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {px(10.0f), px(6.0f)});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, px(8.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, px(1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, toImVec4(point.color));

    if (ImGui::Begin("##hover", nullptr, kFlags)) {
        ImGui::PushFont(fonts.bold);
        ImGui::Text("(%s;  %s)", formatNumber(point.coordinates.x).c_str(),
                    formatNumber(point.coordinates.y).c_str());
        ImGui::PopFont();
    }
    ImGui::End();

    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
}

}  // namespace gc::ui
