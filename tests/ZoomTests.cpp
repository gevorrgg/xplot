#include "plot/Viewport.hpp"
#include "plot/Zoom.hpp"

#include <gtest/gtest.h>

namespace zoom = gc::plot::zoom;

TEST(Zoom, EqualInputsGiveEqualRatiosAtAnyScale) {
    // Exponential zoom: the same input multiplies the scale by the same
    // factor whether the view is zoomed far out or far in.
    for (const double scale : {1e-3, 1.0, 100.0, 1e6}) {
        const double zoomed = scale * zoom::factor(zoom::kPerWheelNotch);
        EXPECT_NEAR(zoomed / scale, std::exp(zoom::kPerWheelNotch), 1e-12);
    }
}

TEST(Zoom, InAndOutByTheSameAmountReturnsToStart) {
    gc::plot::Viewport viewport;
    viewport.setCanvas({{0.0f, 0.0f}, {800.0f, 600.0f}});
    for (int i = 0; i < 7; ++i) viewport.zoom({200.0f, 100.0f}, zoom::factor(zoom::kPerWheelNotch));
    for (int i = 0; i < 7; ++i) viewport.zoom({200.0f, 100.0f}, zoom::factor(-zoom::kPerWheelNotch));
    viewport.update(10.0);
    EXPECT_NEAR(viewport.scale(), gc::plot::Viewport::kDefaultScale, 1e-9);
}

TEST(Zoom, ScaleGrowsExponentiallyWithTheNumberOfNotches) {
    gc::plot::Viewport viewport;
    viewport.setCanvas({{0.0f, 0.0f}, {800.0f, 600.0f}});
    for (int i = 0; i < 10; ++i) viewport.zoomImmediately({400.0f, 300.0f}, zoom::factor(zoom::kPerWheelNotch));
    EXPECT_NEAR(viewport.scale(),
                gc::plot::Viewport::kDefaultScale * std::exp(10.0 * zoom::kPerWheelNotch), 1e-9);
}
