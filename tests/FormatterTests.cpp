#include "math/Formatter.hpp"

#include <gtest/gtest.h>

// Expected strings use \u escapes so the intent is visible in any editor:
//   \U0001D465 = 𝑥 (math italic x)   − = − (minus)   ² = ²

TEST(Formatter, VariablesBecomeMathItalic) {
    EXPECT_EQ(gc::math::to_pretty_math("x"), "\U0001D465");
}

TEST(Formatter, SimpleExponentsBecomeSuperscripts) {
    EXPECT_EQ(gc::math::to_pretty_math("x^2"), "\U0001D465²");
    EXPECT_EQ(gc::math::to_pretty_math("x^-1"), "\U0001D465⁻¹");
    EXPECT_EQ(gc::math::to_pretty_math("e^(2x)"), "\U0001D452²ˣ");
}

TEST(Formatter, ComplexExponentsFallBackToCaret) {
    EXPECT_EQ(gc::math::to_pretty_math("2^(x/2)"), "2^(\U0001D465/2)");
}

TEST(Formatter, ChainedPowersKeepTheCaret) {
    // x^2^3 is x^(2^3); as superscripts, x²³, it would read x^23.
    EXPECT_EQ(gc::math::to_pretty_math("x^2^3"), "\U0001D465^2^3");
    EXPECT_EQ(gc::math::to_pretty_math("x^(1+1)^3"), "\U0001D465^(1 + 1)^3");
    EXPECT_EQ(gc::math::to_pretty_math("2^x^2 + x^2"), "2^\U0001D465^2 + \U0001D465²");
    EXPECT_EQ(gc::math::to_pretty_math("(x^2)^3"), "(\U0001D465²)³");
}

TEST(Formatter, BinaryMinusIsSpacedUnaryMinusIsNot) {
    EXPECT_EQ(gc::math::to_pretty_math("x-1"), "\U0001D465 − 1");
    EXPECT_EQ(gc::math::to_pretty_math("-x"), "−\U0001D465");
}

TEST(Formatter, MultiplicationByNumberIsImplicitOtherwiseDot) {
    EXPECT_EQ(gc::math::to_pretty_math("2*x"), "2\U0001D465");
    EXPECT_EQ(gc::math::to_pretty_math("x*x"), "\U0001D465·\U0001D465");
}

TEST(Formatter, RootsAndAbsoluteValues) {
    EXPECT_EQ(gc::math::to_pretty_math("sqrt(x)"), "√\U0001D465");
    EXPECT_EQ(gc::math::to_pretty_math("sqrt(x+1)"), "√(\U0001D465 + 1)");
    EXPECT_EQ(gc::math::to_pretty_math("abs(x)"), "|\U0001D465|");
    EXPECT_EQ(gc::math::to_pretty_math("sqrt(abs(x))"), "√|\U0001D465|");
    EXPECT_EQ(gc::math::to_pretty_math("sqrt(abs(x)+1)"), "√(|\U0001D465| + 1)");
}

TEST(Formatter, ConstantsAndFunctionNames) {
    EXPECT_EQ(gc::math::to_pretty_math("pi"), "π");
    EXPECT_EQ(gc::math::to_pretty_math("sin(x)"), "sin(\U0001D465)");
    EXPECT_EQ(gc::math::to_pretty_math("2sin(x)"), "2 sin(\U0001D465)");
    EXPECT_EQ(gc::math::to_pretty_math("log10(x)"), "log₁₀(\U0001D465)");
}

TEST(Formatter, ComparisonsUseMathematicalSymbols) {
    EXPECT_EQ(gc::math::to_pretty_math("x<=1"), "\U0001D465 ≤ 1");
}

TEST(Formatter, DefinitionPrefixIsDropped) {
    EXPECT_EQ(gc::math::to_pretty_math("y = x"), "\U0001D465");
}

TEST(ToSuperscript, RejectsCharactersWithoutSuperscriptForm) {
    EXPECT_EQ(gc::math::to_superscript("12"), "¹²");
    EXPECT_FALSE(gc::math::to_superscript("1.5").has_value());
}

TEST(Formatter, ParametersAreItalicWithSubscripts) {
    EXPECT_EQ(gc::math::to_pretty_math("ax^2"), "\U0001D44E\U0001D465²");
    EXPECT_EQ(gc::math::to_pretty_math("a_1 x"), "\U0001D44E₁\U0001D465");
    EXPECT_EQ(gc::math::to_pretty_math("k2"), "\U0001D458₂");
    EXPECT_EQ(gc::math::to_pretty_math("a(x+1)"), "\U0001D44E(\U0001D465 + 1)");
    EXPECT_EQ(gc::math::to_pretty_math("a sin(x)"), "\U0001D44E\u2009sin(\U0001D465)");
}
