#pragma once

/// @file Graph.hpp
/// @brief One user-entered function together with its display settings.

#include "math/Expression.hpp"

#include <SFML/Graphics/Color.hpp>

#include <cstdint>
#include <optional>
#include <string>

namespace gc::plot {

/// Stable identifier of a graph; unlike its index it survives removals.
using GraphId = std::uint32_t;

/// A function typed by the user, compiled and ready to plot.
///
/// Changing the source text recompiles the expression immediately; the
/// result is available through isPlottable(), error() and prettyText().
class Graph {
public:
    Graph(GraphId id, std::string source, sf::Color color);

    [[nodiscard]] GraphId id() const { return m_id; }

    /// The text exactly as the user typed it.
    [[nodiscard]] const std::string& source() const { return m_source; }

    /// Replaces the source text and recompiles the expression.
    void setSource(std::string source);

    /// The formula typeset with math glyphs, e.g. `𝑥² − 1`.
    [[nodiscard]] const std::string& prettyText() const { return m_prettyText; }

    /// Why compilation failed; empty when it succeeded or the input is blank.
    [[nodiscard]] const std::string& error() const { return m_error; }

    /// True if the input is only whitespace.
    [[nodiscard]] bool isBlank() const;

    /// True if the graph compiled successfully and is visible.
    [[nodiscard]] bool isPlottable() const { return m_visible && m_expression.has_value(); }

    /// Evaluates the function at @p x; NaN if it does not compile.
    [[nodiscard]] double evaluate(double x) const;

    [[nodiscard]] sf::Color color() const { return m_color; }
    void setColor(sf::Color color) { m_color = color; }

    [[nodiscard]] bool isVisible() const { return m_visible; }
    void setVisible(bool visible) { m_visible = visible; }

private:
    void compile();

    GraphId m_id;
    std::string m_source;
    std::string m_prettyText;
    std::string m_error;
    std::optional<math::Expression> m_expression;
    sf::Color m_color;
    bool m_visible = true;
};

}  // namespace gc::plot
