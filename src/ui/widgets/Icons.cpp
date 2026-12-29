#include "ui/widgets/Icons.hpp"

#include "ui/widgets/Context.hpp"

#include <cmath>
#include <numbers>

namespace gc::ui {
namespace {

/// Line width of every icon, in logical points.
constexpr float kStroke = 1.25f;

void drawSidebarGlyph(ImDrawList* drawList, ImVec2 c, ImU32 color) {
    const float w = to_pixels(16.0f), h = to_pixels(13.0f), thickness = to_pixels(kStroke);
    const ImVec2 min{c.x - w / 2.0f, c.y - h / 2.0f};
    const ImVec2 max{c.x + w / 2.0f, c.y + h / 2.0f};
    drawList->AddRect(min, max, color, to_pixels(3.0f), ImDrawFlags_None, thickness);
    const float divider = min.x + w * 0.36f;
    drawList->AddLine({divider, min.y}, {divider, max.y}, color, thickness);
}

/// An almond outline with a small pupil when @p open; when closed, only the
/// lower lid.
void drawEye(ImDrawList* drawList, ImVec2 c, bool open, ImU32 color) {
    const float a = to_pixels(13.0f) / 2.0f;  // half the width
    const float h = to_pixels(13.0f) * 0.3f;  // half the height of the almond
    const float thickness = to_pixels(kStroke);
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

/// A solid triangle pointing right, its weight centred on @p c.
void drawPlay(ImDrawList* drawList, ImVec2 c, ImU32 color) {
    const float h = to_pixels(11.0f) / 2.0f;  // half the height
    const float w = h * 1.7f;          // nearly equilateral
    const float left = c.x - w / 3.0f;  // the centroid sits a third in from the flat side
    drawList->AddTriangleFilled({left, c.y - h}, {left + w, c.y}, {left, c.y + h}, color);
}

/// Two solid upright bars.
void drawPause(ImDrawList* drawList, ImVec2 c, ImU32 color) {
    const float h = to_pixels(11.0f) / 2.0f, bar = to_pixels(3.0f), gap = to_pixels(3.0f);
    drawList->AddRectFilled({c.x - gap / 2.0f - bar, c.y - h}, {c.x - gap / 2.0f, c.y + h}, color,
                            to_pixels(0.75f));
    drawList->AddRectFilled({c.x + gap / 2.0f, c.y - h}, {c.x + gap / 2.0f + bar, c.y + h}, color,
                            to_pixels(0.75f));
}

/// A crescent: a disc with an equal disc, shifted up and to the right, cut
/// out of it. Its outline is the outer arc of the first circle and the inner
/// arc of the second, which meet where the circles cross.
void drawMoon(ImDrawList* drawList, ImVec2 c, ImU32 color) {
    const float r = to_pixels(6.5f);
    const float shift = 0.95f * r;           // distance between the centres
    const float direction = -std::numbers::pi_v<float> / 4.0f;   // up and to the right (screen y points down)
    const float half = std::acos(shift / (2.0f * r));  // half the angle the cut-out spans on each circle
    const ImVec2 cut{c.x + shift * std::cos(direction), c.y + shift * std::sin(direction)};
    drawList->PathArcTo(c, r, direction + half, direction + 2.0f * std::numbers::pi_v<float> - half, 32);
    drawList->PathArcTo(cut, r, direction + std::numbers::pi_v<float> + half, direction + std::numbers::pi_v<float> - half, 24);
    drawList->PathStroke(color, ImDrawFlags_Closed, to_pixels(kStroke));
}

/// A small disc and eight short rays around it.
void drawSun(ImDrawList* drawList, ImVec2 c, ImU32 color) {
    const float thickness = to_pixels(kStroke);
    drawList->AddCircle(c, to_pixels(3.5f), color, 24, thickness);
    const float inner = to_pixels(5.8f), outer = to_pixels(7.8f);
    for (int i = 0; i < 8; ++i) {
        const float angle = static_cast<float>(i) * std::numbers::pi_v<float> / 4.0f;
        const ImVec2 d{std::cos(angle), std::sin(angle)};
        drawList->AddLine({c.x + d.x * inner, c.y + d.y * inner}, {c.x + d.x * outer, c.y + d.y * outer}, color,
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
