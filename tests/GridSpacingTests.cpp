#include "plot/rendering/GridSpacing.hpp"

#include <gtest/gtest.h>

#include <cmath>

TEST(GridSpacing, StepsFollowTheOneTwoFiveSequence) {
    EXPECT_DOUBLE_EQ(gc::plot::choose_grid_spacing(100.0).major, 1.0);
    EXPECT_DOUBLE_EQ(gc::plot::choose_grid_spacing(50.0).major, 2.0);
    EXPECT_DOUBLE_EQ(gc::plot::choose_grid_spacing(20.0).major, 5.0);
    EXPECT_DOUBLE_EQ(gc::plot::choose_grid_spacing(10.0).major, 10.0);
    EXPECT_NEAR(gc::plot::choose_grid_spacing(1000.0).major, 0.1, 1e-12);
}

TEST(GridSpacing, MajorLinesAreNeverCloserThanRequested) {
    for (double scale = 1e-4; scale < 1e7; scale *= 1.37) {
        SCOPED_TRACE(scale);
        const auto spacing = gc::plot::choose_grid_spacing(scale, 90.0);
        EXPECT_GE(spacing.major * scale, 90.0 - 1e-6);
        EXPECT_LT(spacing.major * scale, 90.0 * 2.5 + 1e-6);
    }
}

TEST(GridSpacing, MinorStepsSubdivideMajorSteps) {
    EXPECT_DOUBLE_EQ(gc::plot::choose_grid_spacing(100.0).minor, 0.2);
    EXPECT_DOUBLE_EQ(gc::plot::choose_grid_spacing(50.0).minor, 0.5);
}

TEST(TickLabel, UsesAsManyDecimalsAsTheStepNeeds) {
    EXPECT_EQ(gc::plot::format_tick_label(3.0, 1.0), "3");
    EXPECT_EQ(gc::plot::format_tick_label(0.30000000000000004, 0.1), "0.3");
    EXPECT_EQ(gc::plot::format_tick_label(-1.5, 0.5), "−1.5");
    EXPECT_EQ(gc::plot::format_tick_label(1e-17, 0.1), "0");
}

TEST(TickLabel, VeryLargeAndSmallStepsUseScientificNotation) {
    EXPECT_EQ(gc::plot::format_tick_label(2e6, 1e6), "2·10⁶");
    EXPECT_EQ(gc::plot::format_tick_label(1e6, 1e6), "10⁶");
    EXPECT_EQ(gc::plot::format_tick_label(-5e-5, 1e-5), "−5·10⁻⁵");
}

TEST(TickLabel, FineGridsFarFromZeroKeepTheDigitsThatDiffer) {
    EXPECT_EQ(gc::plot::format_tick_label(1.00002, 1e-5), "1.00002");
    EXPECT_EQ(gc::plot::format_tick_label(0.99999, 1e-5), "0.99999");
    EXPECT_EQ(gc::plot::format_tick_label(-3.0000004, 2e-7), "−3.0000004");
    EXPECT_EQ(gc::plot::format_tick_label(1.2345e-4, 1e-8), "1.2345·10⁻⁴");
    EXPECT_EQ(gc::plot::format_tick_label(1.00002e10, 1e5), "1.00002·10¹⁰");
}

TEST(TickLabel, RoundingNeverLeavesATenBeforeThePower) {
    EXPECT_EQ(gc::plot::format_tick_label(9.999999999999999e-5, 1e-5), "10⁻⁴");
    EXPECT_EQ(gc::plot::format_tick_label(-9.999999999999999e5, 1e5), "−10⁶");
}

TEST(TickLabel, NeighbouringLabelsDifferAtEveryZoom) {
    for (const double centre : {0.0, 1e-4, 1e-3, 0.5, 1.0, -3.0, 1234.0, 1e6}) {
        for (double scale = 1e-4; scale <= 1e9; scale *= 1.7) {
            const double step = gc::plot::choose_grid_spacing(scale).major;
            const long long middle = std::llround(centre / step);
            for (long long tick_index = middle - 12; tick_index < middle + 12; ++tick_index) {
                EXPECT_NE(
                    gc::plot::format_tick_label(static_cast<double>(tick_index) * step, step),
                    gc::plot::format_tick_label(static_cast<double>(tick_index + 1) * step, step))
                    << "around " << centre << ", step " << step;
            }
        }
    }
}
