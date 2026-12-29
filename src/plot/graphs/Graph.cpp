#include "plot/graphs/Graph.hpp"

#include "math/Formatter.hpp"
#include "math/Tokenizer.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <limits>

namespace gc::plot {
namespace {

bool is_blank_text(std::string_view text);
bool is_function_definition(std::string_view source, std::string_view right_side);
bool looks_like_variable_times_number(std::string_view name, std::string_view variable);

}  // namespace

Graph::Graph(GraphId id, std::string source, sf::Color color)
    : m_id(id), m_source(std::move(source)), m_color(color) {
    compile();
}

void Graph::set_source(std::string source) {
    if (source == m_source) return;
    m_source = std::move(source);
    compile();
}

bool Graph::is_blank() const {
    return is_blank_text(m_source);
}

double Graph::evaluate(double x) const {
    if (m_kind != Kind::Function || m_formulas.empty())
        return std::numeric_limits<double>::quiet_NaN();
    return m_formulas[0].expression(x);
}

Vec2d Graph::evaluate_point(double t) const {
    constexpr double not_a_number = std::numeric_limits<double>::quiet_NaN();
    if (m_kind != Kind::Parametric || m_formulas.empty()) return {not_a_number, not_a_number};
    return {m_formulas[0].expression(t), m_formulas[1].expression(t)};
}

const math::ExpressionPool* Graph::expression_pool(std::size_t formula_index) const {
    return formula_index < m_formulas.size() ? m_formulas[formula_index].expression_pool.get()
                                             : nullptr;
}

void Graph::set_range(TRange range) {
    if (range == m_range) return;
    m_range = range;
    ++m_revision;
}

void Graph::set_parameters(const std::function<double(const std::string&)>& find_parameter_value) {
    bool has_changed = false;
    for (CompiledFormula& formula : m_formulas) {
        const auto parameter_names = formula.expression.parameters();
        if (parameter_names.empty()) continue;

        std::vector<double> parameter_values(parameter_names.size());
        bool has_formula_changed = false;
        for (std::size_t i = 0; i < parameter_names.size(); ++i) {
            parameter_values[i] = find_parameter_value(parameter_names[i]);
            if (parameter_values[i] != formula.expression.parameter(i)) {
                formula.expression.set_parameter(i, parameter_values[i]);
                has_formula_changed = true;
            }
        }
        if (has_formula_changed) formula.expression_pool->set_parameters(parameter_values);
        has_changed = has_changed || has_formula_changed;
    }
    if (has_changed) ++m_revision;
}

void Graph::compile() {
    ++m_revision;
    m_formulas.clear();
    m_parameters.clear();
    m_error.clear();
    m_notice.clear();
    m_kind = Kind::Function;
    m_pretty_text = math::to_pretty_math(m_source);

    if (is_blank()) return;
    if (math::count_equals_signs(m_source) > 1) {
        m_error = "Only one '=' is allowed";
        return;
    }

    // (f(t), g(t)) is a parametric curve; an equation in x and y an implicit
    // curve; anything else — `y = …` included — a function of x.
    std::vector<std::string> sources{m_source};
    std::string_view variable = "x";
    const auto equation = math::split_equation(m_source);
    if (const auto coordinates = math::split_coordinates(m_source)) {
        m_kind = Kind::Parametric;
        sources = {std::string(coordinates->first), std::string(coordinates->second)};
        variable = "t";
    } else if (equation && !is_function_definition(m_source, equation->second)) {
        m_kind = Kind::Implicit;
        if (is_blank_text(equation->first) || is_blank_text(equation->second)) {
            m_error = "Both sides of the equation are needed";
            return;
        }
        m_pretty_text =
            math::to_pretty_math(equation->first) + " = " + math::to_pretty_math(equation->second);
        sources = {"(" + std::string(equation->first) + ")-(" + std::string(equation->second) + ")"};
    }

    std::vector<CompiledFormula> formulas;
    for (const std::string& source : sources) {
        auto compiled = m_kind == Kind::Implicit ? math::Expression::compile_of_xy(source)
                                                 : math::Expression::compile(source, variable);
        if (!compiled) {
            m_error = std::move(compiled.error());
            return;
        }
        auto expression_pool = std::make_unique<math::ExpressionPool>(*compiled);
        formulas.push_back({std::move(*compiled), std::move(expression_pool)});
    }
    m_formulas = std::move(formulas);

    for (const CompiledFormula& formula : m_formulas) {
        for (const std::string& name : formula.expression.parameters()) {
            if (std::ranges::find(m_parameters, name) == m_parameters.end()) m_parameters.push_back(name);
        }
    }

    // `2x3` reads as 2·x₃: a new parameter, not what was meant, most likely.
    const auto misread_parameter = std::ranges::find_if(m_parameters, [&](const std::string& name) {
        return looks_like_variable_times_number(name, variable);
    });
    if (misread_parameter != m_parameters.end()) {
        const std::string& name = *misread_parameter;
        m_notice = std::format("'{}' is read as a parameter, {} with index {}. For a product, write {}*{}.", name,
                               name.substr(0, 1), name.substr(1), name.substr(0, 1), name.substr(1));
    }
}

namespace {

/// True if @p text is empty or only whitespace.
bool is_blank_text(std::string_view text) {
    return std::ranges::all_of(
        text, [](unsigned char character) { return std::isspace(character) != 0; });
}

/// True if @p source is `y = …` or `f(x) = …` with no y on the right: an
/// explicit function, not an equation in x and y.
bool is_function_definition(std::string_view source, std::string_view right_side) {
    if (math::strip_definition_prefix(source).size() == source.size()) return false;
    return std::ranges::none_of(math::tokenize(right_side), [](const math::Token& token) {
        return token.kind == math::TokenKind::Identifier && token.text == "y";
    });
}

/// True if the parameter @p name is a variable with a numeric index,
/// `x3` or `y2` (or `t1` for a parametric curve): most likely the product
/// `x·3` mistyped.
bool looks_like_variable_times_number(std::string_view name, std::string_view variable) {
    if (name.size() < 2 || !std::ranges::all_of(name.substr(1), [](unsigned char character) {
            return std::isdigit(character) != 0;
        })) {
        return false;
    }
    const std::string_view letter = name.substr(0, 1);
    return letter == "x" || letter == "y" || letter == variable;
}

}  // namespace

}  // namespace gc::plot
