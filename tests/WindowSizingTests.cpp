#include "platform/WindowSizing.hpp"

#include <gtest/gtest.h>

TEST(WindowSizing, WindowKeepsItsSizeWhereItFits) {
    EXPECT_EQ(gc::platform::fit_to_screen({1360, 860}, {1920, 1040}), sf::Vector2u(1360, 860));
    EXPECT_EQ(gc::platform::fit_to_screen({2720, 1720}, {3840, 2080}), sf::Vector2u(2720, 1720));
}

TEST(WindowSizing, WindowStaysWithinASmallScreen) {
    // 1366 × 768 at 125 %: the scaled window would be wider than the screen.
    const sf::Vector2u size = gc::platform::fit_to_screen({1700, 1075}, {1366, 720});
    EXPECT_LT(size.x, 1366u);
    EXPECT_LT(size.y, 720u);
    EXPECT_GT(size.x, 1200u);
    EXPECT_GT(size.y, 600u);
}

TEST(WindowSizing, UnknownScreenDoesNotShrinkTheWindow) {
    EXPECT_EQ(gc::platform::fit_to_screen({1360, 860}, {0, 0}), sf::Vector2u(1360, 860));
}
