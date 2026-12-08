#include "plot/GridSpacing.hpp"

#include <gtest/gtest.h>

using gc::plot::chooseGridSpacing;
using gc::plot::formatTickLabel;

TEST(GridSpacing, StepsFollowTheOneTwoFiveSequence) {
    EXPECT_DOUBLE_EQ(chooseGridSpacing(100.0).major, 1.0);
    EXPECT_DOUBLE_EQ(chooseGridSpacing(50.0).major, 2.0);
    EXPECT_DOUBLE_EQ(chooseGridSpacing(20.0).major, 5.0);
    EXPECT_DOUBLE_EQ(chooseGridSpacing(10.0).major, 10.0);
    EXPECT_NEAR(chooseGridSpacing(1000.0).major, 0.1, 1e-12);
}

TEST(GridSpacing, MajorLinesAreNeverCloserThanRequested) {
    for (double scale = 1e-4; scale < 1e7; scale *= 1.37) {
        SCOPED_TRACE(scale);
        const auto spacing = chooseGridSpacing(scale, 90.0);
        EXPECT_GE(spacing.major * scale, 90.0 - 1e-6);
        EXPECT_LT(spacing.major * scale, 90.0 * 2.5 + 1e-6);
    }
}

TEST(GridSpacing, MinorStepsSubdivideMajorSteps) {
    EXPECT_DOUBLE_EQ(chooseGridSpacing(100.0).minor, 0.2);
    EXPECT_DOUBLE_EQ(chooseGridSpacing(50.0).minor, 0.5);
}

TEST(TickLabel, UsesAsManyDecimalsAsTheStepNeeds) {
    EXPECT_EQ(formatTickLabel(3.0, 1.0), "3");
    EXPECT_EQ(formatTickLabel(0.30000000000000004, 0.1), "0.3");
    EXPECT_EQ(formatTickLabel(-1.5, 0.5), "−1.5");
    EXPECT_EQ(formatTickLabel(1e-17, 0.1), "0");
}

TEST(TickLabel, VeryLargeAndSmallStepsUseScientificNotation) {
    EXPECT_EQ(formatTickLabel(2e6, 1e6), "2·10⁶");
    EXPECT_EQ(formatTickLabel(1e6, 1e6), "10⁶");
    EXPECT_EQ(formatTickLabel(-5e-5, 1e-5), "−5·10⁻⁵");
}
