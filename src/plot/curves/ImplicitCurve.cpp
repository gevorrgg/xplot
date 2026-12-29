#include "plot/curves/ImplicitCurve.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

namespace gc::plot {
namespace {

/// False-position steps that place a crossing on its cell edge.
constexpr int refine_steps = 8;

/// A crossing is checked for a jump by this many more halvings of the
/// interval around it...
constexpr int jump_steps = 30;
/// ...after which F at its ends must differ by less than this fraction of
/// its change along the whole edge: so it is a root, not a jump of F
/// (`floor(x) = y`). A continuous F, even one as steep as cbrt, differs by
/// far less there.
constexpr double jump_fraction = 1e-2;

/// Points of a polyline closer than this (in pixels) to the previous one are
/// dropped. Where the curve passes near a cell corner the crossings on the two
/// edges there nearly coincide, and a tiny or backward step would turn into a
/// spike where the thick line is joined.
constexpr float min_step = 0.75f;

constexpr double not_a_number = std::numeric_limits<double>::quiet_NaN();

/// Grid over the canvas: corner (column, row) is at origin + cell_size·(column, row),
/// with column = 0 … columns and row = 0 … rows.
struct Lattice {
    Vec2d origin;  ///< screen position of corner (0, 0)
    double cell_size = implicit_cell_pixels;
    std::size_t columns = 0;
    std::size_t rows = 0;
    Vec2d origin_coordinates;  ///< basis coordinates of corner (0, 0)
    Vec2d step_x;              ///< change of basis coordinates per cell to the right
    Vec2d step_y;              ///< ... and per cell down

