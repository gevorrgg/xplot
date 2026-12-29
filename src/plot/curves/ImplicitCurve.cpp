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

/// Grid over the canvas: corner (column, row) is at origin + cell_size·(column, row),
/// with column = 0 … columns and row = 0 … rows.
struct Lattice {
    Vec2d origin;  ///< screen position of corner (0, 0)
    double cell_size = kImplicitCellPixels;
    std::size_t columns = 0;
    std::size_t rows = 0;
    Vec2d origin_coordinates;  ///< basis coordinates of corner (0, 0)
    Vec2d stepX;         ///< change of basis coordinates per cell to the right
    Vec2d stepY;         ///< ... and per cell down

    explicit Lattice(const PlotTransform& transform) {
        const sf::FloatRect canvas = transform.viewport().canvas();
        // One cell beyond each edge, so curves reach the edges of the canvas.
        origin = Vec2d(canvas.position) - Vec2d{cell_size, cell_size};
        columns = static_cast<std::size_t>(std::ceil(canvas.size.x / cell_size)) + 2;
        rows = static_cast<std::size_t>(std::ceil(canvas.size.y / cell_size)) + 2;

        // Screen → coordinates is the inverse of p ↦ s₀ + M·p.
        const Mat2 matrix = transform.screenMatrix();
        const double determinant = matrix.determinant();
        const auto inverse = [&](Vec2d vector) {
            return Vec2d{(matrix.d * vector.x - matrix.b * vector.y) / determinant,
                         (matrix.a * vector.y - matrix.c * vector.x) / determinant};
        };
        origin_coordinates = inverse(origin - transform.toScreenExact({0.0, 0.0}));
        stepX = inverse({cell_size, 0.0});
        stepY = inverse({0.0, cell_size});
    }

    [[nodiscard]] std::size_t corner_count() const { return (columns + 1) * (rows + 1); }
    [[nodiscard]] std::size_t corner_index(std::size_t column, std::size_t row) const {
        return row * (columns + 1) + column;
    }

    /// A point given in corner units (column and row need not be whole).
    [[nodiscard]] Vec2d to_screen(Vec2d lattice_point) const {
        return origin + cell_size * lattice_point;
    }
    [[nodiscard]] Vec2d to_coordinates(Vec2d lattice_point) const {
        return origin_coordinates + lattice_point.x * stepX + lattice_point.y * stepY;
    }

    /// Edges are numbered horizontally first: (column, row)–(column+1, row),
    /// then vertically: (column, row)–(column, row+1).
    [[nodiscard]] std::size_t edge_count() const {
        return columns * (rows + 1) + (columns + 1) * rows;
    }
    [[nodiscard]] std::size_t horizontal_edge_index(std::size_t column, std::size_t row) const {
        return row * columns + column;
    }
    [[nodiscard]] std::size_t vertical_edge_index(std::size_t column, std::size_t row) const {
        return columns * (rows + 1) + row * (columns + 1) + column;
    }
};

/// Finds the crossings, joins them and chains the joins into polylines.
class ImplicitTracer {
public:
    ImplicitTracer(const Lattice& lattice, std::span<const double> corner_values,
                   const math::ExpressionPool::Lease& expression)
        : m_lattice(lattice),
          m_corner_values(corner_values),
          m_expression(expression),
          m_pointOfEdge(lattice.edge_count(), kUnknown) {}

    std::vector<ScreenPolyline> trace() {
        for (std::size_t row = 0; row < m_lattice.rows; ++row) {
            for (std::size_t column = 0; column < m_lattice.columns; ++column)
                marchCell(column, row);
        }
        return chainIntoPolylines();
    }

private:
    static constexpr int kUnknown = -2;
    static constexpr int no_point = -1;

    double cornerValue(std::size_t column, std::size_t row) const {
        return m_corner_values[m_lattice.corner_index(column, row)];
    }

    double evaluate(Vec2d lattice_point) const {
        const Vec2d point = m_lattice.to_coordinates(lattice_point);
        return m_expression(point.x, point.y);
    }

    /// True if the sign change between two corners whose values are
    /// @p valueAtStart and @p valueAtEnd is across a pole (or where F is
    /// undefined), judging by @p value_at_root, F where the root search ended:
    /// at a root F is small; across a pole it is larger than at the ends.
    static bool isPole(double value_at_root, double valueAtStart, double valueAtEnd) {
        return !std::isfinite(value_at_root) ||
               std::abs(value_at_root) > std::max(std::abs(valueAtStart), std::abs(valueAtEnd));
    }

