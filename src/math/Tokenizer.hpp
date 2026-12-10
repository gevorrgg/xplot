#pragma once

/// @file Tokenizer.hpp
/// @brief A small lexer for the expression language.
///
/// The lexer does not evaluate anything: muparser does the real parsing.
/// Tokens are used for two presentation-level tasks:
///  - inserting implicit multiplication (`2x` → `2*x`) before handing the
///    text to muparser;
///  - pretty-printing the formula with mathematical glyphs.

#include <string>
#include <string_view>
#include <vector>

namespace gc::math {

/// Lexical category of a token.
enum class TokenKind {
    Number,      ///< `3`, `0.5`, `.5`, `1e-3`
    Identifier,  ///< `x`, `sin`, `pi`, `log10`
    Operator,    ///< `+ - * / ^ < > <= >= == != && || ? :`
    LeftParen,   ///< `(`
    RightParen,  ///< `)`
    Comma,       ///< `,`
    Unknown,     ///< any other character; the parser will report it
};

/// A single lexical token: its category and the exact source text.
struct Token {
    TokenKind kind;    ///< what the token is
    std::string text;  ///< exactly as in the source

    /// The same category and the same text.
    bool operator==(const Token&) const = default;
};

/// Splits @p source into tokens. Whitespace is skipped.
///
/// A run of letters that is not a known name is read as a product of
/// one-letter names, as in written math: `ax` → `a x`, `kpi` → `k pi`. A
/// letter may carry a subscript — digits (`a1`) or `_` and more characters
/// (`a_1`, `v_max`) — which ends the run. Runs that start with a function
/// name (`sinx`) or that are called (`foo(x)`) are left whole, so the parser
/// reports them as unknown instead of guessing.
[[nodiscard]] std::vector<Token> tokenize(std::string_view source);

/// Returns true if @p name is a named value (a variable or a constant)
/// rather than a function: `x`, `pi`, `e`, `tau`.
[[nodiscard]] bool isValueName(std::string_view name);

/// Returns true if @p name is a built-in function: `sin`, `log10`, `max`…
[[nodiscard]] bool isFunctionName(std::string_view name);

/// Returns true if @p name has the shape of a parameter: one letter, maybe
/// with a subscript (`a`, `k2`, `a_1`, `v_max`). The constant `e` is not one.
[[nodiscard]] bool isParameterName(std::string_view name);

}  // namespace gc::math
