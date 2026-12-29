#include "math/Expression.hpp"

#include "math/Tokenizer.hpp"

#include <muParser.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <format>
#include <limits>
#include <numbers>
#include <stdexcept>

namespace gc::math {
namespace {

void define_constants_and_functions(mu::Parser& parser);
double cot(double x);
double sec(double x);
double csc(double x);
double cbrt(double x);
double floor(double x);
double ceil(double x);
double round(double x);
std::string describe_error(const mu::Parser::exception_type& error);
std::string describe_unknown_text(const std::string& unparsed_text);
std::vector<std::size_t> find_equals_signs(std::string_view source);
bool is_part_of_comparison(std::string_view source, std::size_t position);
bool needs_implicit_multiplication(const Token& left, const Token& right);
bool needs_space_between(const Token& left, const Token& right);

}  // namespace

// --- Expression::Impl -------------------------------------------------------

/// Parser state. Lives on the heap so that the addresses of the variable
/// and the parameters, which muparser keeps pointers to, never change when
/// an Expression is moved.
struct Expression::Impl {
    mu::Parser parser;
    mutable std::array<double, 2> variables{};  ///< x (or t), and y for a function of x and y
    std::vector<std::string> variable_names;
    std::vector<std::string> parameter_names;
    std::vector<double> parameter_values;  ///< sized once, before muparser sees it
    std::string syntax;                   ///< the text given to muparser, for clone()
};

std::expected<Expression, std::string> Expression::compile(std::string_view source,
                                                          std::string_view variable) {
    return compile_syntax(to_parser_syntax(source), {std::string(variable)});
}

std::expected<Expression, std::string> Expression::compile_of_xy(std::string_view source) {
    return compile_syntax(to_parser_syntax(source), {"x", "y"});
}

Expression::Expression(Expression&&) noexcept = default;
Expression& Expression::operator=(Expression&&) noexcept = default;
Expression::~Expression() = default;

double Expression::operator()(double x) const {
    m_impl->variables[0] = x;
    try {
        return m_impl->parser.Eval();
    } catch (const mu::Parser::exception_type&) {
        return std::numeric_limits<double>::quiet_NaN();
    }
}

double Expression::operator()(double x, double y) const {
    m_impl->variables[1] = y;
    return (*this)(x);
}

Expression Expression::clone() const {
    // The syntax compiled once, so it compiles again: muparser is
    // deterministic. A failure here would be a bug, not a user error.
    auto copy = compile_syntax(m_impl->syntax, m_impl->variable_names);
    if (!copy) throw std::logic_error("Expression::clone: recompiling failed: " + copy.error());
    copy->m_impl->parameter_values =
        m_impl->parameter_values;  // same size: the pointers stay valid
    return std::move(*copy);
}

std::span<const std::string> Expression::parameters() const {
    return m_impl->parameter_names;
}

double Expression::parameter(std::size_t index) const {
    return m_impl->parameter_values.at(index);
}

void Expression::set_parameter(std::size_t index, double parameter_value) {
    m_impl->parameter_values.at(index) = parameter_value;
}

std::expected<Expression, std::string> Expression::compile_syntax(
    std::string syntax, std::vector<std::string> variables) {
    auto impl = std::make_unique<Impl>();

    // Parameters: letters that are not a variable, x or y. Collected
    // before any is defined, so the values never move.
    for (const Token& token : math::tokenize(syntax)) {
        const std::string& name = token.text;
        const bool is_user_parameter =
            token.kind == TokenKind::Identifier && math::is_parameter(name) &&
            std::ranges::find(variables, name) == variables.end() && name != "x" && name != "y";
        if (is_user_parameter &&
            std::ranges::find(impl->parameter_names, name) == impl->parameter_names.end()) {
            impl->parameter_names.push_back(name);
        }
    }
    impl->parameter_values.assign(impl->parameter_names.size(), 1.0);

    try {
        define_constants_and_functions(impl->parser);
        impl->variable_names = std::move(variables);
        for (std::size_t i = 0; i < impl->variable_names.size(); ++i) {
            impl->parser.DefineVar(impl->variable_names[i], &impl->variables.at(i));
        }
        for (std::size_t i = 0; i < impl->parameter_names.size(); ++i) {
            impl->parser.DefineVar(impl->parameter_names[i], &impl->parameter_values[i]);
        }
        impl->syntax = std::move(syntax);
        impl->parser.SetExpr(impl->syntax);
        // muparser parses lazily: the first evaluation reports syntax errors.
        static_cast<void>(impl->parser.Eval());
    } catch (const mu::Parser::exception_type& error) {
        return std::unexpected(describe_error(error));
    }
    return Expression(std::move(impl));
}

Expression::Expression(std::unique_ptr<Impl> impl) : m_impl(std::move(impl)) {}

std::expected<double, std::string> evaluate_constant(std::string_view source) {
    auto expression = Expression::compile(source);
    if (!expression) return std::unexpected(std::move(expression.error()));
    if (!expression->parameters().empty()) {
        return std::unexpected(std::format("Unknown name '{}'", expression->parameters().front()));
    }
    // A constant gives the same value wherever it is evaluated.
    const double value_at_zero = (*expression)(0.0);
    const double value_elsewhere = (*expression)(1.7);
    if (value_at_zero != value_elsewhere &&
        !(std::isnan(value_at_zero) && std::isnan(value_elsewhere))) {
        return std::unexpected("Enter a number, not a function of x.");
    }
    if (!std::isfinite(value_at_zero)) return std::unexpected("Not a finite number.");
    return value_at_zero;
}

// --- Source preprocessing ---------------------------------------------------

std::size_t count_equals_signs(std::string_view source) {
    return find_equals_signs(source).size();
}

std::optional<std::pair<std::string_view, std::string_view>> split_equation(
    std::string_view source) {
    const std::vector<std::size_t> equals_positions = find_equals_signs(source);
    if (equals_positions.size() != 1) return std::nullopt;  // none, or a = b = c
    return std::pair{source.substr(0, equals_positions[0]), source.substr(equals_positions[0] + 1)};
}

std::optional<std::pair<std::string_view, std::string_view>> split_coordinates(
    std::string_view source) {
    const auto is_space = [](char character) {
        return std::isspace(static_cast<unsigned char>(character)) != 0;
    };
    while (!source.empty() && is_space(source.front())) source.remove_prefix(1);
    while (!source.empty() && is_space(source.back())) source.remove_suffix(1);
    if (source.size() < 2 || source.front() != '(' || source.back() != ')') return std::nullopt;

    // One comma directly inside the outer parentheses, which must enclose
    // everything: `(a, b)` but not `(a, b) + (c, d)` or `max(a, b)`.
    std::optional<std::size_t> comma_position;
    int depth = 0;
    for (std::size_t i = 0; i < source.size(); ++i) {
        const char character = source[i];
        if (character == '(') ++depth;
        if (character == ')' && --depth == 0 && i + 1 != source.size()) return std::nullopt;
        if (character == ',' && depth == 1) {
            if (comma_position) return std::nullopt;
            comma_position = i;
        }
    }
    if (!comma_position) return std::nullopt;
    return std::pair{source.substr(1, *comma_position - 1),
                     source.substr(*comma_position + 1, source.size() - *comma_position - 2)};
}

std::string_view strip_definition_prefix(std::string_view source) {
    const std::size_t equals_position = source.find('=');
    if (equals_position == std::string_view::npos) return source;
    if (is_part_of_comparison(source, equals_position))
        return source;  // a comparison, not a definition

    const std::vector<Token> left_side = math::tokenize(source.substr(0, equals_position));
    const bool is_definition_of_y = left_side.size() == 1 && left_side[0].text == "y";
    // `f(x) =` (or `y(x) =`) names a new function; `sin(x) =`, `abs(x) =`,
    // `x(x) =` or `pi(x) =` are already something, so the text is an
    // equation in x.
    const auto is_new_function_name = [](const std::string& name) {
        return !math::is_function(name) && !math::is_constant(name) && name != "x";
    };
    const bool is_function_definition =
        left_side.size() == 4 && left_side[0].kind == TokenKind::Identifier &&
        is_new_function_name(left_side[0].text) && left_side[1].kind == TokenKind::LeftParen &&
        left_side[2].text == "x" && left_side[3].kind == TokenKind::RightParen;

    return (is_definition_of_y || is_function_definition) ? source.substr(equals_position + 1)
                                                          : source;
}

std::string to_parser_syntax(std::string_view source) {
    const std::vector<Token> tokens = math::tokenize(strip_definition_prefix(source));

    std::string parser_text;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        if (i > 0) {
            if (needs_implicit_multiplication(tokens[i - 1], tokens[i])) {
                parser_text += '*';
            } else if (needs_space_between(tokens[i - 1], tokens[i])) {
                parser_text += ' ';
            }
        }
        parser_text += tokens[i].text;
    }
    return parser_text;
}

