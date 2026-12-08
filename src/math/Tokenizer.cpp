#include "math/Tokenizer.hpp"

#include <array>
#include <cctype>

namespace gc::math {
namespace {

bool isDigit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }
bool isIdentifierStart(char c) { return std::isalpha(static_cast<unsigned char>(c)) != 0 || c == '_'; }
bool isIdentifierChar(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_'; }
bool isSpace(char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

/// Length of the number starting at @p pos: digits, optional fraction and
/// an optional exponent (`e`/`E` is only consumed when digits follow it,
/// so `2e` stays "2" followed by the constant "e").
std::size_t numberLength(std::string_view s, std::size_t pos) {
    std::size_t i = pos;
    while (i < s.size() && isDigit(s[i])) ++i;
    if (i < s.size() && s[i] == '.') {
        ++i;
        while (i < s.size() && isDigit(s[i])) ++i;
    }
    if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
        std::size_t j = i + 1;
        if (j < s.size() && (s[j] == '+' || s[j] == '-')) ++j;
        if (j < s.size() && isDigit(s[j])) {
            i = j;
            while (i < s.size() && isDigit(s[i])) ++i;
        }
    }
    return i - pos;
}

std::size_t identifierLength(std::string_view s, std::size_t pos) {
    std::size_t i = pos;
    while (i < s.size() && isIdentifierChar(s[i])) ++i;
    return i - pos;
}

/// Length of the operator at @p pos, or 0 if there is none.
std::size_t operatorLength(std::string_view s, std::size_t pos) {
    constexpr std::array<std::string_view, 6> twoChar{"<=", ">=", "==", "!=", "&&", "||"};
    for (std::string_view op : twoChar) {
        if (s.substr(pos, 2) == op) return 2;
    }
    constexpr std::string_view oneChar = "+-*/^<>?:!";
    return oneChar.find(s[pos]) != std::string_view::npos ? 1 : 0;
}

}  // namespace

std::vector<Token> tokenize(std::string_view source) {
    std::vector<Token> tokens;
    std::size_t pos = 0;

    while (pos < source.size()) {
        const char c = source[pos];
        if (isSpace(c)) {
            ++pos;
            continue;
        }

        TokenKind kind = TokenKind::Unknown;
        std::size_t length = 1;

        if (isDigit(c) || (c == '.' && pos + 1 < source.size() && isDigit(source[pos + 1]))) {
            kind = TokenKind::Number;
            length = numberLength(source, pos);
        } else if (isIdentifierStart(c)) {
            kind = TokenKind::Identifier;
            length = identifierLength(source, pos);
        } else if (c == '(') {
            kind = TokenKind::LeftParen;
        } else if (c == ')') {
            kind = TokenKind::RightParen;
        } else if (c == ',') {
            kind = TokenKind::Comma;
        } else if (const std::size_t opLength = operatorLength(source, pos); opLength > 0) {
            kind = TokenKind::Operator;
            length = opLength;
        }

        tokens.push_back({kind, std::string(source.substr(pos, length))});
        pos += length;
    }

    return tokens;
}

bool isValueName(std::string_view name) {
    return name == "x" || name == "pi" || name == "e" || name == "tau";
}

}  // namespace gc::math
