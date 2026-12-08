// PinchGestureSource for platforms without native pinch support: reports
// nothing. (On Windows, precision touchpads deliver pinch as Ctrl + wheel,
// which the regular wheel zoom already handles.)

#include "app/PinchGesture.hpp"

namespace gc {

struct PinchGestureSource::Impl {};

PinchGestureSource::PinchGestureSource(sf::WindowBase&) : m_impl(std::make_unique<Impl>()) {}
PinchGestureSource::~PinchGestureSource() = default;

std::vector<Pinch> PinchGestureSource::takePending() { return {}; }

}  // namespace gc