namespace {

// --- Extra functions registered with muparser ------------------------------

void define_constants_and_functions(mu::Parser& parser) {
    parser.DefineConst("pi", std::numbers::pi);
    parser.DefineConst("e", std::numbers::e);
    parser.DefineConst("tau", 2.0 * std::numbers::pi);

    parser.DefineFun("cot", cot);
    parser.DefineFun("sec", sec);
    parser.DefineFun("csc", csc);
    parser.DefineFun("cbrt", cbrt);
    parser.DefineFun("floor", floor);
    parser.DefineFun("ceil", ceil);
    parser.DefineFun("round", round);
}

double cot(double x) {
    return 1.0 / std::tan(x);
}

double sec(double x) {
    return 1.0 / std::cos(x);
}

double csc(double x) {
    return 1.0 / std::sin(x);
}

double cbrt(double x) {
    return std::cbrt(x);
}

double floor(double x) {
    return std::floor(x);
}

double ceil(double x) {
    return std::ceil(x);
}

double round(double x) {
    return std::round(x);
}

/// Translates a muparser error into a short message for the user.
std::string describe_error(const mu::Parser::exception_type& error) {
    switch (error.GetCode()) {
        case mu::ecUNASSIGNABLE_TOKEN:
        case mu::ecUNEXPECTED_VAR:
            return describe_unknown_text(error.GetToken());
        case mu::ecUNEXPECTED_EOF:
            return "Unexpected end of expression";
        case mu::ecMISSING_PARENS:
            return "Missing closing parenthesis";
        case mu::ecUNEXPECTED_PARENS:
            return "Unexpected parenthesis";
        case mu::ecUNEXPECTED_OPERATOR:
            return std::format("Unexpected operator '{}'", error.GetToken());
        case mu::ecUNEXPECTED_VAL:
            return std::format("Unexpected number '{}'", error.GetToken());
        case mu::ecUNEXPECTED_FUN:
            return std::format("Unexpected function '{}'", error.GetToken());
        case mu::ecUNEXPECTED_ARG_SEP:
            return "Unexpected comma";
        case mu::ecTOO_FEW_PARAMS:
            return std::format("Too few arguments for '{}'", error.GetToken());
        case mu::ecTOO_MANY_PARAMS:
            return std::format("Too many arguments for '{}'", error.GetToken());
        case mu::ecEMPTY_EXPRESSION:
            return "Empty expression";
        default:
            return error.GetMsg();
    }
}

/// The message for a token muparser does not know. It reports the rest
/// of the expression from there on (`! ` for `x!`), so only its first
/// token is named.
std::string describe_unknown_text(const std::string& unparsed_text) {
    const std::vector<Token> tokens = math::tokenize(unparsed_text);
    if (tokens.empty()) return std::format("Unknown name '{}'", unparsed_text);
    const Token& token = tokens.front();
    if (token.text == "!") return "Factorial '!' is not supported";
    if (token.kind == TokenKind::Identifier) return std::format("Unknown name '{}'", token.text);
    return std::format("Unexpected symbol '{}'", token.text);
}

/// Positions of the `=` signs of @p source that are not part of `<=`,
/// `>=`, `==` or `!=`.
std::vector<std::size_t> find_equals_signs(std::string_view source) {
    std::vector<std::size_t> equals_positions;
    for (std::size_t i = 0; i < source.size(); ++i) {
        if (source[i] == '=' && !is_part_of_comparison(source, i)) equals_positions.push_back(i);
    }
    return equals_positions;
}

/// True if the `=` at @p position of @p source is part of a comparison
/// operator, `<=`, `>=`, `==` or `!=`, not an equals sign.
bool is_part_of_comparison(std::string_view source, std::size_t position) {
    return (position > 0 &&
            std::string_view("<>=!").find(source[position - 1]) != std::string_view::npos) ||
           (position + 1 < source.size() && source[position + 1] == '=');
}

/// True when two adjacent tokens are implicitly multiplied, e.g. `2 x`,
/// `x (`, `) (`, `2 sin`, `a (`. A function name followed by `(` is a call.
bool needs_implicit_multiplication(const Token& left, const Token& right) {
    const bool left_is_operand = left.kind == TokenKind::Number ||
                                 left.kind == TokenKind::RightParen ||
                                 (left.kind == TokenKind::Identifier &&
                                  (math::is_variable(left.text) || math::is_constant(left.text) ||
                                   math::is_parameter(left.text)));

    const bool right_starts_operand =
        right.kind == TokenKind::Identifier || right.kind == TokenKind::LeftParen ||
        (right.kind == TokenKind::Number && left.kind != TokenKind::Number);

    return left_is_operand && right_starts_operand;
}

/// True when two tokens would merge into one if printed without a space.
bool needs_space_between(const Token& left, const Token& right) {
    const auto is_word_like = [](const Token& token) {
        return token.kind == TokenKind::Number || token.kind == TokenKind::Identifier;
    };
    return is_word_like(left) && is_word_like(right);
}

}  // namespace
}  // namespace gc::math
