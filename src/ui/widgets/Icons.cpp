#include "ui/widgets/Icons.hpp"

#include "ui/widgets/Context.hpp"

#include <cmath>
#include <numbers>

namespace gc::ui {
namespace {

/// Line width of every icon, in logical points.
constexpr float stroke = 1.25f;

void draw_sidebar_glyph(ImDrawList* draw_list, ImVec2 center, ImU32 color);
void draw_eye(ImDrawList* draw_list, ImVec2 center, bool is_open, ImU32 color);
void draw_play(ImDrawList* draw_list, ImVec2 center, ImU32 color);
void draw_pause(ImDrawList* draw_list, ImVec2 center, ImU32 color);
void draw_moon(ImDrawList* draw_list, ImVec2 center, ImU32 color);
void draw_sun(ImDrawList* draw_list, ImVec2 center, ImU32 color);

}  // namespace

void draw_icon(ImDrawList* draw_list, Icon icon, ImVec2 center, ImU32 color) {
    switch (icon) {
        case Icon::Sidebar:
            draw_sidebar_glyph(draw_list, center, color);
            break;
        case Icon::Eye:
            draw_eye(draw_list, center, true, color);
            break;
        case Icon::EyeClosed:
            draw_eye(draw_list, center, false, color);
            break;
        case Icon::Play:
            draw_play(draw_list, center, color);
            break;
        case Icon::Pause:
            draw_pause(draw_list, center, color);
            break;
        case Icon::Moon:
            draw_moon(draw_list, center, color);
            break;
        case Icon::Sun:
            draw_sun(draw_list, center, color);
            break;
    }
}

namespace {

void draw_sidebar_glyph(ImDrawList* draw_list, ImVec2 center, ImU32 color) {
    const float width = to_pixels(16.0f), height = to_pixels(13.0f), thickness = to_pixels(stroke);
    const ImVec2 min{center.x - width / 2.0f, center.y - height / 2.0f};
    const ImVec2 max{center.x + width / 2.0f, center.y + height / 2.0f};
    draw_list->AddRect(min, max, color, to_pixels(3.0f), ImDrawFlags_None, thickness);
    const float divider = min.x + width * 0.36f;
    draw_list->AddLine({divider, min.y}, {divider, max.y}, color, thickness);
}

/// An almond outline with a small pupil when @p is_open; when closed, only the
/// lower lid.
void draw_eye(ImDrawList* draw_list, ImVec2 center, bool is_open, ImU32 color) {
    const float half_width = to_pixels(13.0f) / 2.0f;   // half the width
    const float half_height = to_pixels(13.0f) * 0.3f;  // half the height of the almond
    const float thickness = to_pixels(stroke);
    // A quadratic Bézier peaks at half its control point's offset.
    if (is_open) {
        draw_list->PathLineTo({center.x - half_width, center.y});
        draw_list->PathBezierQuadraticCurveTo({center.x, center.y - 2.0f * half_height},
                                              {center.x + half_width, center.y});
        draw_list->PathBezierQuadraticCurveTo({center.x, center.y + 2.0f * half_height},
                                              {center.x - half_width, center.y});
        draw_list->PathStroke(color, ImDrawFlags_Closed, thickness);
        draw_list->AddCircleFilled(center, half_height * 0.5f, color);
    } else {
        draw_list->PathLineTo({center.x - half_width, center.y - 0.25f * half_height});
        draw_list->PathBezierQuadraticCurveTo(
            {center.x, center.y + 1.5f * half_height},
            {center.x + half_width, center.y - 0.25f * half_height});
        draw_list->PathStroke(color, ImDrawFlags_None, thickness);
    }
}

/// A solid triangle pointing right, its weight centred on @p center.
void draw_play(ImDrawList* draw_list, ImVec2 center, ImU32 color) {
    const float half_height = to_pixels(11.0f) / 2.0f;  // half the height
    const float width = half_height * 1.7f;             // nearly equilateral
    const float left = center.x - width / 3.0f;  // the centroid sits a third in from the flat side
    draw_list->AddTriangleFilled({left, center.y - half_height}, {left + width, center.y},
                                 {left, center.y + half_height}, color);
}

/// Two solid upright bars.
void draw_pause(ImDrawList* draw_list, ImVec2 center, ImU32 color) {
    const float half_height = to_pixels(11.0f) / 2.0f, bar_width = to_pixels(3.0f),
                gap = to_pixels(3.0f);
    draw_list->AddRectFilled({center.x - gap / 2.0f - bar_width, center.y - half_height},
                             {center.x - gap / 2.0f, center.y + half_height}, color,
                             to_pixels(0.75f));
    draw_list->AddRectFilled({center.x + gap / 2.0f, center.y - half_height},
                             {center.x + gap / 2.0f + bar_width, center.y + half_height}, color,
                             to_pixels(0.75f));
}

/// A crescent: a disc with an equal disc, shifted up and to the right, cut
/// out of it. Its outline is the outer arc of the first circle and the inner
/// arc of the second, which meet where the circles cross.
void draw_moon(ImDrawList* draw_list, ImVec2 center, ImU32 color) {
    const float radius = to_pixels(6.5f);
    const float cutout_distance = 0.95f * radius;                // distance between the centres
    const float direction = -std::numbers::pi_v<float> / 4.0f;   // up and to the right (screen y points down)
    const float half_cut_angle = std::acos(
        cutout_distance / (2.0f * radius));  // half the angle the cut-out spans on each circle
    const ImVec2 cutout_center{center.x + cutout_distance * std::cos(direction),
                               center.y + cutout_distance * std::sin(direction)};
    draw_list->PathArcTo(center, radius, direction + half_cut_angle,
                         direction + 2.0f * std::numbers::pi_v<float> - half_cut_angle, 32);
    draw_list->PathArcTo(cutout_center, radius,
                         direction + std::numbers::pi_v<float> + half_cut_angle,
                         direction + std::numbers::pi_v<float> - half_cut_angle, 24);
    draw_list->PathStroke(color, ImDrawFlags_Closed, to_pixels(stroke));
}

/// A small disc and eight short rays around it.
void draw_sun(ImDrawList* draw_list, ImVec2 center, ImU32 color) {
    const float thickness = to_pixels(stroke);
    draw_list->AddCircle(center, to_pixels(3.5f), color, 24, thickness);
    const float inner_radius = to_pixels(5.8f), outer_radius = to_pixels(7.8f);
    for (int i = 0; i < 8; ++i) {
        const float angle = static_cast<float>(i) * std::numbers::pi_v<float> / 4.0f;
        const ImVec2 direction{std::cos(angle), std::sin(angle)};
        draw_list->AddLine(
            {center.x + direction.x * inner_radius, center.y + direction.y * inner_radius},
            {center.x + direction.x * outer_radius, center.y + direction.y * outer_radius}, color,
            thickness);
    }
}

}  // namespace
}  // namespace gc::ui
