#include "app/ThemeTransition.hpp"

#include <gtest/gtest.h>

using gc::ThemeTransition;

TEST(ThemeTransition, CircleGrowsSmoothlyToTheFarthestCorner) {
    EXPECT_EQ(ThemeTransition::compute_radius(0.0, 1000.0f), 0.0f);
    EXPECT_FLOAT_EQ(ThemeTransition::compute_radius(0.5, 1000.0f), 500.0f);
    EXPECT_FLOAT_EQ(ThemeTransition::compute_radius(1.0, 1000.0f), 1000.0f);
    EXPECT_FLOAT_EQ(ThemeTransition::compute_radius(2.0, 1000.0f), 1000.0f);  // clamped

    // Eased: slow at both ends, fast in the middle, and never shrinking.
    EXPECT_LT(ThemeTransition::compute_radius(0.1, 1000.0f), 10.0f);
    EXPECT_GT(ThemeTransition::compute_radius(0.9, 1000.0f), 990.0f);
    float previous = 0.0f;
    for (int i = 1; i <= 100; ++i) {
        const float radius = ThemeTransition::compute_radius(i / 100.0, 1000.0f);
        EXPECT_GE(radius, previous);
        previous = radius;
    }
}

TEST(ThemeTransition, StartsOnlyAfterAPicture) {
    ThemeTransition transition;
    EXPECT_FALSE(transition.is_ready());
    transition.start({10.0f, 10.0f}, {800.0f, 600.0f});  // nothing captured: nothing to reveal
    EXPECT_FALSE(transition.is_running());
}
