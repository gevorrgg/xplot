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
    static constexpr double kFrameSeconds = 1.0 / 60.0;
    /// Time between frames while only a text cursor blinks.
    static constexpr double kBlinkSeconds = 0.1;
    /// How long the full rate is kept after the last input: longer than a
    /// tooltip's delay, a double click and the sidebar's fades.
    static constexpr double kSettleSeconds = 1.0;
    /// A frame may start this early. With vsync the previous one returns a
    /// little before or after the 60 Hz mark; waiting for the mark would miss
    /// the screen's next refresh.
    static constexpr double kSlackSeconds = 0.002;

    /// How often frames are drawn.
    enum class Pace {
        Rest,   ///< nothing moves: no frames
        Blink,  ///< a text cursor blinks: a few frames a second
        Full,   ///< input or an animation
    };

    /// Something changed at @p now: input, the window's size, the theme…
    void wake(double now) { m_awakeUntil = now + kSettleSeconds; }

    /// How often to draw at @p now. @p animating: something moves by itself;
    /// @p blinking: a text cursor is on screen.
    [[nodiscard]] Pace pace(double now, bool animating, bool blinking) const {
        if (animating || now < m_awakeUntil) return Pace::Full;
        return blinking ? Pace::Blink : Pace::Rest;
    }

    /// Seconds to wait before drawing at @p pace; 0 if a frame is due,
    /// infinity if none is needed.
    [[nodiscard]] double untilNextFrame(double now, Pace pace) const {
        if (pace == Pace::Rest) return std::numeric_limits<double>::infinity();
        const double next = pace == Pace::Full ? m_next : m_next - kFrameSeconds + kBlinkSeconds;
        return now >= next - kSlackSeconds ? 0.0 : next - now;
    }

    /// Call when a frame starts. True if it is the first at the full rate
    /// after a pause: the time since the previous frame is then not a frame
    /// time, and animations must not jump by it.
    bool beginFrame(double now, Pace pace) {
        // Counted from when the frame was due, so that small delays do not
        // add up and lower the rate; from now after a pause, or for a frame
        // drawn ahead of time.
        const bool onTime = now >= m_next - kSlackSeconds && now < m_next + kFrameSeconds;
        m_next = (onTime ? m_next : now) + kFrameSeconds;

        const bool resumed = pace == Pace::Full && !m_running;
        m_running = pace == Pace::Full;
        return resumed;
    }

    /// No frames for a while, whatever the pace: the window cannot be seen.
    void pause() { m_running = false; }

private:
    double m_awakeUntil = -std::numeric_limits<double>::infinity();
    double m_next = -std::numeric_limits<double>::infinity();  ///< when a frame is due at the full rate
    bool m_running = false;                                    ///< the last frame was at the full rate
};

}  // namespace gc
