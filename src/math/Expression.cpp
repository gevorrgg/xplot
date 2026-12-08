#include "math/Expression.hpp"

#include "math/Tokenizer.hpp"

#include <muParser.h>

#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>
#include <numbers>

namespace gc::math {
namespace {

// --- Extra functions registered with muparser ------------------------------

double cot(double v) { return 1.0 / std::tan(v); }
double sec(double v) { return 1.0 / std::cos(v); }
double csc(double v) { return 1.0 / std::sin(v); }
double cbrt(double v) { return std::cbrt(v); }
double floor(double v) { return std::floor(v); }
double ceil(double v) { return std::ceil(v); }
double round(double v) { return std::round(v); }

void registerExtensions(mu::Parser& parser) {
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

/// Translates a muparser error into a short message for the user.
std::string describe(const mu::Parser::exception_type& error) {
    switch (error.GetCode()) {
        case mu::ecUNASSIGNABLE_TOKEN:
        case mu::ecUNEXPECTED_VAR:
            return std::format("Unknown name '{}'", error.GetToken());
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

/// True when two adjacent tokens are implicitly multiplied, e.g. `2 x`,
/// `x (`, `) (`, `2 sin`. A function name followed by `(` is a call.
bool needsImplicitMultiplication(const Token& left, const Token& right) {
    const bool leftIsOperand =
        left.kind == TokenKind::Number || left.kind == TokenKind::RightParen ||
        (left.kind == TokenKind::Identifier && isValueName(left.text));

    const bool rightStartsOperand =
        right.kind == TokenKind::Identifier || right.kind == TokenKind::LeftParen ||
        (right.kind == TokenKind::Number && left.kind != TokenKind::Number);

    return leftIsOperand && rightStartsOperand;
}

/// True when two tokens would merge into one if printed without a space.
bool wouldMerge(const Token& left, const Token& right) {
    const auto isWordLike = [](const Token& t) {
        return t.kind == TokenKind::Number || t.kind == TokenKind::Identifier;
    };
    return isWordLike(left) && isWordLike(right);
}

}  // namespace

// --- Expression::Impl -------------------------------------------------------

/// Parser state. Lives on the heap so that the address of `x`, which
/// muparser keeps a pointer to, never changes when an Expression is moved.
struct Expression::Impl {
    mu::Parser parser;
    mutable double x = 0.0;
    std::string syntax;  ///< the text given to muparser, for clone()
};

Expression::Expression(std::unique_ptr<Impl> impl) : m_impl(std::move(impl)) {}
Expression::Expression(Expression&&) noexcept = default;
Expression& Expression::operator=(Expression&&) noexcept = default;
Expression::~Expression() = default;

std::expected<Expression, std::string> Expression::compile(std::string_view source) {
    return compileSyntax(toParserSyntax(source));
}

std::expected<Expression, std::string> Expression::compileSyntax(std::string syntax) {
    auto impl = std::make_unique<Impl>();
    try {
        registerExtensions(impl->parser);
        impl->parser.DefineVar("x", &impl->x);
        impl->syntax = std::move(syntax);
        impl->parser.SetExpr(impl->syntax);
        // muparser parses lazily: the first evaluation reports syntax errors.
        static_cast<void>(impl->parser.Eval());
    } catch (const mu::Parser::exception_type& error) {
        return std::unexpected(describe(error));
    }
    return Expression(std::move(impl));
}

Expression Expression::clone() const {
    // The syntax compiled once, so it compiles again: muparser is
    // deterministic. A failure here would be a bug, not a user error.
    auto copy = compileSyntax(m_impl->syntax);
    if (!copy) throw std::logic_error("Expression::clone: recompiling failed: " + copy.error());
    return std::move(*copy);
}

double Expression::operator()(double x) const {
    m_impl->x = x;
    try {
        return m_impl->parser.Eval();
    } catch (const mu::Parser::exception_type&) {
        return std::numeric_limits<double>::quiet_NaN();
    }
}

std::expected<double, std::string> evaluateConstant(std::string_view source) {
    auto expression = Expression::compile(source);
    if (!expression) return std::unexpected(std::move(expression.error()));
    // A constant gives the same value wherever it is evaluated.
    const double value = (*expression)(0.0);
    const double elsewhere = (*expression)(1.7);
    if (value != elsewhere && !(std::isnan(value) && std::isnan(elsewhere))) {
        return std::unexpected("Enter a number, not a function of x.");
    }
    if (!std::isfinite(value)) return std::unexpected("Not a finite number.");
    return value;
}

// --- Source preprocessing ---------------------------------------------------

std::string_view stripDefinitionPrefix(std::string_view source) {
    const std::size_t eq = source.find('=');
    if (eq == std::string_view::npos) return source;

    // Leave comparison operators (`<=`, `>=`, `==`, `!=`) alone.
    const bool partOfOperator =
        (eq > 0 && std::string_view("<>=!").find(source[eq - 1]) != std::string_view::npos) ||
        (eq + 1 < source.size() && source[eq + 1] == '=');
    if (partOfOperator) return source;

    const std::vector<Token> lhs = tokenize(source.substr(0, eq));
    const bool isY = lhs.size() == 1 && lhs[0].text == "y";
    const bool isFofX = lhs.size() == 4 && lhs[0].kind == TokenKind::Identifier &&
                        lhs[1].kind == TokenKind::LeftParen && lhs[2].text == "x" &&
                        lhs[3].kind == TokenKind::RightParen;

    return (isY || isFofX) ? source.substr(eq + 1) : source;
}

std::string toParserSyntax(std::string_view source) {
    const std::vector<Token> tokens = tokenize(stripDefinitionPrefix(source));

    std::string result;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        if (i > 0) {
            if (needsImplicitMultiplication(tokens[i - 1], tokens[i])) {
                result += '*';
            } else if (wouldMerge(tokens[i - 1], tokens[i])) {
                result += ' ';
            }
        }
        result += tokens[i].text;
    }
    return result;
}

}  // namespace gc::math