    explicit Lattice(const PlotTransform& transform) {
        const sf::FloatRect canvas = transform.viewport().canvas();
        // One cell beyond each edge, so curves reach the edges of the canvas.
        origin = Vec2d(canvas.position) - Vec2d{cell_size, cell_size};
        columns = static_cast<std::size_t>(std::ceil(canvas.size.x / cell_size)) + 2;
        rows = static_cast<std::size_t>(std::ceil(canvas.size.y / cell_size)) + 2;

        // Screen → coordinates is the inverse of p ↦ s₀ + M·p.
        const Mat2 matrix = transform.screen_matrix();
        const double determinant = matrix.determinant();
        const auto inverse = [&](Vec2d vector) {
            return Vec2d{(matrix.d * vector.x - matrix.b * vector.y) / determinant,
                         (matrix.a * vector.y - matrix.c * vector.x) / determinant};
        };
        origin_coordinates = inverse(origin - transform.to_screen_exact({0.0, 0.0}));
        step_x = inverse({cell_size, 0.0});
        step_y = inverse({0.0, cell_size});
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
        return origin_coordinates + lattice_point.x * step_x + lattice_point.y * step_y;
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
          m_point_of_edge(lattice.edge_count(), unknown) {}

    std::vector<ScreenPolyline> trace() {
        for (std::size_t row = 0; row < m_lattice.rows; ++row) {
            for (std::size_t column = 0; column < m_lattice.columns; ++column)
                march_cell(column, row);
        }
        return chain_into_polylines();
    }

private:
    static constexpr int unknown = -2;
    static constexpr int no_point = -1;

    double corner_value(std::size_t column, std::size_t row) const {
        return m_corner_values[m_lattice.corner_index(column, row)];
    }

    double evaluate(Vec2d lattice_point) const {
        const Vec2d point = m_lattice.to_coordinates(lattice_point);
        return m_expression(point.x, point.y);
    }

    /// True if the sign change between two corners whose values are
    /// @p value_at_start and @p value_at_end is across a pole (or where F is
    /// undefined), judging by @p value_at_root, F where the root search ended:
    /// at a root F is small; across a pole it is larger than at the ends.
    static bool is_pole(double value_at_root, double value_at_start, double value_at_end) {
        return !std::isfinite(value_at_root) ||
               std::abs(value_at_root) > std::max(std::abs(value_at_start), std::abs(value_at_end));
    }

    /// The crossing on the edge from corner @p start to corner @p end (in
    /// corner units) whose values have opposite signs: its point's index,
    /// or no_point if the sign changes across a pole or a jump.
    int find_crossing(std::size_t edge, Vec2d start, Vec2d end, double value_at_start,
                      double value_at_end) {
        int& crossing = m_point_of_edge[edge];
        if (crossing != unknown) return crossing;

        // False position, Illinois variant: when the same end stays twice,
        // its value is halved, so it converges fast and cannot stall.
        // (find_bracketed_root in CurveIntersections.cpp is the same method,
        // kept apart: it runs to full precision instead of a few steps per
        // edge, judges poles differently and computes the secant another
        // way, so a shared one would change the curves.)
        double low = 0.0, high = 1.0;
        double weight_at_low = value_at_start,
               weight_at_high = value_at_end;  // the values, as Illinois halves them
        double value_at_low = value_at_start, value_at_high = value_at_end;
        double position = 0.5, value_at_position = not_a_number;
        int last_stayed_side = 0;  // +1: low stayed last time, −1: high stayed
        for (int step = 0; step < refine_steps; ++step) {
            position = low + (high - low) * weight_at_low / (weight_at_low - weight_at_high);
            if (!(position > low && position < high)) position = 0.5 * (low + high);
            value_at_position = evaluate(start + position * (end - start));
            if (!std::isfinite(value_at_position) || value_at_position == 0.0) break;
            if ((value_at_position > 0.0) == (weight_at_low > 0.0)) {
                low = position;
                weight_at_low = value_at_low = value_at_position;
                if (last_stayed_side == -1) weight_at_high /= 2.0;
                last_stayed_side = -1;
            } else {
                high = position;
                weight_at_high = value_at_high = value_at_position;
                if (last_stayed_side == 1) weight_at_low /= 2.0;
                last_stayed_side = 1;
            }
        }

        if (is_pole(value_at_position, value_at_start, value_at_end)) return crossing = no_point;
        if (value_at_position != 0.0 && is_jump(start, end, low, high, value_at_low, value_at_high,
                                                std::abs(value_at_end - value_at_start))) {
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
    bool is_jump(Vec2d start, Vec2d end, double low, double high, double value_at_low,
                 double value_at_high, double total_change) const {
        for (int step = 0; step < jump_steps; ++step) {
            const double middle = low + (high - low) / 2.0;
            if (middle <= low || middle >= high) break;  // adjacent doubles
            const double value_at_middle = evaluate(start + middle * (end - start));
            if (!std::isfinite(value_at_middle)) return true;  // undefined inside: no root to draw
            if (value_at_middle == 0.0) return false;
            if ((value_at_middle > 0.0) == (value_at_low > 0.0)) {
                low = middle;
                value_at_low = value_at_middle;
            } else {
                high = middle;
                value_at_high = value_at_middle;
            }
        }
        return std::abs(value_at_high - value_at_low) > jump_fraction * total_change;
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
    static bool is_saddle(bool is_top_left_positive, bool is_top_right_positive,
                          bool is_bottom_right_positive, bool is_bottom_left_positive) {
        return is_top_left_positive == is_bottom_right_positive &&
               is_top_right_positive == is_bottom_left_positive;
    }

    void march_cell(std::size_t column, std::size_t row) {
        const double top_left_value = corner_value(column, row),
                     top_right_value = corner_value(column + 1, row),
                     bottom_right_value = corner_value(column + 1, row + 1),
                     bottom_left_value = corner_value(column, row + 1);
        if (!std::isfinite(top_left_value) || !std::isfinite(top_right_value) ||
            !std::isfinite(bottom_right_value) || !std::isfinite(bottom_left_value)) {
            return;
        }
        const bool is_top_left_positive = top_left_value > 0.0,
                   is_top_right_positive = top_right_value > 0.0,
                   is_bottom_right_positive = bottom_right_value > 0.0,
                   is_bottom_left_positive = bottom_left_value > 0.0;
        const bool all_same_sign = is_top_left_positive == is_top_right_positive &&
                                   is_top_right_positive == is_bottom_right_positive &&
                                   is_bottom_right_positive == is_bottom_left_positive;
        if (all_same_sign) return;

        const auto x = static_cast<double>(column), y = static_cast<double>(row);
        const Vec2d top_left{x, y}, top_right{x + 1.0, y}, bottom_right{x + 1.0, y + 1.0},
            bottom_left{x, y + 1.0};
        const int top = is_top_left_positive != is_top_right_positive
                            ? find_crossing(m_lattice.horizontal_edge_index(column, row), top_left,
                                            top_right, top_left_value, top_right_value)
                            : no_point;
        const int right =
            is_top_right_positive != is_bottom_right_positive
                ? find_crossing(m_lattice.vertical_edge_index(column + 1, row), top_right,
                                bottom_right, top_right_value, bottom_right_value)
                : no_point;
        const int bottom =
            is_bottom_left_positive != is_bottom_right_positive
                ? find_crossing(m_lattice.horizontal_edge_index(column, row + 1), bottom_left,
                                bottom_right, bottom_left_value, bottom_right_value)
                : no_point;
        const int left = is_top_left_positive != is_bottom_left_positive
                             ? find_crossing(m_lattice.vertical_edge_index(column, row), top_left,
                                             bottom_left, top_left_value, bottom_left_value)
                             : no_point;

        if (is_saddle(is_top_left_positive, is_top_right_positive, is_bottom_right_positive,
                      is_bottom_left_positive)) {
            // Four crossings. The sign of F at the centre says which pair of
            // opposite corners is joined through the middle. (Where F is
            // undefined there, the corners' mean decides.)
            const double value_at_centre = evaluate({x + 0.5, y + 0.5});
            const bool is_centre_positive =
                std::isfinite(value_at_centre)
                    ? value_at_centre > 0.0
                    : (top_left_value + top_right_value + bottom_right_value + bottom_left_value) /
                              4.0 >
                          0.0;
            if (is_centre_positive == is_top_left_positive) {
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
        const std::array<std::pair<bool, int>, 4> sides{
            {{is_top_left_positive != is_top_right_positive, top},
             {is_top_right_positive != is_bottom_right_positive, right},
             {is_bottom_left_positive != is_bottom_right_positive, bottom},
             {is_top_left_positive != is_bottom_left_positive, left}}};
        for (const auto& [is_crossed, point] : sides) {
            if (is_crossed && linked_count < 2) linked_points[linked_count++] = point;
        }
        link_points(linked_points[0], linked_points[1]);
    }

    /// Follows the links into polylines: open ones from their ends first,
    /// then the closed loops that remain.
    std::vector<ScreenPolyline> chain_into_polylines() const {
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
                if (line.empty() || (point - line.back()).length() >= min_step)
                    line.push_back(point);
                int next = no_point;
                for (const int neighbour : m_links[point_index]) {
                    if (neighbour == no_point || neighbour == previous) continue;
                    if (!visited[static_cast<std::size_t>(neighbour)]) {
                        next = neighbour;
                    } else if (neighbour == static_cast<int>(start) && line.size() > 2) {
                        // The loop closes; a last point next to the first is replaced by it.
                        if ((line.back() - line.front()).length() < min_step) line.pop_back();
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
        m_point_of_edge;  ///< per edge: its crossing, no_point, or unknown until looked at
    std::vector<Vec2d> m_points;     ///< crossings on screen
    std::vector<std::array<int, 2>> m_links;  ///< per crossing: the (up to) two it is joined to
};

}  // namespace

std::vector<ScreenPolyline> trace_implicit(const math::ExpressionPool& expression_pool,
                                           const PlotTransform& transform,
                                           concurrency::ThreadPool* threads) {
    const Lattice lattice(transform);
    if (!std::isfinite(lattice.origin_coordinates.x) || !std::isfinite(lattice.step_x.x)) return {};

    // F at every corner, a row of corners per task.
    std::vector<double> corner_values(lattice.corner_count(), not_a_number);
    const auto evaluate_row = [&](std::size_t row) {
        const auto lease = expression_pool.acquire();
        for (std::size_t column = 0; column <= lattice.columns; ++column) {
            const Vec2d point =
                lattice.to_coordinates({static_cast<double>(column), static_cast<double>(row)});
            corner_values[lattice.corner_index(column, row)] = lease(point.x, point.y);
        }
    };
    if (threads != nullptr) {
        threads->parallel_for(lattice.rows + 1, evaluate_row);
    } else {
        for (std::size_t row = 0; row <= lattice.rows; ++row) evaluate_row(row);
    }

    const auto lease = expression_pool.acquire();
    return ImplicitTracer(lattice, corner_values, lease).trace();
}

}  // namespace gc::plot
