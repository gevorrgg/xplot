#include "ui/widgets/Icons.hpp"

#include "ui/widgets/Context.hpp"

#include <cmath>
#include <numbers>

namespace gc::ui {
namespace {

/// Line width of every icon, in logical points.
constexpr float kStroke = 1.25f;

void drawSidebarGlyph(ImDrawList* drawList, ImVec2 center, ImU32 color) {
    const float width = to_pixels(16.0f), height = to_pixels(13.0f), thickness = to_pixels(kStroke);
    const ImVec2 min{center.x - width / 2.0f, center.y - height / 2.0f};
    const ImVec2 max{center.x + width / 2.0f, center.y + height / 2.0f};
    drawList->AddRect(min, max, color, to_pixels(3.0f), ImDrawFlags_None, thickness);
    const float divider = min.x + width * 0.36f;
    drawList->AddLine({divider, min.y}, {divider, max.y}, color, thickness);
}

/// An almond outline with a small pupil when @p is_open; when closed, only the
/// lower lid.
void drawEye(ImDrawList* drawList, ImVec2 center, bool is_open, ImU32 color) {
    const float half_width = to_pixels(13.0f) / 2.0f;   // half the width
    const float half_height = to_pixels(13.0f) * 0.3f;  // half the height of the almond
    const float thickness = to_pixels(kStroke);
    // A quadratic Bézier peaks at half its control point's offset.
    if (is_open) {
        drawList->PathLineTo({center.x - half_width, center.y});
        drawList->PathBezierQuadraticCurveTo({center.x, center.y - 2.0f * half_height},
                                             {center.x + half_width, center.y});
        drawList->PathBezierQuadraticCurveTo({center.x, center.y + 2.0f * half_height},
                                             {center.x - half_width, center.y});
        drawList->PathStroke(color, ImDrawFlags_Closed, thickness);
        drawList->AddCircleFilled(center, half_height * 0.5f, color);
    } else {
        drawList->PathLineTo({center.x - half_width, center.y - 0.25f * half_height});
        drawList->PathBezierQuadraticCurveTo(
            {center.x, center.y + 1.5f * half_height},
            {center.x + half_width, center.y - 0.25f * half_height});
        drawList->PathStroke(color, ImDrawFlags_None, thickness);
    }
}

/// A solid triangle pointing right, its weight centred on @p center.
void drawPlay(ImDrawList* drawList, ImVec2 center, ImU32 color) {
    const float half_height = to_pixels(11.0f) / 2.0f;  // half the height
    const float width = half_height * 1.7f;             // nearly equilateral
    const float left = center.x - width / 3.0f;  // the centroid sits a third in from the flat side
    drawList->AddTriangleFilled({left, center.y - half_height}, {left + width, center.y},
                                {left, center.y + half_height}, color);
}

/// Two solid upright bars.
void drawPause(ImDrawList* drawList, ImVec2 center, ImU32 color) {
    const float half_height = to_pixels(11.0f) / 2.0f, bar_width = to_pixels(3.0f),
                gap = to_pixels(3.0f);
    drawList->AddRectFilled({center.x - gap / 2.0f - bar_width, center.y - half_height},
                            {center.x - gap / 2.0f, center.y + half_height}, color,
                            to_pixels(0.75f));
    drawList->AddRectFilled({center.x + gap / 2.0f, center.y - half_height},
                            {center.x + gap / 2.0f + bar_width, center.y + half_height}, color,
                            to_pixels(0.75f));
}

/// A crescent: a disc with an equal disc, shifted up and to the right, cut
/// out of it. Its outline is the outer arc of the first circle and the inner
/// arc of the second, which meet where the circles cross.
void drawMoon(ImDrawList* drawList, ImVec2 center, ImU32 color) {
    const float radius = to_pixels(6.5f);
    const float cutout_distance = 0.95f * radius;                // distance between the centres
    const float direction = -std::numbers::pi_v<float> / 4.0f;   // up and to the right (screen y points down)
    const float half_cut_angle = std::acos(
        cutout_distance / (2.0f * radius));  // half the angle the cut-out spans on each circle
    const ImVec2 cutout_center{center.x + cutout_distance * std::cos(direction),
                               center.y + cutout_distance * std::sin(direction)};
    drawList->PathArcTo(center, radius, direction + half_cut_angle,
                        direction + 2.0f * std::numbers::pi_v<float> - half_cut_angle, 32);
    drawList->PathArcTo(cutout_center, radius,
                        direction + std::numbers::pi_v<float> + half_cut_angle,
                        direction + std::numbers::pi_v<float> - half_cut_angle, 24);
    drawList->PathStroke(color, ImDrawFlags_Closed, to_pixels(kStroke));
}

/// A small disc and eight short rays around it.
void drawSun(ImDrawList* drawList, ImVec2 center, ImU32 color) {
    const float thickness = to_pixels(kStroke);
    drawList->AddCircle(center, to_pixels(3.5f), color, 24, thickness);
    const float inner_radius = to_pixels(5.8f), outer_radius = to_pixels(7.8f);
    for (int i = 0; i < 8; ++i) {
        const float angle = static_cast<float>(i) * std::numbers::pi_v<float> / 4.0f;
        const ImVec2 direction{std::cos(angle), std::sin(angle)};
        drawList->AddLine(
            {center.x + direction.x * inner_radius, center.y + direction.y * inner_radius},
            {center.x + direction.x * outer_radius, center.y + direction.y * outer_radius}, color,
            thickness);
    }
}

}  // namespace

void drawIcon(ImDrawList* drawList, Icon icon, ImVec2 center, ImU32 color) {
    switch (icon) {
        case Icon::Sidebar: drawSidebarGlyph(drawList, center, color); break;
        case Icon::Eye: drawEye(drawList, center, true, color); break;
        case Icon::EyeClosed: drawEye(drawList, center, false, color); break;
        case Icon::Play: drawPlay(drawList, center, color); break;
        case Icon::Pause: drawPause(drawList, center, color); break;
        case Icon::Moon: drawMoon(drawList, center, color); break;
        case Icon::Sun: drawSun(drawList, center, color); break;
    }
}

}  // namespace gc::ui
