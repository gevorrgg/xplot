#include "app/FrameTimer.hpp"

#include <gtest/gtest.h>

using gc::FrameTimer;

TEST(FrameTimer, EvensOutAlternatingFrameTimes) {
    FrameTimer timer;
    for (int i = 0; i < 12; ++i) timer.next(i % 2 == 0 ? 0.004 : 0.0125);
    // Six frames: three of each, averaging the display's 120 Hz.
    EXPECT_NEAR(timer.next(0.004), 0.00825, 1e-9);
    EXPECT_NEAR(timer.next(0.0125), 0.00825, 1e-9);
}

TEST(FrameTimer, FirstFrameIsTakenAsMeasured) {
    FrameTimer timer;
    EXPECT_DOUBLE_EQ(timer.next(0.016), 0.016);
}

TEST(FrameTimer, LongStallsAreCapped) {
    FrameTimer timer;
    EXPECT_DOUBLE_EQ(timer.next(2.0), FrameTimer::kMaxGap);
    EXPECT_GT(FrameTimer().next(0.0), 0.0);
}

TEST(FrameTimer, AnimationsDoNotJumpAfterAPause) {
    FrameTimer timer;
    for (int i = 0; i < 6; ++i) timer.next(0.1);  // the slow frames of a blinking cursor
    timer.resume();
    EXPECT_DOUBLE_EQ(timer.next(20.0), FrameTimer::kFirstFrame);
    EXPECT_NEAR(timer.next(0.016), 0.0163, 1e-3);
}
