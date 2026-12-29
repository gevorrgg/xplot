#pragma once

/// @file Expression.hpp
/// @brief A compiled function of `x` (or `t`, or `x` and `y`), backed by muparser.

#include <expected>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace gc::math {

/// A real function @f$ f(x) @f$ compiled from user text.
///
/// Create one with Expression::compile(). The accepted syntax is muparser's
/// plus a few conveniences:
///  - an optional left-hand side: `y = ...` or `f(x) = ...`;
///  - implicit multiplication: `2x`, `3(x+1)`, `(x-1)(x+1)`, `2pi`, `ax`;
///  - constants `pi`, `e`, `tau` and extra functions `cot`, `sec`, `csc`,
///    `cbrt`, `floor`, `ceil`, `round`;
///  - parameters: any other letter, maybe with a subscript (`a`, `k_1`), is
///    a number the user chooses — with a slider in the interface. Its value
///    is set with setParameter() and starts at 1. `x` and `y` are never
///    parameters, nor is the variable.
///
/// Instances are move-only: each owns its own parser state, so one instance
/// must not be evaluated by two threads at once. Use clone() (or an
/// ExpressionPool) to get an independent copy per thread.
class Expression {
public:
    /// Compiles @p source as a function of @p variable (`x`, or `t` for
    /// the parts of a parametric curve). On failure returns a
    /// human-readable message.
    [[nodiscard]] static std::expected<Expression, std::string> compile(std::string_view source,
                                                                        std::string_view variable = "x");

    /// Compiles @p source as a function of two variables, `x` and `y`: the
    /// left side F of an implicit curve F(x, y) = 0. Evaluate it with the
    /// two-argument call operator.
    [[nodiscard]] static std::expected<Expression, std::string> compileOfXY(std::string_view source);

    /// Moving keeps the parser where it is on the heap, so it stays valid; the
    /// expression moved from may only be assigned to or destroyed.
    Expression(Expression&&) noexcept;
    /// Replaces this expression; see the move constructor.
    Expression& operator=(Expression&&) noexcept;
    ~Expression();

    /// Evaluates the function at @p x. Returns NaN where it is undefined.
    [[nodiscard]] double operator()(double x) const;

    /// Evaluates a function of x and y (see compileOfXY()) at (@p x, @p y).
    [[nodiscard]] double operator()(double x, double y) const;

    /// An independent copy with its own parser state and parameter values.
    [[nodiscard]] Expression clone() const;

    /// Names of the parameters, in order of first appearance.
    [[nodiscard]] std::span<const std::string> parameters() const;

    /// Value of parameter @p index (an index into parameters()).
    [[nodiscard]] double parameter(std::size_t index) const;
    /// Gives parameter @p index (an index into parameters()) a new value.
    void setParameter(std::size_t index, double parameter_value);

private:
    struct Impl;
    explicit Expression(std::unique_ptr<Impl> impl);

    /// Compiles text already in muparser syntax (see toParserSyntax()).
    static std::expected<Expression, std::string> compileSyntax(std::string syntax,
                                                                std::vector<std::string> variables);

    std::unique_ptr<Impl> m_impl;
};

/// Evaluates text that should be a plain number, with the same syntax as
/// functions: `30`, `-pi/6`, `2pi/3`, `sqrt(2)/2`. Fails with a readable
/// message if it does not compile, depends on x, or is not finite.
[[nodiscard]] std::expected<double, std::string> evaluateConstant(std::string_view source);

/// How many `=` signs @p source has, not counting those of `<=`, `>=`,
/// `==` and `!=`. An equation has exactly one.
[[nodiscard]] std::size_t countEqualsSigns(std::string_view source);

/// If @p source is an equation `a = b` — one `=` that is not part of `<=`,
/// `>=`, `==` or `!=` — returns its two sides; otherwise std::nullopt.
[[nodiscard]] std::optional<std::pair<std::string_view, std::string_view>> splitEquation(std::string_view source);

/// If @p source is a pair `(a, b)` — a parametric curve `(f(t), g(t))` —
/// returns its two parts; otherwise std::nullopt.
[[nodiscard]] std::optional<std::pair<std::string_view, std::string_view>> split_coordinates(
    std::string_view source);

/// Removes an optional `y =` / `f(x) =` prefix from @p source.
[[nodiscard]] std::string_view stripDefinitionPrefix(std::string_view source);

/// Rewrites user text into strict muparser syntax: strips the definition
/// prefix and makes implicit multiplication explicit (`2x` → `2*x`).
[[nodiscard]] std::string toParserSyntax(std::string_view source);

}  // namespace gc::math
