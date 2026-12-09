#include "math/Tokenizer.hpp"

#include <algorithm>
#include <array>
#include <cctype>

namespace gc::math {
namespace {

bool isDigit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }
bool isIdentifierStart(char c) { return std::isalpha(static_cast<unsigned char>(c)) != 0 || c == '_'; }
bool isIdentifierChar(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_'; }
bool isSpace(char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }
bool isLetter(char c) { return std::isalpha(static_cast<unsigned char>(c)) != 0; }

/// muparser's functions and the ones Expression adds.
constexpr std::array<std::string_view, 32> kFunctionNames{
    "sin",  "cos",  "tan",  "asin", "acos", "atan",  "sinh",  "cosh",  "tanh", "asinh", "acosh",
    "atanh", "log2", "log10", "log", "ln",   "exp",   "sqrt",  "sign",  "rint", "abs",   "min",
    "max",  "sum",  "avg",  "cot",  "sec",  "csc",   "cbrt",  "floor", "ceil", "round",
};

/// Multi-letter values that a run of letters may contain: `2kpi` is k·π.
constexpr std::array<std::string_view, 2> kSpelledConstants{"tau", "pi"};

bool startsWithFunctionName(std::string_view word) {
    return std::ranges::any_of(kFunctionNames, [&](std::string_view f) { return word.starts_with(f); });
}

/// Splits an identifier into the names it is a product of (see tokenize()).
std::vector<std::string_view> splitWord(std::string_view word, bool called) {
    const bool known = isValueName(word) || isFunctionName(word) || isParameterName(word);
    if (known || called || startsWithFunctionName(word) || !isLetter(word.front())) return {word};

    std::vector<std::string_view> names;
    std::size_t i = 0;
    while (i < word.size()) {
        const std::string_view rest = word.substr(i);
        const auto constant =
            std::ranges::find_if(kSpelledConstants, [&](std::string_view c) { return rest.starts_with(c); });
        std::size_t length = 1;
        if (constant != kSpelledConstants.end()) {
            length = constant->size();
        } else if (!isLetter(rest[0])) {
            return {word};  // a stray "_": leave it to the parser to complain
        } else if (rest.size() > 1 && rest[1] == '_') {
            if (rest.size() == 2) return {word};
            length = rest.size();  // the subscript runs to the end of the word
        } else {
            while (length < rest.size() && isDigit(rest[length])) ++length;
        }
        names.push_back(rest.substr(0, length));
        i += length;
    }
    return names;
}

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
            length = identifierLength(source, pos);
            std::size_t next = pos + length;
            while (next < source.size() && isSpace(source[next])) ++next;
            const bool called = next < source.size() && source[next] == '(';
            for (const std::string_view name : splitWord(source.substr(pos, length), called)) {
                tokens.push_back({TokenKind::Identifier, std::string(name)});
            }
            pos += length;
            continue;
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

bool isFunctionName(std::string_view name) {
    return std::ranges::find(kFunctionNames, name) != kFunctionNames.end();
}

bool isParameterName(std::string_view name) {
    if (name.empty() || !isLetter(name[0]) || name == "e") return false;
    const std::string_view subscript = name.substr(1);
    if (subscript.empty()) return true;
    if (std::ranges::all_of(subscript, isDigit)) return true;
    return subscript.size() > 1 && subscript[0] == '_' &&
           std::ranges::all_of(subscript.substr(1), isIdentifierChar);
}

}  // namespace gc::math
