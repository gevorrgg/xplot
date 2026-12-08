#pragma once

/// @file Expression.hpp
/// @brief A compiled function of one variable `x`, backed by muparser.

#include <expected>
#include <memory>
#include <string>
#include <string_view>

namespace gc::math {

/// A real function @f$ f(x) @f$ compiled from user text.
///
/// Create one with Expression::compile(). The accepted syntax is muparser's
/// plus a few conveniences:
///  - an optional left-hand side: `y = ...` or `f(x) = ...`;
///  - implicit multiplication: `2x`, `3(x+1)`, `(x-1)(x+1)`, `2pi`;
///  - constants `pi`, `e`, `tau` and extra functions `cot`, `sec`, `csc`,
///    `cbrt`, `floor`, `ceil`, `round`.
///
/// Instances are move-only: each owns its own parser state.
class Expression {
public:
    /// Compiles @p source. On failure returns a human-readable message.
    [[nodiscard]] static std::expected<Expression, std::string> compile(std::string_view source);

    Expression(Expression&&) noexcept;
    Expression& operator=(Expression&&) noexcept;
    ~Expression();

    /// Evaluates the function at @p x. Returns NaN where it is undefined.
    [[nodiscard]] double operator()(double x) const;

private:
    struct Impl;
    explicit Expression(std::unique_ptr<Impl> impl);

    std::unique_ptr<Impl> m_impl;
};

/// Removes an optional `y =` / `f(x) =` prefix from @p source.
[[nodiscard]] std::string_view stripDefinitionPrefix(std::string_view source);

/// Rewrites user text into strict muparser syntax: strips the definition
/// prefix and makes implicit multiplication explicit (`2x` → `2*x`).
[[nodiscard]] std::string toParserSyntax(std::string_view source);

}  // namespace gc::math
