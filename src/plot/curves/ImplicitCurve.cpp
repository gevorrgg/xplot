#include "plot/curves/ImplicitCurve.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

namespace gc::plot {
namespace {

/// False-position steps that place a crossing on its cell edge.
constexpr int kRefineSteps = 8;

/// A crossing is checked for a jump by this many more halvings of the
/// interval around it...
constexpr int kJumpSteps = 30;
/// ...after which F at its ends must differ by less than this fraction of
/// its change along the whole edge: so it is a root, not a jump of F
/// (`floor(x) = y`). A continuous F, even one as steep as cbrt, differs by
/// far less there.
constexpr double kJumpFraction = 1e-2;

/// Points of a polyline closer than this (in pixels) to the previous one are
/// dropped. Where the curve passes near a cell corner the crossings on the two
/// edges there nearly coincide, and a tiny or backward step would turn into a
/// spike where the thick line is joined.
constexpr float kMinStep = 0.75f;

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

/// The grid of cell corners over the canvas: corner (i, j) is at screen
/// position origin + cell·(i, j), i = 0 … nx, j = 0 … ny.
struct Lattice {
    Vec2d origin;  ///< screen position of corner (0, 0)
    double cell = kImplicitCellPixels;
    std::size_t nx = 0;
    std::size_t ny = 0;
    Vec2d coordinates0;  ///< basis coordinates of corner (0, 0)
    Vec2d stepX;         ///< change of basis coordinates per cell to the right
    Vec2d stepY;         ///< ... and per cell down

    explicit Lattice(const PlotTransform& transform) {
        const sf::FloatRect canvas = transform.viewport().canvas();
        // One cell beyond each edge, so curves reach the edges of the canvas.
        origin = Vec2d(canvas.position) - Vec2d{cell, cell};
        nx = static_cast<std::size_t>(std::ceil(canvas.size.x / cell)) + 2;
        ny = static_cast<std::size_t>(std::ceil(canvas.size.y / cell)) + 2;

        // Screen → coordinates is the inverse of p ↦ s₀ + M·p.
        const Mat2 m = transform.screenMatrix();
        const double det = m.determinant();
        const auto inverse = [&](Vec2d v) { return Vec2d{(m.d * v.x - m.b * v.y) / det, (m.a * v.y - m.c * v.x) / det}; };
        coordinates0 = inverse(origin - transform.toScreenExact({0.0, 0.0}));
        stepX = inverse({cell, 0.0});
        stepY = inverse({0.0, cell});
    }

    [[nodiscard]] std::size_t corners() const { return (nx + 1) * (ny + 1); }
    [[nodiscard]] std::size_t corner(std::size_t i, std::size_t j) const { return j * (nx + 1) + i; }

    /// A point given in corner units (i and j need not be whole).
    [[nodiscard]] Vec2d screen(Vec2d ij) const { return origin + cell * ij; }
    [[nodiscard]] Vec2d coordinates(Vec2d ij) const { return coordinates0 + ij.x * stepX + ij.y * stepY; }

    /// Edges are numbered horizontal ones first: (i, j)–(i+1, j), then the
    /// vertical ones: (i, j)–(i, j+1).
    [[nodiscard]] std::size_t edges() const { return nx * (ny + 1) + (nx + 1) * ny; }
    [[nodiscard]] std::size_t horizontalEdge(std::size_t i, std::size_t j) const { return j * nx + i; }
    [[nodiscard]] std::size_t verticalEdge(std::size_t i, std::size_t j) const {
        return nx * (ny + 1) + j * (nx + 1) + i;
    }
};

/// Finds the crossings, joins them and chains the joins into polylines.
class Tracer {
public:
    Tracer(const Lattice& lattice, std::span<const double> values, const math::ExpressionPool::Lease& f)
        : m_lattice(lattice), m_values(values), m_f(f), m_pointOfEdge(lattice.edges(), kUnknown) {}

