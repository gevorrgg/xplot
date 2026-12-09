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
    if (m_kind != Kind::Function || m_parts.empty()) return std::numeric_limits<double>::quiet_NaN();
    return m_parts[0].expression(x);
}

Vec2d Graph::evaluatePoint(double t) const {
    constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
    if (m_kind != Kind::Parametric || m_parts.empty()) return {kNaN, kNaN};
    return {m_parts[0].expression(t), m_parts[1].expression(t)};
}

const math::ExpressionPool* Graph::evaluators(std::size_t part) const {
    return part < m_parts.size() ? m_parts[part].evaluators.get() : nullptr;
}

void Graph::setRange(TRange range) {
    if (range == m_range) return;
    m_range = range;
    ++m_revision;
}

void Graph::setParameters(const std::function<double(const std::string&)>& valueOf) {
    bool changed = false;
    for (Part& part : m_parts) {
        const auto names = part.expression.parameters();
        if (names.empty()) continue;

        std::vector<double> values(names.size());
        bool partChanged = false;
        for (std::size_t i = 0; i < names.size(); ++i) {
            values[i] = valueOf(names[i]);
            if (values[i] != part.expression.parameter(i)) {
                part.expression.setParameter(i, values[i]);
                partChanged = true;
            }
        }
        if (partChanged) part.evaluators->setParameters(values);
        changed = changed || partChanged;
    }
    if (changed) ++m_revision;
}

void Graph::compile() {
    ++m_revision;
    m_parts.clear();
    m_parameters.clear();
    m_error.clear();
    m_kind = Kind::Function;
    m_prettyText = math::toPrettyMath(m_source);

    if (isBlank()) return;

    // (f(t), g(t)) is a parametric curve; anything else a function of x.
    std::vector<std::string_view> sources{m_source};
    std::string_view variable = "x";
    if (const auto pair = math::splitPair(m_source)) {
        m_kind = Kind::Parametric;
        sources = {pair->first, pair->second};
        variable = "t";
    }

    std::vector<Part> parts;
    for (const std::string_view source : sources) {
        auto compiled = math::Expression::compile(source, variable);
        if (!compiled) {
            m_error = std::move(compiled.error());
            return;
        }
        auto evaluators = std::make_unique<math::ExpressionPool>(*compiled);
        parts.push_back({std::move(*compiled), std::move(evaluators)});
    }
    m_parts = std::move(parts);

    for (const Part& part : m_parts) {
        for (const std::string& name : part.expression.parameters()) {
            if (std::ranges::find(m_parameters, name) == m_parameters.end()) m_parameters.push_back(name);
        }
    }
}

}  // namespace gc::plot
