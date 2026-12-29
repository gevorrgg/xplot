#include "math/Formatter.hpp"

#include "math/Expression.hpp"
#include "math/Tokenizer.hpp"

#include <span>
#include <vector>

namespace gc::math {
namespace {

// Typographic characters (UTF-8).
constexpr std::string_view kMinus = "−";      // −
constexpr std::string_view kDot = "·";        // ·
constexpr std::string_view kThinSpace = " ";  //

/// Encodes a Unicode code point as UTF-8.
std::string utf8(char32_t cp) {
    std::string out;
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
    return out;
}

std::optional<char32_t> superscriptOf(char c) {
    switch (c) {
        case '0': return U'⁰';
        case '1': return U'¹';
        case '2': return U'²';
        case '3': return U'³';
        case '4': case '5': case '6': case '7': case '8': case '9':
            return static_cast<char32_t>(U'⁴' + (c - '4'));
        case '+': return U'⁺';
        case '-': return U'⁻';
        case '=': return U'⁼';
        case '(': return U'⁽';
        case ')': return U'⁾';
        case 'n': return U'ⁿ';
        case 'i': return U'ⁱ';
        case 'x': return U'ˣ';
        default: return std::nullopt;
    }
}

std::string_view binaryOperatorGlyph(std::string_view op) {
    if (op == "+") return " + ";
    if (op == "-") return " − ";
    if (op == "*") return kDot;
    if (op == "/") return "/";
    if (op == "<=") return " ≤ ";
    if (op == ">=") return " ≥ ";
    if (op == "!=") return " ≠ ";
    if (op == "==") return " = ";
    if (op == "<") return " < ";
    if (op == ">") return " > ";
    if (op == "&&") return " ∧ ";
    if (op == "||") return " ∨ ";
    if (op == "?") return " ? ";
    if (op == ":") return " : ";
    if (op == "!") return "¬";
    return op;
}

/// Display names of functions; anything not listed is shown as typed.
std::string_view functionGlyph(std::string_view name) {
    if (name == "sqrt") return "√";   // √
    if (name == "cbrt") return "∛";   // ∛
    if (name == "log" || name == "ln") return "ln";
    if (name == "log10") return "log₁₀";  // log₁₀
    if (name == "log2") return "log₂";         // log₂
    return name;
}

std::optional<std::string> toSubscript(std::string_view digits) {
    if (digits.empty()) return std::nullopt;
    std::string out;
    for (const char c : digits) {
        if (c < '0' || c > '9') return std::nullopt;
        out += utf8(U'₀' + static_cast<char32_t>(c - '0'));
    }
    return out;
}

std::string valueGlyph(std::string_view name) {
    if (name == "pi") return "π";   // π
    if (name == "tau") return "τ";  // τ
    // A parameter with a subscript: a1 and a_1 → 𝑎₁; other subscripts stay
    // as typed after the italic letter, a_max → 𝑎_max.
    if (name.size() > 1 && math::is_parameter(name)) {
        const std::string letter = toMathItalic(name.substr(0, 1));
        const std::string_view subscript = name.substr(name[1] == '_' ? 2 : 1);
        if (const auto digits = toSubscript(subscript)) return letter + *digits;
        return letter + "_" + std::string(subscript);
    }
    return toMathItalic(name);
}

/// Index of the `)` matching the `(` at @p open, or std::nullopt.
std::optional<std::size_t> matchingParen(std::span<const Token> tokens, std::size_t open) {
    int depth = 0;
    for (std::size_t i = open; i < tokens.size(); ++i) {
        if (tokens[i].kind == TokenKind::LeftParen) ++depth;
        if (tokens[i].kind == TokenKind::RightParen && --depth == 0) return i;
    }
    return std::nullopt;
}

bool isAtom(const Token& token) {
    return token.kind == TokenKind::Number ||
           (token.kind == TokenKind::Identifier &&
            (math::is_variable(token.text) || math::is_constant(token.text) ||
             math::is_parameter(token.text)));
}

/// Walks the token list once and builds the pretty string.
class Printer {
public:
    explicit Printer(std::span<const Token> tokens) : m_tokens(tokens) {}

