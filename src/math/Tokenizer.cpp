#include "math/Tokenizer.hpp"

#include <algorithm>
#include <array>
#include <cctype>

namespace gc::math {
namespace {

/// muparser's functions and the ones Expression adds.
constexpr std::array<std::string_view, 32> functions{
    "sin",   "cos",  "tan",   "asin", "acos", "atan", "sinh", "cosh",  "tanh", "asinh", "acosh",
    "atanh", "log2", "log10", "log",  "ln",   "exp",  "sqrt", "sign",  "rint", "abs",   "min",
    "max",   "sum",  "avg",   "cot",  "sec",  "csc",  "cbrt", "floor", "ceil", "round",
};

constexpr std::array<std::string_view, 3> constants{"tau", "pi", "e"};

Token read_token(std::string_view formula, std::size_t start);
TokenKind find_token_kind(std::string_view formula, std::size_t start);
std::size_t measure_token(std::string_view formula, std::size_t start, TokenKind kind);
std::size_t measure_number(std::string_view formula, std::size_t start);
std::size_t measure_word(std::string_view formula, std::size_t start);
std::size_t measure_operator(std::string_view formula, std::size_t start);
bool is_function_call(std::string_view formula, std::size_t word_end);
std::vector<std::string_view> split_word(std::string_view word);
bool starts_with_function(std::string_view word);
std::size_t measure_first_factor(std::string_view letters);
std::size_t skip_digits(std::string_view text, std::size_t start);
bool is_number_start(std::string_view formula, std::size_t start);
bool is_word_start(char character);
bool is_word_character(char character);
bool is_letter(char character);
bool is_digit(char character);
bool is_space(char character);

}  // namespace

std::vector<Token> tokenize(std::string_view formula) {
    std::vector<Token> tokens;
    std::size_t position = 0;

    while (position < formula.size()) {
        if (is_space(formula[position])) {
            ++position;
            continue;
        }

        const Token token = read_token(formula, position);
        position += token.text.size();

        if (token.kind == TokenKind::Identifier && !is_function_call(formula, position)) {
            for (const std::string_view factor : split_word(token.text)) {
                tokens.push_back({TokenKind::Identifier, std::string(factor)});
            }
        } else {
            tokens.push_back(token);
        }
    }

    return tokens;
}

namespace {

Token read_token(std::string_view formula, std::size_t start) {
    const TokenKind kind = find_token_kind(formula, start);
    const std::size_t length = measure_token(formula, start, kind);
    return {kind, std::string(formula.substr(start, length))};
}

TokenKind find_token_kind(std::string_view formula, std::size_t start) {
    const char character = formula[start];
    if (is_number_start(formula, start)) return TokenKind::Number;
    if (is_word_start(character)) return TokenKind::Identifier;
    if (character == '(') return TokenKind::LeftParen;
    if (character == ')') return TokenKind::RightParen;
    if (character == ',') return TokenKind::Comma;
    if (measure_operator(formula, start) > 0) return TokenKind::Operator;
    return TokenKind::Unknown;
}

std::size_t measure_token(std::string_view formula, std::size_t start, TokenKind kind) {
    if (kind == TokenKind::Number) return measure_number(formula, start);
    if (kind == TokenKind::Identifier) return measure_word(formula, start);
    if (kind == TokenKind::Operator) return measure_operator(formula, start);
    return 1;
}

/// Digits, optional fraction and an optional exponent. The exponent needs
/// digits: `2e` is "2" followed by the constant "e".
std::size_t measure_number(std::string_view formula, std::size_t start) {
    std::size_t end = skip_digits(formula, start);
    if (formula.substr(end).starts_with('.')) end = skip_digits(formula, end + 1);

    if (formula.substr(end).starts_with('e') || formula.substr(end).starts_with('E')) {
        std::size_t exponent_start = end + 1;
        const std::string_view exponent = formula.substr(exponent_start);
        if (exponent.starts_with('+') || exponent.starts_with('-')) ++exponent_start;

        const std::size_t exponent_end = skip_digits(formula, exponent_start);
        if (exponent_end > exponent_start) end = exponent_end;
    }

    return end - start;
}

std::size_t measure_word(std::string_view formula, std::size_t start) {
    std::size_t end = start;
    while (end < formula.size() && is_word_character(formula[end])) ++end;
    return end - start;
}

/// Length of the operator at @p start, or 0 if there is none.
std::size_t measure_operator(std::string_view formula, std::size_t start) {
    constexpr std::array<std::string_view, 6> long_operators{"<=", ">=", "==", "!=", "&&", "||"};
    for (const std::string_view long_operator : long_operators) {
        if (formula.substr(start, 2) == long_operator) return 2;
    }
    constexpr std::string_view short_operators = "+-*/^<>?:!";
    return short_operators.find(formula[start]) != std::string_view::npos ? 1 : 0;
}

/// Is the next character after the word, spaces aside, a "("?
bool is_function_call(std::string_view formula, std::size_t word_end) {
    std::size_t next_token_start = word_end;
    while (next_token_start < formula.size() && is_space(formula[next_token_start]))
        ++next_token_start;
    return next_token_start < formula.size() && formula[next_token_start] == '(';
}

/// `abx` → `a`, `b`, `x`. A word that is not a product comes back whole.
std::vector<std::string_view> split_word(std::string_view word) {
    if (math::is_variable(word) || math::is_constant(word) || math::is_parameter(word))
        return {word};
    if (starts_with_function(word)) return {word};

    std::vector<std::string_view> factors;
    std::string_view unsplit_letters = word;

    while (!unsplit_letters.empty()) {
        const std::size_t factor_length = measure_first_factor(unsplit_letters);
        if (factor_length == 0) return {word};  // a stray "_": leave it to the parser to complain
        factors.push_back(unsplit_letters.substr(0, factor_length));
        unsplit_letters.remove_prefix(factor_length);
    }

    return factors;
}

bool starts_with_function(std::string_view word) {
    return std::ranges::any_of(
        math::functions, [&](std::string_view function) { return word.starts_with(function); });
}

/// Length of the constant or the parameter that @p letters start with, or 0 if there is none.
std::size_t measure_first_factor(std::string_view letters) {
    for (const std::string_view constant : math::constants) {
        const bool is_letter_e =
            constant == "e";  // reads as any other letter, so that `e2` stays one name
        if (!is_letter_e && letters.starts_with(constant)) return constant.size();
    }
    if (!is_letter(letters.front()) || letters.substr(1) == "_") return 0;
    if (letters.substr(1).starts_with('_'))
        return letters.size();  // the subscript runs to the end of the word
    return skip_digits(letters, 1);
}

/// Position of the first character that is not a digit.
std::size_t skip_digits(std::string_view text, std::size_t start) {
    std::size_t end = start;
    while (end < text.size() && is_digit(text[end])) ++end;
    return end;
}

}  // namespace

bool is_variable(std::string_view word) {
    return word == "x" || word == "y";
}

bool is_constant(std::string_view word) {
    return std::ranges::find(math::constants, word) != math::constants.end();
}

bool is_function(std::string_view word) {
    return std::ranges::find(math::functions, word) != math::functions.end();
}

bool is_parameter(std::string_view word) {
    if (word.empty() || !is_letter(word[0]) || word == "e") return false;
    const std::string_view subscript = word.substr(1);
    if (subscript.empty()) return true;
    if (std::ranges::all_of(subscript, is_digit)) return true;
    return subscript.size() > 1 && subscript[0] == '_' &&
           std::ranges::all_of(subscript.substr(1), is_word_character);
}

namespace {

/// `3` or `.5`
bool is_number_start(std::string_view formula, std::size_t start) {
    const bool is_fraction =
        formula[start] == '.' && start + 1 < formula.size() && is_digit(formula[start + 1]);
    return is_digit(formula[start]) || is_fraction;
}

bool is_word_start(char character) {
    return is_letter(character) || character == '_';
}

bool is_word_character(char character) {
    return is_letter(character) || is_digit(character) || character == '_';
}

bool is_letter(char character) {
    return std::isalpha(static_cast<unsigned char>(character)) != 0;
}

bool is_digit(char character) {
    return std::isdigit(static_cast<unsigned char>(character)) != 0;
}

bool is_space(char character) {
    return std::isspace(static_cast<unsigned char>(character)) != 0;
}

}  // namespace
}  // namespace gc::math
