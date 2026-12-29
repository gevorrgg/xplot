#include "math/Expression.hpp"
#include "math/ExpressionPool.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <numbers>

using gc::math::Expression;

namespace {

constexpr double tolerance = 1e-9;

/// Compiles @p source (which must be valid) and evaluates it at @p x.
double eval(std::string_view source, double x) {
    auto expression = Expression::compile(source);
    if (!expression) {
        ADD_FAILURE() << source << ": " << expression.error();
        return std::nan("");
    }
    return (*expression)(x);
}

}  // namespace

TEST(Expression, BasicArithmeticAndPowers) {
    EXPECT_NEAR(eval("x^2", 3.0), 9.0, tolerance);
    EXPECT_NEAR(eval("1 + 2 * x", 4.0), 9.0, tolerance);
    EXPECT_NEAR(eval("(x + 1) / 2", 3.0), 2.0, tolerance);
}

TEST(Expression, UnaryMinusBindsWeakerThanPower) {
    EXPECT_NEAR(eval("-x^2", 2.0), -4.0, tolerance);
}

TEST(Expression, BuiltInAndExtraFunctions) {
    EXPECT_NEAR(eval("sin(pi/2)", 0.0), 1.0, tolerance);
    EXPECT_NEAR(eval("log10(x)", 100.0), 2.0, tolerance);
    EXPECT_NEAR(eval("ln(e)", 0.0), 1.0, tolerance);
    EXPECT_NEAR(eval("cbrt(x)", 27.0), 3.0, tolerance);
    EXPECT_NEAR(eval("floor(x)", 2.7), 2.0, tolerance);
    EXPECT_NEAR(eval("cot(x)", std::numbers::pi / 4), 1.0, tolerance);
    EXPECT_NEAR(eval("tau", 0.0), 2.0 * std::numbers::pi, tolerance);
}

TEST(Expression, ImplicitMultiplication) {
    EXPECT_NEAR(eval("2x", 3.0), 6.0, tolerance);
    EXPECT_NEAR(eval("3(x + 1)", 1.0), 6.0, tolerance);
    EXPECT_NEAR(eval("(x - 1)(x + 1)", 3.0), 8.0, tolerance);
    EXPECT_NEAR(eval("2pi", 0.0), 2.0 * std::numbers::pi, tolerance);
    EXPECT_NEAR(eval("2sin(x)", std::numbers::pi / 2), 2.0, tolerance);
    EXPECT_NEAR(eval("x(x + 1)", 2.0), 6.0, tolerance);
}

TEST(Expression, ScientificNotationIsNotMultiplicationByE) {
    EXPECT_NEAR(eval("1e3", 0.0), 1000.0, tolerance);
    EXPECT_NEAR(eval("2e", 0.0), 2.0 * std::numbers::e, tolerance);
}

TEST(Expression, AcceptsDefinitionPrefixes) {
    EXPECT_NEAR(eval("y = x + 1", 1.0), 2.0, tolerance);
    EXPECT_NEAR(eval("f(x) = 2x", 2.0), 4.0, tolerance);
}

TEST(Expression, ComparisonsAreNotMistakenForDefinitions) {
    EXPECT_NEAR(eval("x <= 1", 0.0), 1.0, tolerance);
    EXPECT_NEAR(eval("x == 2", 2.0), 1.0, tolerance);
}

TEST(Expression, ReadmeExamplesWork) {
    EXPECT_NEAR(eval("x > 0 ? ln(x) : 0", std::numbers::e), 1.0, tolerance);
    EXPECT_NEAR(eval("x > 0 ? ln(x) : 0", -1.0), 0.0, tolerance);
    EXPECT_NEAR(eval("x sin(x)", std::numbers::pi / 2), std::numbers::pi / 2, tolerance);
    EXPECT_NEAR(eval("min(x, 2, 3)", 5.0), 2.0, tolerance);
    EXPECT_NEAR(eval("y = 3cos(2x)/x", std::numbers::pi), 3.0 / std::numbers::pi, tolerance);
}

TEST(Expression, ChainedPowersAreEvaluatedFromTheRight) {
    // x^2^3 = x^(2^3) = x⁸, as in written math.
    EXPECT_NEAR(eval("x^2^3", 2.0), 256.0, tolerance);
}

TEST(StripDefinitionPrefix, KeepsEquationsWithBuiltInsOnTheLeft) {
    using gc::math::strip_definition_prefix;
    EXPECT_EQ(strip_definition_prefix("f(x) = 2x"), " 2x");
    EXPECT_EQ(strip_definition_prefix("sin(x) = 0.5"), "sin(x) = 0.5");
    EXPECT_EQ(strip_definition_prefix("x(x) = 2"), "x(x) = 2");
}

TEST(Expression, UndefinedPointsGiveNanOrInfinityNotExceptions) {
    EXPECT_TRUE(std::isnan(eval("sqrt(x)", -1.0)));
    EXPECT_FALSE(std::isfinite(eval("1/x", 0.0)));
}

class ExpressionSyntaxError : public testing::TestWithParam<const char*> {};

TEST_P(ExpressionSyntaxError, IsReportedWithAMessage) {
    const auto result = Expression::compile(GetParam());
    ASSERT_FALSE(result.has_value());
    EXPECT_FALSE(result.error().empty());
}

INSTANTIATE_TEST_SUITE_P(InvalidInputs, ExpressionSyntaxError,
                         testing::Values("x +", "sin(x", "foo(x)", "sinx", "y + 1", "", "2 3"));

TEST(Expression, StaysValidAfterBeingMoved) {
    auto compiled = Expression::compile("x + 1");
    ASSERT_TRUE(compiled.has_value());
    const Expression moved = std::move(*compiled);
    EXPECT_NEAR(moved(1.0), 2.0, tolerance);
}

