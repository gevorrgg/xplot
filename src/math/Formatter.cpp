#include "math/Formatter.hpp"

#include "math/Expression.hpp"
#include "math/Tokenizer.hpp"

#include <span>
#include <vector>

namespace gc::math {
namespace {

// Typographic characters (UTF-8).
constexpr std::string_view minus = "−";       // −
constexpr std::string_view dot = "·";         // ·
constexpr std::string_view thin_space = " ";  //

std::string format_name(std::string_view name);
std::string_view format_function_name(std::string_view name);
bool is_single_operand(const Token& token);
std::optional<std::size_t> find_closing_paren(std::span<const Token> tokens,
                                              std::size_t open_position);
std::string_view format_operator(std::string_view symbol);
std::optional<char32_t> find_superscript(char character);
std::string to_utf8(char32_t code_point);
std::optional<std::string> to_subscript(std::string_view digits);

/// Walks the token list once and builds the pretty string.
class FormulaPrinter {
public:
    explicit FormulaPrinter(std::span<const Token> tokens) : m_tokens(tokens) {}

    std::string print_formula() {
        while (m_position < m_tokens.size()) print_token();
        return std::move(m_output);
    }

private:
    /// What was printed last; decides unary minus and spacing.
    enum class Previous { Nothing, Operand, Operator, OpenParen };

    void print_token() {
        const Token& token = token_at(m_position);
        switch (token.kind) {
            case TokenKind::Number:
                append_operand(token.text);
                break;
            case TokenKind::Identifier:
                print_name(token);
                break;
            case TokenKind::LeftParen:
                print_open_paren(")");
                break;
            case TokenKind::RightParen:
                print_close_paren();
                break;
            case TokenKind::Comma:
                append(", ", Previous::OpenParen);
                break;
            case TokenKind::Operator:
                print_operator(token.text);
                break;
            case TokenKind::Unknown:
                append_operand(token.text);
                break;
        }
        ++m_position;
    }

    const Token& token_at(std::size_t i) const { return m_tokens[i]; }

    void append_operand(std::string_view text) { append(text, Previous::Operand); }

    void print_name(const Token& token) {
        const bool is_call = has_token(m_position + 1) &&
                             token_at(m_position + 1).kind == TokenKind::LeftParen &&
                             !math::is_variable(token.text) && !math::is_constant(token.text) &&
                             !math::is_parameter(token.text);
        if (!is_call) {
            append_operand(format_name(token.text));
            return;
        }

        if (m_previous == Previous::Operand) m_output += thin_space;  // 2 sin(x)

        if (token.text == "abs") {
            ++m_position;  // the call's "(" becomes "|"
            m_output += "|";
            m_closing_texts.push_back("|");
            m_previous = Previous::OpenParen;
            return;
        }

        m_output += format_function_name(token.text);
        m_previous = Previous::Operator;

        const bool is_root = token.text == "sqrt" || token.text == "cbrt";
        if (!is_root) return;

        // √x instead of √(x) when the argument is a single symbol.
        if (has_token(m_position + 3) && is_single_operand(token_at(m_position + 2)) &&
            token_at(m_position + 3).kind == TokenKind::RightParen) {
            append_operand(format_name(token_at(m_position + 2).text));
            m_position += 3;
            return;
        }

        // √|x| instead of √(|x|): the bars already group the argument.
        if (has_token(m_position + 3) && token_at(m_position + 2).text == "abs") {
            const auto closing_root_paren = find_closing_paren(m_tokens, m_position + 1);
            const auto closing_abs_paren = find_closing_paren(m_tokens, m_position + 3);
            if (closing_root_paren && closing_abs_paren &&
                *closing_abs_paren + 1 == *closing_root_paren) {
                ++m_position;                    // skip the root's "("
                m_closing_texts.emplace_back();  // ...and print nothing for its ")"
            }
        }
    }

    void print_open_paren(std::string closing_text) {
        m_output += "(";
        m_closing_texts.push_back(std::move(closing_text));
        m_previous = Previous::OpenParen;
    }

    void print_close_paren() {
        if (m_closing_texts.empty()) {
            m_output += ")";
        } else {
            m_output += m_closing_texts.back();
            m_closing_texts.pop_back();
        }
        m_previous = Previous::Operand;
    }

    void append(std::string_view text, Previous appended) {
        m_output += text;
        m_previous = appended;
    }

    void print_operator(std::string_view symbol) {
        const bool is_unary = m_previous != Previous::Operand;

        if (symbol == "^" && !is_in_power_chain() && try_print_superscript()) return;

        if (is_unary && (symbol == "-" || symbol == "+")) {
            append(symbol == "-" ? minus : "+", Previous::Operator);
            return;
        }

        // 2*x → 2x,  2*(x+1) → 2(x+1)
        if (symbol == "*" && m_position > 0 && token_at(m_position - 1).kind == TokenKind::Number &&
            has_token(m_position + 1) &&
            (token_at(m_position + 1).kind == TokenKind::Identifier ||
             token_at(m_position + 1).kind == TokenKind::LeftParen)) {
            return;  // keep m_previous == Previous::Operand so a following function gets a thin
                     // space
        }

        append(format_operator(symbol), Previous::Operator);
    }