    std::vector<ScreenPolyline> run() {
        for (std::size_t j = 0; j < m_lattice.ny; ++j) {
            for (std::size_t i = 0; i < m_lattice.nx; ++i) marchCell(i, j);
        }
        return chainIntoPolylines();
    }

private:
    static constexpr int kUnknown = -2;
    static constexpr int kNone = -1;

    double cornerValue(std::size_t i, std::size_t j) const { return m_values[m_lattice.corner(i, j)]; }

    double evaluate(Vec2d ij) const {
        const Vec2d point = m_lattice.coordinates(ij);
        return m_f(point.x, point.y);
    }

    /// True if the sign change between two corners whose values are
    /// @p valueAtStart and @p valueAtEnd is across a pole (or where F is
    /// undefined), judging by @p valueFound, F where the root search ended:
    /// at a root F is small; across a pole it is larger than at the ends.
    static bool isPole(double valueFound, double valueAtStart, double valueAtEnd) {
        return !std::isfinite(valueFound) || std::abs(valueFound) > std::max(std::abs(valueAtStart), std::abs(valueAtEnd));
    }

    /// The crossing on the edge from corner @p start to corner @p end (in
    /// corner units) whose values have opposite signs: its point's index,
    /// or kNone if the sign changes across a pole or a jump.
    int findCrossing(std::size_t edge, Vec2d start, Vec2d end, double valueAtStart, double valueAtEnd) {
        int& known = m_pointOfEdge[edge];
        if (known != kUnknown) return known;

        // False position, Illinois variant: when the same end stays twice,
        // its value is halved, so it converges fast and cannot stall.
        // (findBracketedRoot in CurveIntersections.cpp is the same method,
        // kept apart: it runs to full precision instead of a few steps per
        // edge, judges poles differently and computes the secant another
        // way, so a shared one would change the curves.)
        double low = 0.0, high = 1.0;
        double weightAtLow = valueAtStart, weightAtHigh = valueAtEnd;  // the values, as Illinois halves them
        double valueAtLow = valueAtStart, valueAtHigh = valueAtEnd;
        double position = 0.5, valueAtPosition = kNaN;
        int stayed = 0;  // +1: low stayed last time, −1: high stayed
        for (int step = 0; step < kRefineSteps; ++step) {
            position = low + (high - low) * weightAtLow / (weightAtLow - weightAtHigh);
            if (!(position > low && position < high)) position = 0.5 * (low + high);
            valueAtPosition = evaluate(start + position * (end - start));
            if (!std::isfinite(valueAtPosition) || valueAtPosition == 0.0) break;
            if ((valueAtPosition > 0.0) == (weightAtLow > 0.0)) {
                low = position;
                weightAtLow = valueAtLow = valueAtPosition;
                if (stayed == -1) weightAtHigh /= 2.0;
                stayed = -1;
            } else {
                high = position;
                weightAtHigh = valueAtHigh = valueAtPosition;
                if (stayed == 1) weightAtLow /= 2.0;
                stayed = 1;
            }
        }

        if (isPole(valueAtPosition, valueAtStart, valueAtEnd)) return known = kNone;
        if (valueAtPosition != 0.0 &&
            isJump(start, end, low, high, valueAtLow, valueAtHigh, std::abs(valueAtEnd - valueAtStart))) {
            return known = kNone;
        }
        known = static_cast<int>(m_points.size());
        m_points.push_back(m_lattice.screen(start + position * (end - start)));
        m_links.push_back({kNone, kNone});
        return known;
    }

    /// True if F jumps across zero inside [@p low, @p high] of the edge from
    /// @p start to @p end, instead of passing through it: halving the
    /// interval, the values at its ends stay apart. @p change is
    /// |F(end) − F(start)|.
    bool isJump(Vec2d start, Vec2d end, double low, double high, double valueAtLow, double valueAtHigh,
                double change) const {
        for (int step = 0; step < kJumpSteps; ++step) {
            const double mid = low + (high - low) / 2.0;
            if (mid <= low || mid >= high) break;  // adjacent doubles
            const double value = evaluate(start + mid * (end - start));
            if (!std::isfinite(value)) return true;  // undefined inside: no root to draw
            if (value == 0.0) return false;
            if ((value > 0.0) == (valueAtLow > 0.0)) {
                low = mid;
                valueAtLow = value;
            } else {
                high = mid;
                valueAtHigh = value;
            }
        }
        return std::abs(valueAtHigh - valueAtLow) > kJumpFraction * change;
    }

