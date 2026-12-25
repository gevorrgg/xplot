#include "math/Formatter.hpp"

#include <gtest/gtest.h>

using gc::math::toPrettyMath;

// Expected strings use \u escapes so the intent is visible in any editor:
//   \U0001D465 = 𝑥 (math italic x)   − = − (minus)   ² = ²

TEST(Formatter, VariablesBecomeMathItalic) {
    EXPECT_EQ(toPrettyMath("x"), "\U0001D465");
}

TEST(Formatter, SimpleExponentsBecomeSuperscripts) {
    EXPECT_EQ(toPrettyMath("x^2"), "\U0001D465²");
    EXPECT_EQ(toPrettyMath("x^-1"), "\U0001D465⁻¹");
    EXPECT_EQ(toPrettyMath("e^(2x)"), "\U0001D452²ˣ");
}

TEST(Formatter, ComplexExponentsFallBackToCaret) {
    EXPECT_EQ(toPrettyMath("2^(x/2)"), "2^(\U0001D465/2)");
}

TEST(Formatter, ChainedPowersKeepTheCaret) {
    // x^2^3 is x^(2^3); as superscripts, x²³, it would read x^23.
    EXPECT_EQ(toPrettyMath("x^2^3"), "\U0001D465^2^3");
    EXPECT_EQ(toPrettyMath("x^(1+1)^3"), "\U0001D465^(1 + 1)^3");
    EXPECT_EQ(toPrettyMath("2^x^2 + x^2"), "2^\U0001D465^2 + \U0001D465²");
    EXPECT_EQ(toPrettyMath("(x^2)^3"), "(\U0001D465²)³");
}

TEST(Formatter, BinaryMinusIsSpacedUnaryMinusIsNot) {
    EXPECT_EQ(toPrettyMath("x-1"), "\U0001D465 − 1");
    EXPECT_EQ(toPrettyMath("-x"), "−\U0001D465");
}

TEST(Formatter, MultiplicationByNumberIsImplicitOtherwiseDot) {
    EXPECT_EQ(toPrettyMath("2*x"), "2\U0001D465");
    EXPECT_EQ(toPrettyMath("x*x"), "\U0001D465·\U0001D465");
}

TEST(Formatter, RootsAndAbsoluteValues) {
    EXPECT_EQ(toPrettyMath("sqrt(x)"), "√\U0001D465");
    EXPECT_EQ(toPrettyMath("sqrt(x+1)"), "√(\U0001D465 + 1)");
    EXPECT_EQ(toPrettyMath("abs(x)"), "|\U0001D465|");
    EXPECT_EQ(toPrettyMath("sqrt(abs(x))"), "√|\U0001D465|");
    EXPECT_EQ(toPrettyMath("sqrt(abs(x)+1)"), "√(|\U0001D465| + 1)");
}

TEST(Formatter, ConstantsAndFunctionNames) {
    EXPECT_EQ(toPrettyMath("pi"), "π");
    EXPECT_EQ(toPrettyMath("sin(x)"), "sin(\U0001D465)");
    EXPECT_EQ(toPrettyMath("2sin(x)"), "2 sin(\U0001D465)");
    EXPECT_EQ(toPrettyMath("log10(x)"), "log₁₀(\U0001D465)");
}

TEST(Formatter, ComparisonsUseMathematicalSymbols) {
    EXPECT_EQ(toPrettyMath("x<=1"), "\U0001D465 ≤ 1");
}

TEST(Formatter, DefinitionPrefixIsDropped) {
    EXPECT_EQ(toPrettyMath("y = x"), "\U0001D465");
}

TEST(ToSuperscript, RejectsCharactersWithoutSuperscriptForm) {
    EXPECT_EQ(gc::math::toSuperscript("12"), "¹²");
    EXPECT_FALSE(gc::math::toSuperscript("1.5").has_value());
}

TEST(Formatter, ParametersAreItalicWithSubscripts) {
    EXPECT_EQ(toPrettyMath("ax^2"), "\U0001D44E\U0001D465²");
    EXPECT_EQ(toPrettyMath("a_1 x"), "\U0001D44E₁\U0001D465");
    EXPECT_EQ(toPrettyMath("k2"), "\U0001D458₂");
    EXPECT_EQ(toPrettyMath("a(x+1)"), "\U0001D44E(\U0001D465 + 1)");
    EXPECT_EQ(toPrettyMath("a sin(x)"), "\U0001D44E\u2009sin(\U0001D465)");
}
