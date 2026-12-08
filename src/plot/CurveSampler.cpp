#include "plot/CurveSampler.hpp"

#include <algorithm>
#include <cmath>

namespace gc::plot {
namespace {

/// Screen Y is clamped to this many canvas heights above/below the canvas:
/// far enough to keep slopes right, close enough for float precision.
constexpr double kOverscan = 4.0;

enum class Side { Above, Inside, Below };

Side sideOf(double screenY, const sf::FloatRect& canvas) {
    if (screenY < canvas.position.y) return Side::Above;
    if (screenY > canvas.position.y + canvas.size.y) return Side::Below;
    return Side::Inside;
}

/// A jump straight from above the canvas to below it (or back) between two
/// neighbouring pixels is treated as an asymptote, not a steep line.
bool crossesAsymptote(Side previous, Side current) {
    return (previous == Side::Above && current == Side::Below) ||
           (previous == Side::Below && current == Side::Above);
}

}  // namespace

std::vector<ScreenPolyline> sampleCurve(const Graph& graph, const Viewport& viewport) {
    const sf::FloatRect& canvas = viewport.canvas();
    const double minY = canvas.position.y - kOverscan * canvas.size.y;
    const double maxY = canvas.position.y + (1.0 + kOverscan) * canvas.size.y;

    std::vector<ScreenPolyline> pieces;
    ScreenPolyline current;
    Side previousSide = Side::Inside;

    const auto finishPiece = [&] {
        if (current.size() >= 2) pieces.push_back(std::move(current));
        current.clear();
    };

    const double firstX = std::floor(canvas.position.x) - 1.0;
    const double lastX = std::ceil(canvas.position.x + canvas.size.x) + 1.0;

    for (double screenX = firstX; screenX <= lastX; screenX += 1.0) {
        const double y = graph.evaluate(viewport.toWorldX(screenX));
        if (!std::isfinite(y)) {
            finishPiece();
            continue;
        }

        const double screenY = viewport.toScreenY(y);
        const Side side = sideOf(screenY, canvas);
        if (!current.empty() && crossesAsymptote(previousSide, side)) finishPiece();
        previousSide = side;

        current.emplace_back(static_cast<float>(screenX),
                             static_cast<float>(std::clamp(screenY, minY, maxY)));
    }
    finishPiece();

    return pieces;
}

}  // namespace gc::plot
