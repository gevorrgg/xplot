#include "plot/geometry/LineClipping.hpp"
#include "plot/geometry/Mat2.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

using gc::plot::Mat2;
using gc::plot::Vec2d;

namespace {

void expect_matrix_near(const Mat2& actual, const Mat2& expected, double tolerance = 1e-12) {
    EXPECT_NEAR(actual.a, expected.a, tolerance);
    EXPECT_NEAR(actual.b, expected.b, tolerance);
    EXPECT_NEAR(actual.c, expected.c, tolerance);
    EXPECT_NEAR(actual.d, expected.d, tolerance);
}

}  // namespace

TEST(Mat2, ColumnsAreImagesOfTheStandardBasis) {
    const Mat2 matrix = Mat2::from_columns({2.0, 3.0}, {-1.0, 4.0});
    EXPECT_EQ(matrix * Vec2d(1.0, 0.0), Vec2d(2.0, 3.0));
    EXPECT_EQ(matrix * Vec2d(0.0, 1.0), Vec2d(-1.0, 4.0));
    EXPECT_DOUBLE_EQ(matrix.determinant(), 2.0 * 4.0 - (-1.0) * 3.0);
}

TEST(Mat2, RotationTurnsCounterClockwiseAndPreservesArea) {
    const Mat2 quarter = Mat2::rotation(std::numbers::pi / 2.0);
    const Vec2d turned = quarter * Vec2d(1.0, 0.0);
    EXPECT_NEAR(turned.x, 0.0, 1e-15);
    EXPECT_NEAR(turned.y, 1.0, 1e-15);
    EXPECT_NEAR(quarter.determinant(), 1.0, 1e-15);
}

TEST(Mat2, ProductComposesMaps) {
    const Mat2 left_matrix = Mat2::from_columns({1.0, 2.0}, {3.0, 4.0});
    const Mat2 right_matrix = Mat2::from_columns({0.5, -1.0}, {2.0, 1.0});
    const Vec2d input_vector{0.3, -0.7};
    const Vec2d composed = (left_matrix * right_matrix) * input_vector;
    const Vec2d stepwise = left_matrix * (right_matrix * input_vector);
    EXPECT_NEAR(composed.x, stepwise.x, 1e-12);
    EXPECT_NEAR(composed.y, stepwise.y, 1e-12);
}

TEST(PolarDecomposition, RebuildsTheMatrixFromRotationAndStretch) {
    for (const Mat2& matrix : {Mat2::from_columns({1.0, 0.0}, {1.0, 1.0}),    // shear
                               Mat2::from_columns({0.0, 2.0}, {-0.5, 0.0}),   // rotate + stretch
                               Mat2::from_columns({-1.0, 0.1}, {0.2, -3.0}),  // near a half turn
                               Mat2::identity()}) {
        const auto [angle, stretch] = gc::plot::polar_decompose(matrix);
        expect_matrix_near(Mat2::rotation(angle) * stretch, matrix);

        // The stretch is symmetric positive definite: equal off-diagonal
        // entries, positive trace and determinant.
        EXPECT_DOUBLE_EQ(stretch.b, stretch.c);
        EXPECT_GT(stretch.trace(), 0.0);
        EXPECT_GT(stretch.determinant(), 0.0);
        EXPECT_GT(angle, -std::numbers::pi - 1e-12);
        EXPECT_LE(angle, std::numbers::pi + 1e-12);
    }
}

TEST(PolarDecomposition, OfARotationIsThatRotation) {
    const auto [angle, stretch] = gc::plot::polar_decompose(Mat2::rotation(0.8));
    EXPECT_NEAR(angle, 0.8, 1e-12);
    expect_matrix_near(stretch, Mat2::identity());
}

TEST(LineClipping, ClipsALineThroughTheRectangle) {
    const sf::FloatRect rect({0.0f, 0.0f}, {100.0f, 50.0f});

    // Horizontal line y = 10: from x = 0 to x = 100.
    const auto horizontal = gc::plot::clip_line({20.0, 10.0}, {1.0, 0.0}, rect);
    ASSERT_TRUE(horizontal);
    EXPECT_DOUBLE_EQ(horizontal->from, -20.0);
    EXPECT_DOUBLE_EQ(horizontal->to, 80.0);

    // Diagonal through the origin: leaves through the bottom edge y = 50.
    const auto diagonal = gc::plot::clip_line({0.0, 0.0}, {2.0, 2.0}, rect);
    ASSERT_TRUE(diagonal);
    EXPECT_DOUBLE_EQ(diagonal->from, 0.0);
    EXPECT_DOUBLE_EQ(diagonal->to, 25.0);
}

TEST(LineClipping, ReportsLinesThatMissTheRectangle) {
    const sf::FloatRect rect({0.0f, 0.0f}, {100.0f, 50.0f});
    EXPECT_FALSE(gc::plot::clip_line({0.0, 60.0}, {1.0, 0.0}, rect));   // below, parallel
    EXPECT_FALSE(gc::plot::clip_line({200.0, 0.0}, {1.0, 1.0}, rect));  // passes beside it
    EXPECT_FALSE(gc::plot::clip_line({10.0, 10.0}, {0.0, 0.0}, rect));  // not a line
}