    /// The crossing on the edge from corner @p start to corner @p end (in
    /// corner units) whose values have opposite signs: its point's index,
    /// or no_point if the sign changes across a pole or a jump.
    int findCrossing(std::size_t edge, Vec2d start, Vec2d end, double valueAtStart, double valueAtEnd) {
        int& crossing = m_pointOfEdge[edge];
        if (crossing != kUnknown) return crossing;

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
        int last_stayed_side = 0;  // +1: low stayed last time, −1: high stayed
        for (int step = 0; step < kRefineSteps; ++step) {
            position = low + (high - low) * weightAtLow / (weightAtLow - weightAtHigh);
            if (!(position > low && position < high)) position = 0.5 * (low + high);
            valueAtPosition = evaluate(start + position * (end - start));
            if (!std::isfinite(valueAtPosition) || valueAtPosition == 0.0) break;
            if ((valueAtPosition > 0.0) == (weightAtLow > 0.0)) {
                low = position;
                weightAtLow = valueAtLow = valueAtPosition;
                if (last_stayed_side == -1) weightAtHigh /= 2.0;
                last_stayed_side = -1;
            } else {
                high = position;
                weightAtHigh = valueAtHigh = valueAtPosition;
                if (last_stayed_side == 1) weightAtLow /= 2.0;
                last_stayed_side = 1;
            }
        }

        if (isPole(valueAtPosition, valueAtStart, valueAtEnd)) return crossing = no_point;
        if (valueAtPosition != 0.0 &&
            isJump(start, end, low, high, valueAtLow, valueAtHigh, std::abs(valueAtEnd - valueAtStart))) {
            return crossing = no_point;
        }
        crossing = static_cast<int>(m_points.size());
        m_points.push_back(m_lattice.to_screen(start + position * (end - start)));
        m_links.push_back({no_point, no_point});
        return crossing;
    }

    /// True if F jumps across zero inside [@p low, @p high] of the edge from
    /// @p start to @p end, instead of passing through it: halving the
    /// interval, the values at its ends stay apart. @p total_change is
    /// |F(end) − F(start)|.
    bool isJump(Vec2d start, Vec2d end, double low, double high, double valueAtLow,
                double valueAtHigh, double total_change) const {
        for (int step = 0; step < kJumpSteps; ++step) {
            const double middle = low + (high - low) / 2.0;
            if (middle <= low || middle >= high) break;  // adjacent doubles
            const double value_at_middle = evaluate(start + middle * (end - start));
            if (!std::isfinite(value_at_middle)) return true;  // undefined inside: no root to draw
            if (value_at_middle == 0.0) return false;
            if ((value_at_middle > 0.0) == (valueAtLow > 0.0)) {
                low = middle;
                valueAtLow = value_at_middle;
            } else {
                high = middle;
                valueAtHigh = value_at_middle;
            }
        }
        return std::abs(valueAtHigh - valueAtLow) > kJumpFraction * total_change;
    }

