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
    static constexpr std::size_t kWindow = 6;
    /// Longer gaps (a stall, a window drag) are not animated through: the
    /// animations continue from where they were.
    static constexpr double kMaxGap = 0.1;
    /// ImGui needs time to pass in every frame.
    static constexpr double kMinGap = 1e-4;

    /// Takes the measured time of one frame in seconds and returns the time
    /// to advance the animations by.
    double next(double measured) {
        measured = std::clamp(measured, kMinGap, kMaxGap);
        m_times[m_next] = measured;
        m_next = (m_next + 1) % kWindow;
        m_count = std::min(m_count + 1, kWindow);
        return std::accumulate(m_times.begin(), m_times.begin() + static_cast<std::ptrdiff_t>(m_count), 0.0) /
               static_cast<double>(m_count);
    }

private:
    std::array<double, kWindow> m_times{};
    std::size_t m_next = 0;
    std::size_t m_count = 0;
};

}  // namespace gc
