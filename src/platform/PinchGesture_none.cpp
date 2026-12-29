// Windows and Linux: PinchGestureSource reports nothing. (On Windows, precision touchpads deliver pinch as Ctrl + wheel,
// which the regular wheel zoom already handles; SFML reports no pinch on Linux.)

#include "platform/PinchGesture.hpp"

namespace gc::platform {

struct PinchGestureSource::Impl {};

PinchGestureSource::PinchGestureSource(sf::WindowBase&) : m_impl(std::make_unique<Impl>()) {}
PinchGestureSource::~PinchGestureSource() = default;

std::vector<Pinch> PinchGestureSource::take_pending() {
    return {};
}

}  // namespace gc::platform
