#pragma once

/// @file FrameTimer.hpp
/// @brief Steady frame times for animations.

#include <algorithm>
#include <array>
#include <cstddef>
#include <numeric>

namespace gc {

/// Smooths the measured time between frames.
///
/// With vsync the frames reach the screen at an even rate, but the time
/// measured at the start of each frame jitters around it — on macOS it can
/// alternate 4 ms, 12 ms, 4 ms… at 120 Hz. Animations advanced by those raw
/// times move in uneven steps on evenly spaced frames, which looks jerky.
/// The average of the last few frames is the steady rate the screen shows.
class FrameTimer {
public:
    /// Frames averaged over.
    static constexpr std::size_t averaged_frames = 6;
    /// Longer gaps (a stall, a window drag) are not animated through: the
    /// animations continue from where they were.
    static constexpr double max_frame_seconds = 0.1;
    /// ImGui needs time to pass in every frame.
    static constexpr double min_frame_seconds = 1e-4;
    /// What the first frame after a pause counts as: one frame at 60 Hz.
    static constexpr double first_frame = 1.0 / 60.0;

    /// Takes the measured time of one frame in seconds and returns the time
    /// to advance the animations by.
    double smooth(double measured_seconds) {
        if (m_is_resuming) {
            m_is_resuming = false;
            measured_seconds = first_frame;
        }
        measured_seconds = std::clamp(measured_seconds, min_frame_seconds, max_frame_seconds);
        m_frame_durations[m_next_index] = measured_seconds;
        m_next_index = (m_next_index + 1) % averaged_frames;
        m_duration_count = std::min(m_duration_count + 1, averaged_frames);
        return std::accumulate(
                   m_frame_durations.begin(),
                   m_frame_durations.begin() + static_cast<std::ptrdiff_t>(m_duration_count), 0.0) /
               static_cast<double>(m_duration_count);
    }

    /// The next frame is the first after a pause: what was measured before
    /// it, and the pause itself, say nothing about the frame rate.
    void resume() {
        m_next_index = 0;
        m_duration_count = 0;
        m_is_resuming = true;
    }

private:
    std::array<double, averaged_frames> m_frame_durations{};
    std::size_t m_next_index = 0;
    std::size_t m_duration_count = 0;
    bool m_is_resuming = false;
};

}  // namespace gc
