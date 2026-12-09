#include "math/Tokenizer.hpp"

#include <gtest/gtest.h>

using gc::math::Token;
using gc::math::TokenKind;
using gc::math::tokenize;

TEST(Tokenizer, SplitsNumbersNamesOperatorsAndParentheses) {
    const std::vector<Token> expected{
        {TokenKind::Number, "2"},       {TokenKind::Identifier, "x"}, {TokenKind::Operator, "+"},
        {TokenKind::Identifier, "sin"}, {TokenKind::LeftParen, "("}, {TokenKind::Identifier, "x"},
        {TokenKind::RightParen, ")"},
    };
    EXPECT_EQ(tokenize("2x + sin(x)"), expected);
}

TEST(Tokenizer, ReadsDecimalsAndScientificNotationAsOneNumber) {
    EXPECT_EQ(tokenize("3.25"), (std::vector<Token>{{TokenKind::Number, "3.25"}}));
    EXPECT_EQ(tokenize(".5"), (std::vector<Token>{{TokenKind::Number, ".5"}}));
    EXPECT_EQ(tokenize("1e-3"), (std::vector<Token>{{TokenKind::Number, "1e-3"}}));
}

TEST(Tokenizer, KeepsEAsConstantWhenNoExponentDigitsFollow) {
    const std::vector<Token> expected{{TokenKind::Number, "2"}, {TokenKind::Identifier, "e"}};
    EXPECT_EQ(tokenize("2e"), expected);
}

TEST(Tokenizer, RecognisesTwoCharacterOperators) {
    const auto tokens = tokenize("x<=1");
    ASSERT_EQ(tokens.size(), 3u);
    EXPECT_EQ(tokens[1], (Token{TokenKind::Operator, "<="}));
}

TEST(Tokenizer, KeepsDigitsInsideIdentifiers) {
    EXPECT_EQ(tokenize("log10"), (std::vector<Token>{{TokenKind::Identifier, "log10"}}));
}

TEST(Tokenizer, SplitsUnknownLettersIntoOneLetterNames) {
    const std::vector<Token> expected{{TokenKind::Identifier, "a"}, {TokenKind::Identifier, "x"}};
    EXPECT_EQ(tokenize("ax"), expected);

    const std::vector<Token> withPi{
        {TokenKind::Number, "2"}, {TokenKind::Identifier, "k"}, {TokenKind::Identifier, "pi"}};
    EXPECT_EQ(tokenize("2kpi"), withPi);
}

TEST(Tokenizer, LetterWithSubscriptIsOneName) {
    EXPECT_EQ(tokenize("a_1"), (std::vector<Token>{{TokenKind::Identifier, "a_1"}}));
    const std::vector<Token> expected{{TokenKind::Identifier, "a1"}, {TokenKind::Identifier, "x"}};
    EXPECT_EQ(tokenize("a1x"), expected);
}

TEST(Tokenizer, KeepsUnknownCallsAndFunctionLikeWordsWhole) {
    EXPECT_EQ(tokenize("foo(x)")[0], (Token{TokenKind::Identifier, "foo"}));
    EXPECT_EQ(tokenize("sinx"), (std::vector<Token>{{TokenKind::Identifier, "sinx"}}));
}

TEST(Tokenizer, ParameterNames) {
    EXPECT_TRUE(gc::math::isParameterName("a"));
    EXPECT_TRUE(gc::math::isParameterName("k2"));
    EXPECT_TRUE(gc::math::isParameterName("v_max"));
    EXPECT_FALSE(gc::math::isParameterName("e"));
    EXPECT_FALSE(gc::math::isParameterName("ab"));
    EXPECT_FALSE(gc::math::isParameterName("a_"));
}
