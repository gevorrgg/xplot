#pragma once

/// @file Graph.hpp
/// @brief One user-entered function or parametric curve together with its
/// display settings.

#include "math/Expression.hpp"
#include "math/ExpressionPool.hpp"
#include "plot/geometry/Vec2.hpp"

#include <SFML/Graphics/Color.hpp>

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace gc::plot {

/// Stable identifier of a graph; unlike its index it survives removals.
using GraphId = std::uint32_t;

/// The range of t over which a parametric curve is drawn.
struct TRange {
    double min = 0.0;                ///< where t starts
    double max = 6.283185307179586;  ///< where t ends; 2π: a full turn
    /// Exactly the same bounds.
    bool operator==(const TRange&) const = default;
};

/// What a user typed, compiled and ready to plot: a function `y = f(x)`, a
/// parametric curve `(f(t), g(t))`, t ∈ range(), or an implicit curve — an
/// equation in x and y such as `x^2 + y^2 = 1`.
///
/// Changing the source text recompiles it immediately; the result is
/// available through is_plottable(), error() and pretty_text(). Letters other
/// than the variable are parameters, whose values come from outside
/// (set_parameters()).
class Graph {
public:
    /// What the source text describes.
    enum class Kind {
        Function,    ///< y = f(x)
        Parametric,  ///< (x, y) = (f(t), g(t))
        Implicit,    ///< F(x, y) = G(x, y), compiled as F − G = 0
    };

    /// Compiles @p source at once, as set_source() does.
    Graph(GraphId id, std::string source, sf::Color color);

    /// The identifier GraphList gave the graph; it never changes.
    [[nodiscard]] GraphId id() const { return m_id; }

    /// The text exactly as the user typed it.
    [[nodiscard]] const std::string& source() const { return m_source; }

    /// Replaces the source text and recompiles the expression.
    void set_source(std::string source);

    /// A function, a parametric or an implicit curve, as the source reads.
    [[nodiscard]] Kind kind() const { return m_kind; }
    [[nodiscard]] bool is_parametric() const {
        return m_kind == Kind::Parametric;
    }  ///< kind() is Kind::Parametric
    [[nodiscard]] bool is_function() const {
        return m_kind == Kind::Function;
    }  ///< kind() is Kind::Function

    /// The formula typeset with math glyphs, e.g. `𝑥² − 1`.
    [[nodiscard]] const std::string& pretty_text() const { return m_pretty_text; }

    /// Why compilation failed; empty when it succeeded or the input is blank.
    [[nodiscard]] const std::string& error() const { return m_error; }

    /// Something about a formula that compiled but may not mean what the
    /// user meant, such as `2x3` read as 2·x₃; empty if there is nothing.
    [[nodiscard]] const std::string& notice() const { return m_notice; }

    /// True if the input is only whitespace.
    [[nodiscard]] bool is_blank() const;

    /// True if the graph compiled successfully and is visible.
    [[nodiscard]] bool is_plottable() const { return m_is_visible && !m_formulas.empty(); }

    /// Evaluates the function at @p x; NaN if it does not compile or is a
    /// parametric curve. Not thread-safe: from other threads use expression_pool().
    [[nodiscard]] double evaluate(double x) const;

    /// The point of a parametric curve at @p t; NaNs if it does not compile
    /// or is a function. Not thread-safe.
    [[nodiscard]] Vec2d evaluate_point(double t) const;

    /// Copies of the function — or of a parametric curve's x(t) (@p formula_index 0)
    /// and y(t) (index 1), or of an implicit curve's F(x, y) − G(x, y) — for
    /// evaluating on several threads at once; null if it does not compile.
    [[nodiscard]] const math::ExpressionPool* expression_pool(std::size_t formula_index = 0) const;

    /// Where t runs for a parametric curve.
    [[nodiscard]] TRange range() const { return m_range; }
    /// Changes where t runs; a different range counts as a new revision().
    void set_range(TRange range);

    /// The parameters the formula uses, in order of first appearance.
    [[nodiscard]] const std::vector<std::string>& parameters() const { return m_parameters; }

    /// Sets every parameter to the value @p find_parameter_value gives for its name.
    void set_parameters(const std::function<double(const std::string&)>& find_parameter_value);

    /// Changes whenever the curve changes — its formula, a parameter, the
    /// range of t — but not its color or visibility, so cached samples of it
    /// can be recognised as out of date.
    [[nodiscard]] std::uint64_t revision() const { return m_revision; }

    /// The color chosen for the curve; a dark canvas draws it lighter
    /// (CanvasTheme::adapt_curve_color()).
    [[nodiscard]] sf::Color color() const { return m_color; }
    /// Changes the color; nothing is recomputed.
    void set_color(sf::Color color) { m_color = color; }

    /// False if the user has hidden the curve.
    [[nodiscard]] bool is_visible() const { return m_is_visible; }
    /// Shows or hides the curve.
    void set_visible(bool visible) { m_is_visible = visible; }

private:
    /// One compiled expression: the function, or x(t) or y(t).
    struct CompiledFormula {
        math::Expression expression;
        std::unique_ptr<math::ExpressionPool> expression_pool;
    };

    void compile();

    GraphId m_id;
    std::string m_source;
    Kind m_kind = Kind::Function;
    std::string m_pretty_text;
    std::string m_error;
    std::string m_notice;
    std::vector<CompiledFormula> m_formulas;  ///< empty when it does not compile
    std::vector<std::string> m_parameters;
    TRange m_range;
    std::uint64_t m_revision = 0;
    sf::Color m_color;
    bool m_is_visible = true;
};

}  // namespace gc::plot