    bool has_token(std::size_t i) const { return i < m_tokens.size(); }

    /// True if the `^` at m_position is one of a chain `a^b^c`, which is
    /// a^(b^c). Printed as superscripts, `x^2^3` would read x²³ — x to the
    /// 23rd — so every `^` of the chain is printed as typed.
    bool is_in_power_chain() {
        if (m_last_chain_caret && m_position <= *m_last_chain_caret) return true;
        std::size_t caret = m_position;
        bool is_chain = false;
        while (const auto exponent_end = find_exponent_end(caret)) {
            if (!has_token(*exponent_end + 1) || token_at(*exponent_end + 1).text != "^") break;
            caret = *exponent_end + 1;
            is_chain = true;
        }
        if (is_chain) m_last_chain_caret = caret;
        return is_chain;
    }

    /// Handles the exponent after `^` at m_position. On success prints it as
    /// superscript, advances past it and returns true.
    bool try_print_superscript() {
        std::size_t exponent_start = m_position + 1;
        std::size_t exponent_end = exponent_start;  // inclusive
        if (!has_token(exponent_start)) return false;

        if (token_at(exponent_start).kind == TokenKind::LeftParen) {
            const auto closing_paren = find_closing_paren(m_tokens, exponent_start);
            if (!closing_paren || *closing_paren == exponent_start + 1) return false;
            ++exponent_start;
            exponent_end = *closing_paren - 1;
        } else if (token_at(exponent_start).text == "-" || token_at(exponent_start).text == "+") {
            if (!has_token(exponent_start + 1) || !is_single_operand(token_at(exponent_start + 1)))
                return false;
            exponent_end = exponent_start + 1;
        } else if (!is_single_operand(token_at(exponent_start))) {
            return false;
        }

        std::string exponent_text;
        for (std::size_t i = exponent_start; i <= exponent_end; ++i)
            exponent_text += token_at(i).text;

        const auto superscript = to_superscript(exponent_text);
        if (!superscript) return false;

        m_output += *superscript;
        m_previous = Previous::Operand;
        m_position = (token_at(m_position + 1).kind == TokenKind::LeftParen) ? exponent_end + 1
                                                                             : exponent_end;
        return true;
    }

    /// Index of the last token of the exponent after the `^` at @p caret:
    /// a group `(…)`, a call `sin(…)`, a signed atom `-2` or one token.
    std::optional<std::size_t> find_exponent_end(std::size_t caret) const {
        const std::size_t exponent_start = caret + 1;
        if (!has_token(exponent_start)) return std::nullopt;
        if (token_at(exponent_start).kind == TokenKind::LeftParen)
            return find_closing_paren(m_tokens, exponent_start);
        if (token_at(exponent_start).text == "-" || token_at(exponent_start).text == "+")
            return has_token(exponent_start + 1) ? std::optional(exponent_start + 1) : std::nullopt;
        if (token_at(exponent_start).kind == TokenKind::Identifier &&
            has_token(exponent_start + 1) &&
            token_at(exponent_start + 1).kind == TokenKind::LeftParen) {
            return find_closing_paren(m_tokens, exponent_start + 1);
        }
        return exponent_start;
    }

