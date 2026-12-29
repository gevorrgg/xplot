#pragma once

/// @file FrameScheduler.hpp
/// @brief Decides when the next frame is worth drawing.

#include <algorithm>
#include <limits>

namespace gc {

/// Draws only when something may have changed, at most 60 times a second.
///
/// A still window needs no frames, and drawing them anyway keeps the GPU from
/// other apps. Input wakes the scheduler; it keeps the full rate for a moment
/// longer, as ImGui takes a few frames to react to a click and as fades and
/// tooltips follow the input with a delay. Animations keep the full rate for
/// as long as they run.
///
/// Times are in seconds from any fixed moment.
class FrameScheduler {
public:
    /// Time between frames at the full rate.
    static constexpr double frame_seconds = 1.0 / 60.0;
    /// Time between frames while only a text cursor blinks.
    static constexpr double blink_seconds = 0.1;
    /// How long the full rate is kept after the last input: longer than a
    /// tooltip's delay, a double click and the sidebar's fades.
    static constexpr double settle_seconds = 1.0;
    /// A frame may start this early. With vsync the previous one returns a
    /// little before or after the 60 Hz mark; waiting for the mark would miss
    /// the screen's next refresh.
    static constexpr double slack_seconds = 0.002;

    /// How often frames are drawn.
    enum class Pace {
        Rest,   ///< nothing moves: no frames
        Blink,  ///< a text cursor blinks: a few frames a second
        Full,   ///< input or an animation
    };

    /// Something changed at @p now: input, the window's size, the theme…
    void wake(double now) { m_awake_until = now + settle_seconds; }

    /// How often to draw at @p now. @p is_animating: something moves by itself;
    /// @p is_blinking: a text cursor is on screen.
    [[nodiscard]] Pace choose_pace(double now, bool is_animating, bool is_blinking) const {
        if (is_animating || now < m_awake_until) return Pace::Full;
        return is_blinking ? Pace::Blink : Pace::Rest;
    }

    /// Seconds to wait before drawing at @p pace; 0 if a frame is due,
    /// infinity if none is needed.
    [[nodiscard]] double until_next_frame(double now, Pace pace) const {
        if (pace == Pace::Rest) return std::numeric_limits<double>::infinity();
        const double next_frame_time = pace == Pace::Full
                                           ? m_next_frame_time
                                           : m_next_frame_time - frame_seconds + blink_seconds;
        return now >= next_frame_time - slack_seconds ? 0.0 : next_frame_time - now;
    }

    /// Call when a frame starts. True if it is the first at the full rate
    /// after a pause: the time since the previous frame is then not a frame
    /// time, and animations must not jump by it.
    bool begin_frame(double now, Pace pace) {
        // Counted from when the frame was due, so that small delays do not
        // add up and lower the rate; from now after a pause, or for a frame
        // drawn ahead of time.
        const bool is_on_time =
            now >= m_next_frame_time - slack_seconds && now < m_next_frame_time + frame_seconds;
        m_next_frame_time = (is_on_time ? m_next_frame_time : now) + frame_seconds;

        const bool has_resumed = pace == Pace::Full && !m_is_running;
        m_is_running = pace == Pace::Full;
        return has_resumed;
    }

    /// No frames for a while, whatever the pace: the window cannot be seen.
    void pause() { m_is_running = false; }

private:
    double m_awake_until = -std::numeric_limits<double>::infinity();
    double m_next_frame_time =
        -std::numeric_limits<double>::infinity();  ///< when a frame is due at the full rate
    bool m_is_running = false;                     ///< the last frame was at the full rate
};

}  // namespace gc
