#include "plot/view/Viewport.hpp"
#include "plot/view/Zoom.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>

namespace zoom = gc::plot::zoom;

TEST(Zoom, EqualInputsGiveEqualRatiosAtAnyScale) {
    // Exponential zoom: the same input multiplies the scale by the same
    // factor whether the view is zoomed far out or far in.
    for (const double scale : {1e-3, 1.0, 100.0, 1e6}) {
        const double zoomed = scale * zoom::compute_factor(zoom::exponent_per_wheel_notch);
        EXPECT_NEAR(zoomed / scale, std::exp(zoom::exponent_per_wheel_notch), 1e-12);
    }
}

TEST(Zoom, InAndOutByTheSameAmountReturnsToStart) {
    gc::plot::Viewport viewport;
    viewport.set_canvas({{0.0f, 0.0f}, {800.0f, 600.0f}});
    for (int i = 0; i < 7; ++i)
        viewport.zoom({200.0f, 100.0f}, zoom::compute_factor(zoom::exponent_per_wheel_notch));
    for (int i = 0; i < 7; ++i)
        viewport.zoom({200.0f, 100.0f}, zoom::compute_factor(-zoom::exponent_per_wheel_notch));
    viewport.update(10.0);
    EXPECT_NEAR(viewport.scale().x, gc::plot::Viewport::default_logical_scale, 1e-9);
    EXPECT_NEAR(viewport.scale().y, gc::plot::Viewport::default_logical_scale, 1e-9);
}

TEST(Zoom, ScaleGrowsExponentiallyWithTheNumberOfNotches) {
    gc::plot::Viewport viewport;
    viewport.set_canvas({{0.0f, 0.0f}, {800.0f, 600.0f}});
    for (int i = 0; i < 10; ++i)
        viewport.zoom_immediately({400.0f, 300.0f},
                                  zoom::compute_factor(zoom::exponent_per_wheel_notch));
    EXPECT_NEAR(
        viewport.scale().x,
        gc::plot::Viewport::default_logical_scale * std::exp(10.0 * zoom::exponent_per_wheel_notch),
        1e-9);
    EXPECT_NEAR(
        viewport.scale().y,
        gc::plot::Viewport::default_logical_scale * std::exp(10.0 * zoom::exponent_per_wheel_notch),
        1e-9);
}

TEST(PinchFactors, SpreadingSidewaysZoomsOnlyX) {
    // Fingers level, moving apart horizontally; a little vertical wobble.
    const gc::plot::Vec2d factors = zoom::compute_pinch_factors({60.0, 2.0}, {70.0, 2.5});
    EXPECT_NEAR(factors.x, (70.0 + zoom::finger_softening) / (60.0 + zoom::finger_softening),
                1e-12);
    EXPECT_DOUBLE_EQ(factors.y, 1.0);
}

TEST(PinchFactors, SpreadingUpAndDownZoomsOnlyY) {
    const gc::plot::Vec2d factors = zoom::compute_pinch_factors({-1.0, 50.0}, {-1.5, 40.0});
    EXPECT_DOUBLE_EQ(factors.x, 1.0);
    EXPECT_LT(factors.y, 1.0);
}

TEST(PinchFactors, ThumbAndIndexSpreadingSidewaysIsStillX) {
    // The fingers lie on a diagonal, but only their horizontal distance
    // grows: the grip does not matter, the motion does.
    const gc::plot::Vec2d factors = zoom::compute_pinch_factors({40.0, 40.0}, {55.0, 41.0});
    EXPECT_GT(factors.x, 1.2);
    EXPECT_DOUBLE_EQ(factors.y, 1.0);
}

TEST(PinchFactors, DiagonalPinchZoomsBothAxesEqually) {
    const gc::plot::Vec2d factors = zoom::compute_pinch_factors({40.0, -40.0}, {44.0, -44.0});
    EXPECT_GT(factors.x, 1.0);
    EXPECT_DOUBLE_EQ(factors.x, factors.y);
}

TEST(PinchFactors, OnlyTheSizeOfTheOffsetMatters) {
    // Which finger is "first" flips the signs; the zoom must not change.
    const gc::plot::Vec2d original_factors =
        zoom::compute_pinch_factors({30.0, 20.0}, {36.0, 25.0});
    const gc::plot::Vec2d reversed_factors =
        zoom::compute_pinch_factors({-30.0, -20.0}, {-36.0, -25.0});
    EXPECT_DOUBLE_EQ(original_factors.x, reversed_factors.x);
    EXPECT_DOUBLE_EQ(original_factors.y, reversed_factors.y);
}

TEST(PinchFactors, NoMovementNoZoom) {
    const gc::plot::Vec2d factors = zoom::compute_pinch_factors({30.0, 10.0}, {30.0, 10.0});
    EXPECT_DOUBLE_EQ(factors.x, 1.0);
    EXPECT_DOUBLE_EQ(factors.y, 1.0);
}

TEST(PinchFactors, FollowerAxisFadesInContinuously) {
    // As the vertical spread grows relative to the horizontal one, the Y
    // factor rises smoothly from 1, never jumping.
    double previous = 1.0;
    for (int i = 0; i <= 200; ++i) {
        const double dy = 10.0 * i / 200.0;
        const gc::plot::Vec2d factors =
            zoom::compute_pinch_factors({40.0, 40.0}, {50.0, 40.0 + dy});
        EXPECT_GE(factors.y, previous - 1e-12);
        EXPECT_LE(factors.y - previous, 0.01);
        previous = factors.y;
    }
}

TEST(PinchFactors, AStepIsLimited) {
    const gc::plot::Vec2d factors = zoom::compute_pinch_factors({0.0, 0.0}, {400.0, 0.0});
    EXPECT_DOUBLE_EQ(factors.x, zoom::max_pinch_step);
}
