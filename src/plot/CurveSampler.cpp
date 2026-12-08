#include "plot/CurveSampler.hpp"

#include <algorithm>
#include <cmath>

namespace gc::plot {
namespace {

/// Values of f are clamped to this many visible v-ranges beyond the visible
/// range: far enough to keep slopes right, close enough for float precision.
constexpr double kOverscan = 4.0;

/// Upper bound on samples per curve. Reached only for very flat bases,
/// whose visible u-range is long compared to the pixels along î.
constexpr double kMaxSamples = 20000.0;

enum class Side { Above, Inside, Below };

/// Where v lies relative to the visible v-range. With the standard basis
/// this is exactly "above / on / below the canvas".
Side sideOf(double v, const CoordinateRange& range) {
    if (v > range.vMax) return Side::Above;
    if (v < range.vMin) return Side::Below;
    return Side::Inside;
}

/// A jump straight from above the visible range to below it (or back)
/// between neighbouring samples is treated as an asymptote, not as a
/// steep line.
bool crossesAsymptote(Side previous, Side current) {
    return (previous == Side::Above && current == Side::Below) ||
           (previous == Side::Below && current == Side::Above);
}

}  // namespace

SampleGrid sampleGrid(const PlotTransform& transform) {
    const CoordinateRange range = transform.visibleRange();
    double step = 1.0 / transform.pixelsPerUnitU();
    const double first = range.uMin - step;
    const double span = range.uMax - range.uMin + 2.0 * step;
    step = std::max(step, span / kMaxSamples);
    return {first, step, static_cast<std::size_t>(std::ceil(span / step)) + 1};
}

std::vector<ScreenPolyline> buildPolylines(const SampleGrid& grid, std::span<const double> values,
                                           const PlotTransform& transform) {
    const CoordinateRange range = transform.visibleRange();
    const double vSpan = range.vMax - range.vMin;
    const double vLow = range.vMin - kOverscan * vSpan;
    const double vHigh = range.vMax + kOverscan * vSpan;

    std::vector<ScreenPolyline> pieces;
    ScreenPolyline current;
    Side previousSide = Side::Inside;

    const auto finishPiece = [&] {
        if (current.size() >= 2) pieces.push_back(std::move(current));
        current.clear();
    };

    for (std::size_t n = 0; n < values.size(); ++n) {
        const double v = values[n];
        if (!std::isfinite(v)) {
            finishPiece();
            continue;
        }

        const Side side = sideOf(v, range);
        if (!current.empty() && crossesAsymptote(previousSide, side)) finishPiece();
        previousSide = side;

        // Clamping v (not the screen position) keeps the point on its own
        // grid line u = const, so the direction of the curve stays right.
        current.push_back(transform.toScreen({grid.u(n), std::clamp(v, vLow, vHigh)}));
    }
    finishPiece();

    return pieces;
}

std::vector<ScreenPolyline> sampleCurve(const Graph& graph, const PlotTransform& transform) {
    const SampleGrid grid = sampleGrid(transform);
    std::vector<double> values(grid.count);
    for (std::size_t n = 0; n < grid.count; ++n) values[n] = graph.evaluate(grid.u(n));
    return buildPolylines(grid, values, transform);
}

}  // namespace gc::plot
