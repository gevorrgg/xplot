#include "plot/curves/FunctionIntersections.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <functional>
#include <numbers>
#include <vector>

using gc::plot::SampleGrid;
using gc::plot::Vec2d;

namespace {

/// Samples @p first_function and @p second_function on [from, to] (one sample per 0.01) and finds
/// where they meet.
std::vector<Vec2d> meet(const std::function<double(double)>& first_function,
                        const std::function<double(double)>& second_function, double from = -5.0,
                        double to = 5.0) {
    const double step = 0.01;
    const SampleGrid grid{from, step, static_cast<std::size_t>(std::round((to - from) / step)) + 1};
    std::vector<double> first_samples(grid.count);
    std::vector<double> second_samples(grid.count);
    for (std::size_t sample_index = 0; sample_index < grid.count; ++sample_index) {
        first_samples[sample_index] = first_function(grid.u(sample_index));
        second_samples[sample_index] = second_function(grid.u(sample_index));
    }
    return gc::plot::find_intersections(grid, first_samples, second_samples, first_function,
                                        second_function);
}

}  // namespace

TEST(Intersections, CrossingLines) {
    const auto points = meet([](double x) { return 2.0 * x + 1.0; }, [](double x) { return 3.0 - x; });
    ASSERT_EQ(points.size(), 1u);
    EXPECT_NEAR(points[0].x, 2.0 / 3.0, 1e-12);
    EXPECT_NEAR(points[0].y, 7.0 / 3.0, 1e-12);
}

TEST(Intersections, ParabolaAndLineMeetTwice) {
    const auto points = meet([](double x) { return x * x; }, [](double x) { return x + 2.0; });
    ASSERT_EQ(points.size(), 2u);
    EXPECT_NEAR(points[0].x, -1.0, 1e-12);
    EXPECT_NEAR(points[1].x, 2.0, 1e-12);
    EXPECT_NEAR(points[1].y, 4.0, 1e-12);
}

TEST(Intersections, SineAndZeroAtEveryMultipleOfPi) {
    const auto points = meet([](double x) { return std::sin(x); }, [](double) { return 0.0; });
    ASSERT_EQ(points.size(), 3u);  // −π, 0, π in [−5, 5]
    EXPECT_NEAR(points[0].x, -std::numbers::pi, 1e-12);
    EXPECT_NEAR(points[1].x, 0.0, 1e-12);
    EXPECT_NEAR(points[2].x, std::numbers::pi, 1e-12);
}

TEST(Intersections, TangentPointsAreFound) {
    // y = x² touches y = 0 without crossing it.
    const auto touch = meet([](double x) { return (x - 0.123) * (x - 0.123); }, [](double) { return 0.0; });
    ASSERT_EQ(touch.size(), 1u);
    EXPECT_NEAR(touch[0].x, 0.123, 1e-6);

    // sin x touches 1 at −3π/2 and π/2 in [−5, 5].
    const auto peaks = meet([](double x) { return std::sin(x); }, [](double) { return 1.0; });
    ASSERT_EQ(peaks.size(), 2u);
    EXPECT_NEAR(peaks[0].x, -1.5 * std::numbers::pi, 1e-6);
    EXPECT_NEAR(peaks[1].x, std::numbers::pi / 2.0, 1e-6);
}

TEST(Intersections, CurvesThatNearlyTouchDoNotMeet) {
    EXPECT_TRUE(meet([](double x) { return x * x + 1e-3; }, [](double) { return 0.0; }).empty());
}

TEST(Intersections, AsymptotesAndJumpsAreNotIntersections) {
    // tan x changes sign across ±π/2 through infinity, not through 0.
    const auto tangent = meet([](double x) { return std::tan(x); }, [](double) { return 0.0; });
    for (const Vec2d point : tangent) EXPECT_NEAR(std::fmod(std::abs(point.x), std::numbers::pi), 0.0, 1e-9);
    EXPECT_EQ(tangent.size(), 3u);

    // 1/x against 0: no intersection at all.
    EXPECT_TRUE(meet([](double x) { return 1.0 / x; }, [](double) { return 0.0; }).empty());

    // floor x jumps over 0.5 at x = 1 without meeting it.
    EXPECT_TRUE(meet([](double x) { return std::floor(x); }, [](double) { return 0.5; }).empty());

    // ... but it does meet x − 0.5 at every half-integer.
    EXPECT_EQ(meet([](double x) { return std::floor(x); }, [](double x) { return x - 0.5; }).size(), 10u);
}

TEST(Intersections, CoincidingCurvesHaveNoIsolatedPoints) {
    EXPECT_TRUE(meet([](double x) { return std::sin(x); }, [](double x) { return std::sin(x); }).empty());
}

TEST(Intersections, MeetingOnTheEdgeOfADomainCounts) {
    // sqrt x is undefined for x < 0; it meets x/2 at 0 and 4.
    const auto points = meet([](double x) { return std::sqrt(x); }, [](double x) { return x / 2.0; });
    ASSERT_EQ(points.size(), 2u);
    EXPECT_NEAR(points[0].x, 0.0, 1e-9);
    EXPECT_NEAR(points[1].x, 4.0, 1e-9);
}
