#pragma once

/// @file Graph.hpp
/// @brief One user-entered function or parametric curve together with its
/// display settings.

#include "math/Expression.hpp"
#include "math/ExpressionPool.hpp"
#include "plot/Vec2.hpp"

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
    double min = 0.0;
    double max = 6.283185307179586;  // 2π: a full turn
    bool operator==(const TRange&) const = default;
};

/// What a user typed, compiled and ready to plot: a function `y = f(x)`, a
/// parametric curve `(f(t), g(t))`, t ∈ range(), or an implicit curve — an
/// equation in x and y such as `x^2 + y^2 = 1`.
///
/// Changing the source text recompiles it immediately; the result is
/// available through isPlottable(), error() and prettyText(). Letters other
/// than the variable are parameters, whose values come from outside
/// (setParameters()).
class Graph {
public:
    enum class Kind {
        Function,    ///< y = f(x)
        Parametric,  ///< (x, y) = (f(t), g(t))
        Implicit,    ///< F(x, y) = G(x, y), compiled as F − G = 0
    };

    Graph(GraphId id, std::string source, sf::Color color);

    [[nodiscard]] GraphId id() const { return m_id; }

    /// The text exactly as the user typed it.
    [[nodiscard]] const std::string& source() const { return m_source; }

    /// Replaces the source text and recompiles the expression.
    void setSource(std::string source);

    /// A function or a parametric curve, as the source reads.
    [[nodiscard]] Kind kind() const { return m_kind; }
    [[nodiscard]] bool isParametric() const { return m_kind == Kind::Parametric; }
    [[nodiscard]] bool isFunction() const { return m_kind == Kind::Function; }

    /// The formula typeset with math glyphs, e.g. `𝑥² − 1`.
    [[nodiscard]] const std::string& prettyText() const { return m_prettyText; }

    /// Why compilation failed; empty when it succeeded or the input is blank.
    [[nodiscard]] const std::string& error() const { return m_error; }

    /// True if the input is only whitespace.
    [[nodiscard]] bool isBlank() const;

    /// True if the graph compiled successfully and is visible.
    [[nodiscard]] bool isPlottable() const { return m_visible && !m_parts.empty(); }

    /// Evaluates the function at @p x; NaN if it does not compile or is a
    /// parametric curve. Not thread-safe: from other threads use evaluators().
    [[nodiscard]] double evaluate(double x) const;

    /// The point of a parametric curve at @p t; NaNs if it does not compile
    /// or is a function. Not thread-safe.
    [[nodiscard]] Vec2d evaluatePoint(double t) const;

    /// Copies of the function — or of a parametric curve's x(t) (@p part 0)
    /// and y(t) (part 1), or of an implicit curve's F(x, y) − G(x, y) — for
    /// evaluating on several threads at once; null if it does not compile.
    [[nodiscard]] const math::ExpressionPool* evaluators(std::size_t part = 0) const;

    /// Where t runs for a parametric curve.
    [[nodiscard]] TRange range() const { return m_range; }
    void setRange(TRange range);

    /// The parameters the formula uses, in order of first appearance.
    [[nodiscard]] const std::vector<std::string>& parameters() const { return m_parameters; }

    /// Sets every parameter to the value @p valueOf gives for its name.
    void setParameters(const std::function<double(const std::string&)>& valueOf);

    /// Changes whenever the curve changes — its formula, a parameter, the
    /// range of t — but not its color or visibility, so cached samples of it
    /// can be recognised as out of date.
    [[nodiscard]] std::uint64_t revision() const { return m_revision; }

    [[nodiscard]] sf::Color color() const { return m_color; }
    void setColor(sf::Color color) { m_color = color; }

    [[nodiscard]] bool isVisible() const { return m_visible; }
    void setVisible(bool visible) { m_visible = visible; }

private:
    /// One compiled expression: the function, or x(t) or y(t).
    struct Part {
        math::Expression expression;
        std::unique_ptr<math::ExpressionPool> evaluators;
    };

    void compile();

    GraphId m_id;
    std::string m_source;
    Kind m_kind = Kind::Function;
    std::string m_prettyText;
    std::string m_error;
    std::vector<Part> m_parts;  ///< empty when it does not compile
    std::vector<std::string> m_parameters;
    TRange m_range;
    std::uint64_t m_revision = 0;
    sf::Color m_color;
    bool m_visible = true;
};

}  // namespace gc::plot