    /// Joins crossings @p first and @p second; nothing if either is kNone.
    void link(int first, int second) {
        if (first < 0 || second < 0) return;
        const auto attach = [](std::array<int, 2>& links, int other) {
            if (links[0] == kNone) {
                links[0] = other;
            } else if (links[1] == kNone) {
                links[1] = other;
            }
        };
        attach(m_links[static_cast<std::size_t>(first)], second);
        attach(m_links[static_cast<std::size_t>(second)], first);
    }

    /// A cell whose opposite corners have the same sign and neighbouring
    /// ones different signs: the curve crosses all four edges.
    static bool isSaddle(bool isTopLeftPositive, bool isTopRightPositive, bool isBottomRightPositive,
                         bool isBottomLeftPositive) {
        return isTopLeftPositive == isBottomRightPositive && isTopRightPositive == isBottomLeftPositive;
    }

    void marchCell(std::size_t i, std::size_t j) {
        const double topLeftValue = cornerValue(i, j), topRightValue = cornerValue(i + 1, j),
                     bottomRightValue = cornerValue(i + 1, j + 1), bottomLeftValue = cornerValue(i, j + 1);
        if (!std::isfinite(topLeftValue) || !std::isfinite(topRightValue) || !std::isfinite(bottomRightValue) ||
            !std::isfinite(bottomLeftValue)) {
            return;
        }
        const bool isTopLeftPositive = topLeftValue > 0.0, isTopRightPositive = topRightValue > 0.0,
                   isBottomRightPositive = bottomRightValue > 0.0, isBottomLeftPositive = bottomLeftValue > 0.0;
        const bool allSameSign = isTopLeftPositive == isTopRightPositive &&
                                 isTopRightPositive == isBottomRightPositive &&
                                 isBottomRightPositive == isBottomLeftPositive;
        if (allSameSign) return;

        const auto x = static_cast<double>(i), y = static_cast<double>(j);
        const Vec2d topLeft{x, y}, topRight{x + 1.0, y}, bottomRight{x + 1.0, y + 1.0}, bottomLeft{x, y + 1.0};
        const int top = isTopLeftPositive != isTopRightPositive
                            ? findCrossing(m_lattice.horizontalEdge(i, j), topLeft, topRight, topLeftValue, topRightValue)
                            : kNone;
        const int right = isTopRightPositive != isBottomRightPositive
                              ? findCrossing(m_lattice.verticalEdge(i + 1, j), topRight, bottomRight, topRightValue,
                                             bottomRightValue)
                              : kNone;
        const int bottom = isBottomLeftPositive != isBottomRightPositive
                               ? findCrossing(m_lattice.horizontalEdge(i, j + 1), bottomLeft, bottomRight,
                                              bottomLeftValue, bottomRightValue)
                               : kNone;
        const int left = isTopLeftPositive != isBottomLeftPositive
                             ? findCrossing(m_lattice.verticalEdge(i, j), topLeft, bottomLeft, topLeftValue,
                                            bottomLeftValue)
                             : kNone;

        if (isSaddle(isTopLeftPositive, isTopRightPositive, isBottomRightPositive, isBottomLeftPositive)) {
            // Four crossings. The sign of F at the centre says which pair of
            // opposite corners is joined through the middle. (Where F is
            // undefined there, the corners' mean decides.)
            const double atCentre = evaluate({x + 0.5, y + 0.5});
            const bool isCentrePositive =
                std::isfinite(atCentre)
                    ? atCentre > 0.0
                    : (topLeftValue + topRightValue + bottomRightValue + bottomLeftValue) / 4.0 > 0.0;
            if (isCentrePositive == isTopLeftPositive) {
                link(top, right);    // around the top right corner
                link(bottom, left);  // around the bottom left corner
            } else {
                link(left, top);      // around the top left corner
                link(right, bottom);  // around the bottom right corner
            }
            return;
        }

        // Exactly two edges change sign.
        std::array<int, 2> ends{kNone, kNone};
        std::size_t found = 0;
        const std::array<std::pair<bool, int>, 4> sides{{{isTopLeftPositive != isTopRightPositive, top},
                                                         {isTopRightPositive != isBottomRightPositive, right},
                                                         {isBottomLeftPositive != isBottomRightPositive, bottom},
                                                         {isTopLeftPositive != isBottomLeftPositive, left}}};
        for (const auto& [crosses, point] : sides) {
            if (crosses && found < 2) ends[found++] = point;
        }
        link(ends[0], ends[1]);
    }