    std::string run() {
        while (m_pos < m_tokens.size()) step();
        return std::move(m_out);
    }

private:
    /// What was printed last; decides unary minus and spacing.
    enum class Last { Nothing, Operand, Operator, OpenParen };

    const Token& at(std::size_t i) const { return m_tokens[i]; }
    bool has(std::size_t i) const { return i < m_tokens.size(); }

    void step() {
        const Token& token = at(m_pos);
        switch (token.kind) {
            case TokenKind::Number: emitOperand(token.text); break;
            case TokenKind::Identifier: identifier(token); break;
            case TokenKind::LeftParen: openParen(")"); break;
            case TokenKind::RightParen: closeParen(); break;
            case TokenKind::Comma: emit(", ", Last::OpenParen); break;
            case TokenKind::Operator: op(token.text); break;
            case TokenKind::Unknown: emitOperand(token.text); break;
        }
        ++m_pos;
    }

    void identifier(const Token& token) {
        const bool isCall = has(m_pos + 1) && at(m_pos + 1).kind == TokenKind::LeftParen &&
                            !math::is_variable(token.text) && !math::is_constant(token.text) &&
                            !math::is_parameter(token.text);
        if (!isCall) {
            emitOperand(valueGlyph(token.text));
            return;
        }

        if (m_last == Last::Operand) m_out += kThinSpace;  // 2 sin(x)

        if (token.text == "abs") {
            ++m_pos;  // the call's "(" becomes "|"
            m_out += "|";
            m_closers.push_back("|");
            m_last = Last::OpenParen;
            return;
        }

        m_out += functionGlyph(token.text);
        m_last = Last::Operator;

        const bool isRoot = token.text == "sqrt" || token.text == "cbrt";
        if (!isRoot) return;

        // √x instead of √(x) when the argument is a single symbol.
        if (has(m_pos + 3) && isAtom(at(m_pos + 2)) && at(m_pos + 3).kind == TokenKind::RightParen) {
            emitOperand(valueGlyph(at(m_pos + 2).text));
            m_pos += 3;
            return;
        }

        // √|x| instead of √(|x|): the bars already group the argument.
        if (has(m_pos + 3) && at(m_pos + 2).text == "abs") {
            const auto rootClose = matchingParen(m_tokens, m_pos + 1);
            const auto absClose = matchingParen(m_tokens, m_pos + 3);
            if (rootClose && absClose && *absClose + 1 == *rootClose) {
                ++m_pos;                   // skip the root's "("
                m_closers.emplace_back();  // ...and print nothing for its ")"
            }
        }
    }

    void openParen(std::string closer) {
        m_out += "(";
        m_closers.push_back(std::move(closer));
        m_last = Last::OpenParen;
    }

    void closeParen() {
        if (m_closers.empty()) {
            m_out += ")";
        } else {
            m_out += m_closers.back();
            m_closers.pop_back();
        }
        m_last = Last::Operand;
    }

    void op(std::string_view text) {
        const bool unary = m_last != Last::Operand;

        if (text == "^" && !isInPowerChain() && trySuperscript()) return;

        if (unary && (text == "-" || text == "+")) {
            emit(text == "-" ? kMinus : "+", Last::Operator);
            return;
        }

        // 2*x → 2x,  2*(x+1) → 2(x+1)
        if (text == "*" && m_pos > 0 && at(m_pos - 1).kind == TokenKind::Number && has(m_pos + 1) &&
            (at(m_pos + 1).kind == TokenKind::Identifier || at(m_pos + 1).kind == TokenKind::LeftParen)) {
            return;  // keep m_last == Operand so a following function gets a thin space
        }

        emit(binaryOperatorGlyph(text), Last::Operator);
    }

