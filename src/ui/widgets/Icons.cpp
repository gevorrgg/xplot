#include "ui/widgets/Icons.hpp"

#include "ui/widgets/Context.hpp"

namespace gc::ui {
namespace {

/// Line width of every icon, in logical points.
constexpr float kStroke = 1.25f;

void drawSidebarGlyph(ImDrawList* drawList, ImVec2 c, ImU32 color) {
    const float w = px(16.0f), h = px(13.0f), thickness = px(kStroke);
    const ImVec2 min{c.x - w / 2.0f, c.y - h / 2.0f};
    const ImVec2 max{c.x + w / 2.0f, c.y + h / 2.0f};
    drawList->AddRect(min, max, color, px(3.0f), ImDrawFlags_None, thickness);
    const float divider = min.x + w * 0.36f;
    drawList->AddLine({divider, min.y}, {divider, max.y}, color, thickness);
}

/// An almond outline with a small pupil when @p open; when closed, only the
/// lower lid.
void drawEye(ImDrawList* drawList, ImVec2 c, bool open, ImU32 color) {
    const float a = px(13.0f) / 2.0f;  // half the width
    const float h = px(13.0f) * 0.3f;  // half the height of the almond
    const float thickness = px(kStroke);
    // A quadratic Bézier peaks at half its control point's offset.
    if (open) {
        drawList->PathLineTo({c.x - a, c.y});
        drawList->PathBezierQuadraticCurveTo({c.x, c.y - 2.0f * h}, {c.x + a, c.y});
        drawList->PathBezierQuadraticCurveTo({c.x, c.y + 2.0f * h}, {c.x - a, c.y});
        drawList->PathStroke(color, ImDrawFlags_Closed, thickness);
        drawList->AddCircleFilled(c, h * 0.5f, color);
    } else {
        drawList->PathLineTo({c.x - a, c.y - 0.25f * h});
        drawList->PathBezierQuadraticCurveTo({c.x, c.y + 1.5f * h}, {c.x + a, c.y - 0.25f * h});
        drawList->PathStroke(color, ImDrawFlags_None, thickness);
    }
}

}  // namespace

void drawIcon(ImDrawList* drawList, Icon icon, ImVec2 center, ImU32 color) {
    switch (icon) {
        case Icon::Sidebar: drawSidebarGlyph(drawList, center, color); break;
        case Icon::Eye: drawEye(drawList, center, true, color); break;
        case Icon::EyeClosed: drawEye(drawList, center, false, color); break;
    }
}

}  // namespace gc::ui