    /// Follows the links into polylines: open ones from their ends first,
    /// then the closed loops that remain.
    std::vector<ScreenPolyline> chainIntoPolylines() const {
        std::vector<ScreenPolyline> lines;
        std::vector<bool> visited(m_points.size(), false);
        const auto degree = [&](std::size_t p) {
            return static_cast<int>(m_links[p][0] != kNone) + static_cast<int>(m_links[p][1] != kNone);
        };
        const auto walk = [&](std::size_t start) {
            ScreenPolyline line;
            int previous = kNone;
            auto current = static_cast<int>(start);
            while (current != kNone) {
                const auto p = static_cast<std::size_t>(current);
                visited[p] = true;
                const sf::Vector2f point(static_cast<float>(m_points[p].x), static_cast<float>(m_points[p].y));
                if (line.empty() || (point - line.back()).length() >= kMinStep) line.push_back(point);
                int next = kNone;
                for (const int candidate : m_links[p]) {
                    if (candidate == kNone || candidate == previous) continue;
                    if (!visited[static_cast<std::size_t>(candidate)]) {
                        next = candidate;
                    } else if (candidate == static_cast<int>(start) && line.size() > 2) {
                        // The loop closes; a last point next to the first is replaced by it.
                        if ((line.back() - line.front()).length() < kMinStep) line.pop_back();
                        line.push_back(line.front());
                    }
                }
                previous = current;
                current = next;
            }
            if (line.size() >= 2) lines.push_back(std::move(line));
        };

        for (std::size_t p = 0; p < m_points.size(); ++p) {
            if (!visited[p] && degree(p) == 1) walk(p);
        }
        for (std::size_t p = 0; p < m_points.size(); ++p) {
            if (!visited[p] && degree(p) == 2) walk(p);
        }
        return lines;
    }

    const Lattice& m_lattice;
    std::span<const double> m_values;
    const math::ExpressionPool::Lease& m_f;
    std::vector<int> m_pointOfEdge;  ///< per edge: its crossing, kNone, or kUnknown until looked at
    std::vector<Vec2d> m_points;     ///< crossings on screen
    std::vector<std::array<int, 2>> m_links;  ///< per crossing: the (up to) two it is joined to
};

}  // namespace

std::vector<ScreenPolyline> traceImplicit(const math::ExpressionPool& f, const PlotTransform& transform,
                                          concurrency::ThreadPool* threads) {
    const Lattice lattice(transform);
    if (!std::isfinite(lattice.coordinates0.x) || !std::isfinite(lattice.stepX.x)) return {};

    // F at every corner, a row of corners per task.
    std::vector<double> values(lattice.corners(), kNaN);
    const auto evaluateRow = [&](std::size_t j) {
        const auto lease = f.acquire();
        for (std::size_t i = 0; i <= lattice.nx; ++i) {
            const Vec2d c = lattice.coordinates({static_cast<double>(i), static_cast<double>(j)});
            values[lattice.corner(i, j)] = lease(c.x, c.y);
        }
    };
    if (threads != nullptr) {
        threads->parallelFor(lattice.ny + 1, evaluateRow);
    } else {
        for (std::size_t j = 0; j <= lattice.ny; ++j) evaluateRow(j);
    }

    const auto lease = f.acquire();
    return Tracer(lattice, values, lease).run();
}

}  // namespace gc::plot
