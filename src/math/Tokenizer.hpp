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
    TokenKind kind;
    std::string text;

    bool operator==(const Token&) const = default;
};

/// Splits @p source into tokens. Whitespace is skipped.
[[nodiscard]] std::vector<Token> tokenize(std::string_view source);

/// Returns true if @p name is a named value (a variable or a constant)
/// rather than a function: `x`, `pi`, `e`, `tau`.
[[nodiscard]] bool isValueName(std::string_view name);

}  // namespace gc::math
