#include "math/Tokenizer.hpp"

#include <gtest/gtest.h>

using gc::math::Token;
using gc::math::TokenKind;

TEST(Tokenizer, SplitsNumbersNamesOperatorsAndParentheses) {
    const std::vector<Token> expected{
        {TokenKind::Number, "2"},       {TokenKind::Identifier, "x"}, {TokenKind::Operator, "+"},
        {TokenKind::Identifier, "sin"}, {TokenKind::LeftParen, "("}, {TokenKind::Identifier, "x"},
        {TokenKind::RightParen, ")"},
    };
    EXPECT_EQ(gc::math::tokenize("2x + sin(x)"), expected);
}

TEST(Tokenizer, ReadsDecimalsAndScientificNotationAsOneNumber) {
    EXPECT_EQ(gc::math::tokenize("3.25"), (std::vector<Token>{{TokenKind::Number, "3.25"}}));
    EXPECT_EQ(gc::math::tokenize(".5"), (std::vector<Token>{{TokenKind::Number, ".5"}}));
    EXPECT_EQ(gc::math::tokenize("1e-3"), (std::vector<Token>{{TokenKind::Number, "1e-3"}}));
}

TEST(Tokenizer, KeepsEAsConstantWhenNoExponentDigitsFollow) {
    const std::vector<Token> expected{{TokenKind::Number, "2"}, {TokenKind::Identifier, "e"}};
    EXPECT_EQ(gc::math::tokenize("2e"), expected);
}

TEST(Tokenizer, RecognisesTwoCharacterOperators) {
    const auto tokens = gc::math::tokenize("x<=1");
    ASSERT_EQ(tokens.size(), 3u);
    EXPECT_EQ(tokens[1], (Token{TokenKind::Operator, "<="}));
}

TEST(Tokenizer, KeepsDigitsInsideIdentifiers) {
    EXPECT_EQ(gc::math::tokenize("log10"), (std::vector<Token>{{TokenKind::Identifier, "log10"}}));
}

TEST(Tokenizer, SplitsUnknownLettersIntoOneLetterNames) {
    const std::vector<Token> expected{{TokenKind::Identifier, "a"}, {TokenKind::Identifier, "x"}};
    EXPECT_EQ(gc::math::tokenize("ax"), expected);

    const std::vector<Token> with_pi{
        {TokenKind::Number, "2"}, {TokenKind::Identifier, "k"}, {TokenKind::Identifier, "pi"}};
    EXPECT_EQ(gc::math::tokenize("2kpi"), with_pi);
}

TEST(Tokenizer, LetterWithSubscriptIsOneName) {
    EXPECT_EQ(gc::math::tokenize("a_1"), (std::vector<Token>{{TokenKind::Identifier, "a_1"}}));
    const std::vector<Token> expected{{TokenKind::Identifier, "a1"}, {TokenKind::Identifier, "x"}};
    EXPECT_EQ(gc::math::tokenize("a1x"), expected);
}

TEST(Tokenizer, KeepsUnknownCallsAndFunctionLikeWordsWhole) {
    EXPECT_EQ(gc::math::tokenize("foo(x)")[0], (Token{TokenKind::Identifier, "foo"}));
    EXPECT_EQ(gc::math::tokenize("sinx"), (std::vector<Token>{{TokenKind::Identifier, "sinx"}}));
}

TEST(Tokenizer, ParameterNames) {
    EXPECT_TRUE(gc::math::is_parameter("a"));
    EXPECT_TRUE(gc::math::is_parameter("k2"));
    EXPECT_TRUE(gc::math::is_parameter("v_max"));
    EXPECT_FALSE(gc::math::is_parameter("e"));
    EXPECT_FALSE(gc::math::is_parameter("ab"));
    EXPECT_FALSE(gc::math::is_parameter("a_"));
}