TEST(ToParserSyntax, MakesImplicitMultiplicationExplicit) {
    EXPECT_EQ(gc::math::to_parser_syntax("2x"), "2*x");
    EXPECT_EQ(gc::math::to_parser_syntax("y = 3(x+1)"), "3*(x+1)");
    EXPECT_EQ(gc::math::to_parser_syntax("sin(x)cos(x)"), "sin(x)*cos(x)");
}

TEST(EvaluateConstant, AcceptsNumbersAndConstantExpressions) {
    EXPECT_DOUBLE_EQ(gc::math::evaluate_constant("30").value(), 30.0);
    EXPECT_DOUBLE_EQ(gc::math::evaluate_constant("-45.5").value(), -45.5);
    EXPECT_NEAR(gc::math::evaluate_constant("pi/6").value(), std::numbers::pi / 6.0, 1e-15);
    EXPECT_NEAR(gc::math::evaluate_constant("2pi/3").value(), 2.0 * std::numbers::pi / 3.0, 1e-15);
    EXPECT_NEAR(gc::math::evaluate_constant("sqrt(2)/2").value(), std::sqrt(2.0) / 2.0, 1e-15);
}

TEST(EvaluateConstant, RejectsFunctionsOfXAndBadInput) {
    EXPECT_FALSE(gc::math::evaluate_constant("x + 1"));
    EXPECT_FALSE(gc::math::evaluate_constant("1/0"));
    EXPECT_FALSE(gc::math::evaluate_constant("2 +"));
    EXPECT_FALSE(gc::math::evaluate_constant(""));
}

TEST(ExpressionParameters, OtherLettersAreParametersStartingAtOne) {
    auto expression = Expression::compile("a x^2 + b");
    ASSERT_TRUE(expression) << expression.error();
    ASSERT_EQ(expression->parameters().size(), 2u);
    EXPECT_EQ(expression->parameters()[0], "a");
    EXPECT_EQ(expression->parameters()[1], "b");
    EXPECT_NEAR((*expression)(2.0), 5.0, tolerance);

    expression->set_parameter(0, 3.0);
    EXPECT_NEAR((*expression)(2.0), 13.0, tolerance);
    EXPECT_NEAR(expression->clone()(2.0), 13.0, tolerance);  // a copy keeps the values
}

TEST(ExpressionParameters, ImplicitProductsWithParameters) {
    auto expression = Expression::compile("k(x+1) + 2k_1x");
    ASSERT_TRUE(expression) << expression.error();
    expression->set_parameter(0, 2.0);  // k
    expression->set_parameter(1, 5.0);  // k_1
    EXPECT_NEAR((*expression)(1.0), 2.0 * 2.0 + 2.0 * 5.0 * 1.0, tolerance);
}

TEST(ExpressionParameters, TheVariableCanBeT) {
    auto expression = Expression::compile("r cos(t)", "t");
    ASSERT_TRUE(expression) << expression.error();
    ASSERT_EQ(expression->parameters().size(), 1u);
    EXPECT_NEAR((*expression)(0.0), 1.0, tolerance);
    EXPECT_FALSE(Expression::compile("x + t", "t"));  // x is never a parameter
}

TEST(ExpressionParameters, PoolGivesCopiesTheLatestValues) {
    auto expression = Expression::compile("a x");
    ASSERT_TRUE(expression);
    gc::math::ExpressionPool pool(*expression);
    {
        const auto lease = pool.acquire();
        EXPECT_NEAR(lease(3.0), 3.0, tolerance);
    }
    const std::array values{2.0};
    pool.set_parameters(values);
    const auto lease = pool.acquire();
    EXPECT_NEAR(lease(3.0), 6.0, tolerance);
}

TEST(EvaluateConstant, RejectsParameters) {
    const auto result = gc::math::evaluate_constant("2a");
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error(), "Unknown name 'a'");
}

TEST(SplitPair, FindsTheTwoPartsOfAParametricCurve) {
    const auto pair = gc::math::split_coordinates(" (cos(t), sin(2t)) ");
    ASSERT_TRUE(pair);
    EXPECT_EQ(pair->first, "cos(t)");
    EXPECT_EQ(pair->second, " sin(2t)");
}

TEST(SplitPair, IgnoresOtherCommas) {
    EXPECT_FALSE(gc::math::split_coordinates("max(1, x)"));
    EXPECT_FALSE(gc::math::split_coordinates("(1, 2) + (3, 4)"));
    EXPECT_FALSE(gc::math::split_coordinates("((1, 2))"));
    EXPECT_FALSE(gc::math::split_coordinates("(1, 2, 3)"));
    EXPECT_FALSE(gc::math::split_coordinates("(x + 1)"));
}

TEST(ExpressionOfXY, EvaluatesAtAPoint) {
    auto expression = Expression::compile_of_xy("x^2 + y^2 - r");
    ASSERT_TRUE(expression) << expression.error();
    ASSERT_EQ(expression->parameters().size(), 1u);  // r
    EXPECT_NEAR((*expression)(3.0, 4.0), 24.0, tolerance);
    EXPECT_NEAR(expression->clone()(1.0, 1.0), 1.0, tolerance);
}

TEST(SplitEquation, FindsTheSidesButNotComparisons) {
    const auto sides = gc::math::split_equation("x^2 + y^2 = 1");
    ASSERT_TRUE(sides);
    EXPECT_EQ(sides->first, "x^2 + y^2 ");
    EXPECT_EQ(sides->second, " 1");
    EXPECT_FALSE(gc::math::split_equation("x <= 1"));
    EXPECT_FALSE(gc::math::split_equation("x == 1 ? 1 : 0"));
    EXPECT_FALSE(gc::math::split_equation("x = y = 1"));
}