    /// Joins crossings @p first and @p second; nothing if either is no_point.
    void link_points(int first, int second) {
        if (first < 0 || second < 0) return;
        const auto attach = [](std::array<int, 2>& links, int other) {
            if (links[0] == no_point) {
                links[0] = other;
            } else if (links[1] == no_point) {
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

    void marchCell(std::size_t column, std::size_t row) {
        const double topLeftValue = cornerValue(column, row),
                     topRightValue = cornerValue(column + 1, row),
                     bottomRightValue = cornerValue(column + 1, row + 1),
                     bottomLeftValue = cornerValue(column, row + 1);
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

        const auto x = static_cast<double>(column), y = static_cast<double>(row);
        const Vec2d topLeft{x, y}, topRight{x + 1.0, y}, bottomRight{x + 1.0, y + 1.0}, bottomLeft{x, y + 1.0};
        const int top = isTopLeftPositive != isTopRightPositive
                            ? findCrossing(m_lattice.horizontal_edge_index(column, row), topLeft,
                                           topRight, topLeftValue, topRightValue)
                            : no_point;
        const int right = isTopRightPositive != isBottomRightPositive
                              ? findCrossing(m_lattice.vertical_edge_index(column + 1, row),
                                             topRight, bottomRight, topRightValue, bottomRightValue)
                              : no_point;
        const int bottom =
            isBottomLeftPositive != isBottomRightPositive
                ? findCrossing(m_lattice.horizontal_edge_index(column, row + 1), bottomLeft,
                               bottomRight, bottomLeftValue, bottomRightValue)
                : no_point;
        const int left = isTopLeftPositive != isBottomLeftPositive
                             ? findCrossing(m_lattice.vertical_edge_index(column, row), topLeft,
                                            bottomLeft, topLeftValue, bottomLeftValue)
                             : no_point;

        if (isSaddle(isTopLeftPositive, isTopRightPositive, isBottomRightPositive, isBottomLeftPositive)) {
            // Four crossings. The sign of F at the centre says which pair of
            // opposite corners is joined through the middle. (Where F is
            // undefined there, the corners' mean decides.)
            const double value_at_centre = evaluate({x + 0.5, y + 0.5});
            const bool isCentrePositive =
                std::isfinite(value_at_centre)
                    ? value_at_centre > 0.0
                    : (topLeftValue + topRightValue + bottomRightValue + bottomLeftValue) / 4.0 >
                          0.0;
            if (isCentrePositive == isTopLeftPositive) {
                link_points(top, right);    // around the top right corner
                link_points(bottom, left);  // around the bottom left corner
            } else {
                link_points(left, top);      // around the top left corner
                link_points(right, bottom);  // around the bottom right corner
            }
            return;
        }

        // Exactly two edges change sign.
        std::array<int, 2> linked_points{no_point, no_point};
        std::size_t linked_count = 0;
        const std::array<std::pair<bool, int>, 4> sides{{{isTopLeftPositive != isTopRightPositive, top},
                                                         {isTopRightPositive != isBottomRightPositive, right},
                                                         {isBottomLeftPositive != isBottomRightPositive, bottom},
                                                         {isTopLeftPositive != isBottomLeftPositive, left}}};
        for (const auto& [is_crossed, point] : sides) {
            if (is_crossed && linked_count < 2) linked_points[linked_count++] = point;
        }
        link_points(linked_points[0], linked_points[1]);
    }

    /// Follows the links into polylines: open ones from their ends first,
    /// then the closed loops that remain.
    std::vector<ScreenPolyline> chainIntoPolylines() const {
        std::vector<ScreenPolyline> lines;
        std::vector<bool> visited(m_points.size(), false);
        const auto count_links = [&](std::size_t point_index) {
            return static_cast<int>(m_links[point_index][0] != no_point) +
                   static_cast<int>(m_links[point_index][1] != no_point);
        };
        const auto follow_chain = [&](std::size_t start) {
            ScreenPolyline line;
            int previous = no_point;
            auto current = static_cast<int>(start);
            while (current != no_point) {
                const auto point_index = static_cast<std::size_t>(current);
                visited[point_index] = true;
                const sf::Vector2f point(static_cast<float>(m_points[point_index].x),
                                         static_cast<float>(m_points[point_index].y));
                if (line.empty() || (point - line.back()).length() >= kMinStep)
                    line.push_back(point);
                int next = no_point;
                for (const int neighbour : m_links[point_index]) {
                    if (neighbour == no_point || neighbour == previous) continue;
                    if (!visited[static_cast<std::size_t>(neighbour)]) {
                        next = neighbour;
                    } else if (neighbour == static_cast<int>(start) && line.size() > 2) {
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

        for (std::size_t point_index = 0; point_index < m_points.size(); ++point_index) {
            if (!visited[point_index] && count_links(point_index) == 1) follow_chain(point_index);
        }
        for (std::size_t point_index = 0; point_index < m_points.size(); ++point_index) {
            if (!visited[point_index] && count_links(point_index) == 2) follow_chain(point_index);
        }
        return lines;
    }

    const Lattice& m_lattice;
    std::span<const double> m_corner_values;
    const math::ExpressionPool::Lease& m_expression;
    std::vector<int>
        m_pointOfEdge;  ///< per edge: its crossing, no_point, or kUnknown until looked at
    std::vector<Vec2d> m_points;     ///< crossings on screen
    std::vector<std::array<int, 2>> m_links;  ///< per crossing: the (up to) two it is joined to
};

}  // namespace

std::vector<ScreenPolyline> traceImplicit(const math::ExpressionPool& expression_pool,
                                          const PlotTransform& transform,
                                          concurrency::ThreadPool* threads) {
    const Lattice lattice(transform);
    if (!std::isfinite(lattice.origin_coordinates.x) || !std::isfinite(lattice.stepX.x)) return {};

    // F at every corner, a row of corners per task.
    std::vector<double> corner_values(lattice.corner_count(), kNaN);
    const auto evaluateRow = [&](std::size_t row) {
        const auto lease = expression_pool.acquire();
        for (std::size_t column = 0; column <= lattice.columns; ++column) {
            const Vec2d point =
                lattice.to_coordinates({static_cast<double>(column), static_cast<double>(row)});
            corner_values[lattice.corner_index(column, row)] = lease(point.x, point.y);
        }
    };
    if (threads != nullptr) {
        threads->parallelFor(lattice.rows + 1, evaluateRow);
    } else {
        for (std::size_t row = 0; row <= lattice.rows; ++row) evaluateRow(row);
    }

    const auto lease = expression_pool.acquire();
    return ImplicitTracer(lattice, corner_values, lease).trace();
}

}  // namespace gc::plot