    std::span<const Token> m_tokens;
    std::size_t m_position = 0;
    std::string m_output;
    std::vector<std::string> m_closing_texts;  ///< what each open "(" prints when closed
    Previous m_previous = Previous::Nothing;
    std::optional<std::size_t>
        m_last_chain_caret;  ///< the last `^` of a chain being printed as typed
};

}  // namespace

std::string to_pretty_math(std::string_view source) {
    const std::vector<Token> tokens = math::tokenize(math::strip_definition_prefix(source));
    return FormulaPrinter(tokens).print_formula();
}

std::optional<std::string> to_superscript(std::string_view text) {
    std::string superscript;
    for (const char character : text) {
        const auto code_point = find_superscript(character);
        if (!code_point) return std::nullopt;
        superscript += to_utf8(*code_point);
    }
    return superscript;
}

std::string to_math_italic(std::string_view name) {
    if (name.size() != 1) return std::string(name);
    const char character = name[0];
    if (character == 'h') return to_utf8(U'ℎ');  // the italic h lives in Letterlike Symbols
    if (character >= 'a' && character <= 'z')
        return to_utf8(U'\U0001D44E' + static_cast<char32_t>(character - 'a'));
    if (character >= 'A' && character <= 'Z')
        return to_utf8(U'\U0001D434' + static_cast<char32_t>(character - 'A'));
    return std::string(name);
}

namespace {

std::string format_name(std::string_view name) {
    if (name == "pi") return "π";   // π
    if (name == "tau") return "τ";  // τ
    // A parameter with a subscript: a1 and a_1 → 𝑎₁; other subscripts stay
    // as typed after the italic letter, a_max → 𝑎_max.
    if (name.size() > 1 && math::is_parameter(name)) {
        const std::string letter = to_math_italic(name.substr(0, 1));
        const std::string_view subscript = name.substr(name[1] == '_' ? 2 : 1);
        if (const auto digits = to_subscript(subscript)) return letter + *digits;
        return letter + "_" + std::string(subscript);
    }
    return to_math_italic(name);
}

/// Display names of functions; anything not listed is shown as typed.
std::string_view format_function_name(std::string_view name) {
    if (name == "sqrt") return "√";  // √
    if (name == "cbrt") return "∛";  // ∛
    if (name == "log" || name == "ln") return "ln";
    if (name == "log10") return "log₁₀";  // log₁₀
    if (name == "log2") return "log₂";    // log₂
    return name;
}

bool is_single_operand(const Token& token) {
    return token.kind == TokenKind::Number ||
           (token.kind == TokenKind::Identifier &&
            (math::is_variable(token.text) || math::is_constant(token.text) ||
             math::is_parameter(token.text)));
}

/// Index of the `)` matching the `(` at @p open_position, or std::nullopt.
std::optional<std::size_t> find_closing_paren(std::span<const Token> tokens,
                                              std::size_t open_position) {
    int depth = 0;
    for (std::size_t i = open_position; i < tokens.size(); ++i) {
        if (tokens[i].kind == TokenKind::LeftParen) ++depth;
        if (tokens[i].kind == TokenKind::RightParen && --depth == 0) return i;
    }
    return std::nullopt;
}

std::string_view format_operator(std::string_view symbol) {
    if (symbol == "+") return " + ";
    if (symbol == "-") return " − ";
    if (symbol == "*") return dot;
    if (symbol == "/") return "/";
    if (symbol == "<=") return " ≤ ";
    if (symbol == ">=") return " ≥ ";
    if (symbol == "!=") return " ≠ ";
    if (symbol == "==") return " = ";
    if (symbol == "<") return " < ";
    if (symbol == ">") return " > ";
    if (symbol == "&&") return " ∧ ";
    if (symbol == "||") return " ∨ ";
    if (symbol == "?") return " ? ";
    if (symbol == ":") return " : ";
    if (symbol == "!") return "¬";
    return symbol;
}

std::optional<char32_t> find_superscript(char character) {
    switch (character) {
        case '0':
            return U'⁰';
        case '1':
            return U'¹';
        case '2':
            return U'²';
        case '3':
            return U'³';
        case '4':
        case '5':
        case '6':
        case '7':
        case '8':
        case '9':
            return static_cast<char32_t>(U'⁴' + (character - '4'));
        case '+':
            return U'⁺';
        case '-':
            return U'⁻';
        case '=':
            return U'⁼';
        case '(':
            return U'⁽';
        case ')':
            return U'⁾';
        case 'n':
            return U'ⁿ';
        case 'i':
            return U'ⁱ';
        case 'x':
            return U'ˣ';
        default:
            return std::nullopt;
    }
}

/// Encodes a Unicode code point as UTF-8.
std::string to_utf8(char32_t code_point) {
    std::string utf8_text;
    if (code_point < 0x80) {
        utf8_text += static_cast<char>(code_point);
    } else if (code_point < 0x800) {
        utf8_text += static_cast<char>(0xC0 | (code_point >> 6));
        utf8_text += static_cast<char>(0x80 | (code_point & 0x3F));
    } else if (code_point < 0x10000) {
        utf8_text += static_cast<char>(0xE0 | (code_point >> 12));
        utf8_text += static_cast<char>(0x80 | ((code_point >> 6) & 0x3F));
        utf8_text += static_cast<char>(0x80 | (code_point & 0x3F));
    } else {
        utf8_text += static_cast<char>(0xF0 | (code_point >> 18));
        utf8_text += static_cast<char>(0x80 | ((code_point >> 12) & 0x3F));
        utf8_text += static_cast<char>(0x80 | ((code_point >> 6) & 0x3F));
        utf8_text += static_cast<char>(0x80 | (code_point & 0x3F));
    }
    return utf8_text;
}

std::optional<std::string> to_subscript(std::string_view digits) {
    if (digits.empty()) return std::nullopt;
    std::string subscript;
    for (const char character : digits) {
        if (character < '0' || character > '9') return std::nullopt;
        subscript += to_utf8(U'₀' + static_cast<char32_t>(character - '0'));
    }
    return subscript;
}

}  // namespace
}  // namespace gc::math