    /// Index of the last token of the exponent after the `^` at @p caret:
    /// a group `(…)`, a call `sin(…)`, a signed atom `-2` or one token.
    std::optional<std::size_t> exponentEnd(std::size_t caret) const {
        const std::size_t first = caret + 1;
        if (!has(first)) return std::nullopt;
        if (at(first).kind == TokenKind::LeftParen) return matchingParen(m_tokens, first);
        if (at(first).text == "-" || at(first).text == "+") return has(first + 1) ? std::optional(first + 1) : std::nullopt;
        if (at(first).kind == TokenKind::Identifier && has(first + 1) && at(first + 1).kind == TokenKind::LeftParen) {
            return matchingParen(m_tokens, first + 1);
        }
        return first;
    }

    /// True if the `^` at m_pos is one of a chain `a^b^c`, which is
    /// a^(b^c). Printed as superscripts, `x^2^3` would read x²³ — x to the
    /// 23rd — so every `^` of the chain is printed as typed.
    bool isInPowerChain() {
        if (m_plainCaretsUntil && m_pos <= *m_plainCaretsUntil) return true;
        std::size_t caret = m_pos;
        bool chained = false;
        while (const auto end = exponentEnd(caret)) {
            if (!has(*end + 1) || at(*end + 1).text != "^") break;
            caret = *end + 1;
            chained = true;
        }
        if (chained) m_plainCaretsUntil = caret;
        return chained;
    }

    /// Handles the exponent after `^` at m_pos. On success prints it as
    /// superscript, advances past it and returns true.
    bool trySuperscript() {
        std::size_t first = m_pos + 1;
        std::size_t last = first;  // inclusive
        if (!has(first)) return false;

        if (at(first).kind == TokenKind::LeftParen) {
            const auto close = matchingParen(m_tokens, first);
            if (!close || *close == first + 1) return false;
            ++first;
            last = *close - 1;
        } else if (at(first).text == "-" || at(first).text == "+") {
            if (!has(first + 1) || !isAtom(at(first + 1))) return false;
            last = first + 1;
        } else if (!isAtom(at(first))) {
            return false;
        }

        std::string raw;
        for (std::size_t i = first; i <= last; ++i) raw += at(i).text;

        const auto superscript = toSuperscript(raw);
        if (!superscript) return false;

        m_out += *superscript;
        m_last = Last::Operand;
        m_pos = (at(m_pos + 1).kind == TokenKind::LeftParen) ? last + 1 : last;
        return true;
    }

    void emitOperand(std::string_view text) { emit(text, Last::Operand); }

    void emit(std::string_view text, Last kind) {
        m_out += text;
        m_last = kind;
    }

    std::span<const Token> m_tokens;
    std::size_t m_pos = 0;
    std::string m_out;
    std::vector<std::string> m_closers;  ///< what each open "(" prints when closed
    Last m_last = Last::Nothing;
    std::optional<std::size_t> m_plainCaretsUntil;  ///< the last `^` of a chain being printed as typed
};

}  // namespace

std::string toPrettyMath(std::string_view source) {
    const std::vector<Token> tokens = tokenize(stripDefinitionPrefix(source));
    return Printer(tokens).run();
}

std::optional<std::string> toSuperscript(std::string_view text) {
    std::string out;
    for (const char c : text) {
        const auto cp = superscriptOf(c);
        if (!cp) return std::nullopt;
        out += utf8(*cp);
    }
    return out;
}

std::string toMathItalic(std::string_view name) {
    if (name.size() != 1) return std::string(name);
    const char c = name[0];
    if (c == 'h') return utf8(U'ℎ');  // the italic h lives in Letterlike Symbols
    if (c >= 'a' && c <= 'z') return utf8(U'\U0001D44E' + static_cast<char32_t>(c - 'a'));
    if (c >= 'A' && c <= 'Z') return utf8(U'\U0001D434' + static_cast<char32_t>(c - 'A'));
    return std::string(name);
}

}  // namespace gc::math
