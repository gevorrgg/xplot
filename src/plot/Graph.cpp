#include "plot/Graph.hpp"

#include "math/Formatter.hpp"

#include <algorithm>
#include <cctype>
#include <limits>

namespace gc::plot {

Graph::Graph(GraphId id, std::string source, sf::Color color)
    : m_id(id), m_source(std::move(source)), m_color(color) {
    compile();
}

void Graph::setSource(std::string source) {
    if (source == m_source) return;
    m_source = std::move(source);
    compile();
}

bool Graph::isBlank() const {
    return std::ranges::all_of(m_source, [](unsigned char c) { return std::isspace(c) != 0; });
}

double Graph::evaluate(double x) const {
    return m_expression ? (*m_expression)(x) : std::numeric_limits<double>::quiet_NaN();
}

void Graph::compile() {
    ++m_revision;
    m_expression.reset();
    m_evaluators.reset();
    m_error.clear();
    m_prettyText = math::toPrettyMath(m_source);

    if (isBlank()) return;

    auto compiled = math::Expression::compile(m_source);
    if (compiled) {
        m_evaluators = std::make_unique<math::ExpressionPool>(*compiled);
        m_expression = std::move(*compiled);
    } else {
        m_error = std::move(compiled.error());
    }
}

}  // namespace gc::plot
