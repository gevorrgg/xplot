#include "app/FrameScheduler.hpp"

#include <gtest/gtest.h>

#include <cmath>

using gc::FrameScheduler;
using Pace = FrameScheduler::Pace;

namespace {

/// Frames drawn from @p start for @p seconds by a loop that looks every
/// @p tick seconds, with no input.
int count_frames(FrameScheduler& scheduler, double start, double seconds, double tick,
                 bool animating, bool blinking) {
    int frames = 0;
    for (int i = 0; i * tick < seconds; ++i) {
        const double now = start + i * tick;
        const Pace pace = scheduler.choose_pace(now, animating, blinking);
        if (scheduler.until_next_frame(now, pace) > 0.0) continue;
        scheduler.begin_frame(now, pace);
        ++frames;
    }
    return frames;
}

}  // namespace

TEST(FrameScheduler, DrawsNothingWhileNothingChanges) {
    FrameScheduler scheduler;
    EXPECT_EQ(count_frames(scheduler, 0.0, 10.0, 0.001, false, false), 0);
    EXPECT_TRUE(std::isinf(scheduler.until_next_frame(10.0, Pace::Rest)));
}

TEST(FrameScheduler, InputIsDrawnAtOnceAndForAMomentAfter) {
    FrameScheduler scheduler;
    scheduler.wake(5.0);
    const Pace pace = scheduler.choose_pace(5.0, false, false);
    EXPECT_EQ(pace, Pace::Full);
    EXPECT_EQ(scheduler.until_next_frame(5.0, pace), 0.0);
    EXPECT_NEAR(count_frames(scheduler, 5.0, 10.0, 0.001, false, false),
                60.0 * FrameScheduler::settle_seconds, 2);
}

TEST(FrameScheduler, AnimationsRunAtSixtyFramesPerSecond) {
    FrameScheduler scheduler;
    EXPECT_NEAR(count_frames(scheduler, 0.0, 10.0, 0.0001, true, false), 600, 2);
}

TEST(FrameScheduler, KeepsTheRateWhenEveryFrameStartsLate) {
    // A loop that looks only every 5 ms is late for most frames.
    FrameScheduler scheduler;
    EXPECT_NEAR(count_frames(scheduler, 0.0, 10.0, 0.005, true, false), 600, 3);
}

TEST(FrameScheduler, DoesNotSkipRefreshesOfASixtyHertzScreen) {
    // With vsync the loop comes back once per refresh, slightly unevenly.
    FrameScheduler scheduler;
    for (int i = 0; i < 600; ++i) {
        const double now = i / 60.0 + (i % 2 == 0 ? 0.0005 : -0.0005);
        ASSERT_EQ(scheduler.until_next_frame(now, Pace::Full), 0.0) << "refresh " << i;
        scheduler.begin_frame(now, Pace::Full);
    }
}

TEST(FrameScheduler, BlinkingTextCursorNeedsFewFrames) {
    FrameScheduler scheduler;
    EXPECT_NEAR(count_frames(scheduler, 0.0, 10.0, 0.001, false, true), 100, 3);
}

TEST(FrameScheduler, ExtraFramesDoNotDelayTheNextOne) {
    // Resizing draws out of turn, as often as the edge moves.
    FrameScheduler scheduler;
    for (int i = 0; i < 100; ++i) scheduler.begin_frame(i * 0.001, Pace::Full);
    EXPECT_LE(scheduler.until_next_frame(0.1, Pace::Full), FrameScheduler::frame_seconds);
}

TEST(FrameScheduler, TellsTheFirstFrameAfterAPause) {
    FrameScheduler scheduler;
    EXPECT_TRUE(scheduler.begin_frame(0.0, Pace::Full));
    EXPECT_FALSE(scheduler.begin_frame(0.02, Pace::Full));
    EXPECT_FALSE(scheduler.begin_frame(1.0, Pace::Blink));
    EXPECT_TRUE(scheduler.begin_frame(1.1, Pace::Full));
    scheduler.pause();
    EXPECT_TRUE(scheduler.begin_frame(9.0, Pace::Full));
}
