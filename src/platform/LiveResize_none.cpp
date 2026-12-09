// Linux: resizing a window does not block the event loop, so there is nothing to do.

#include "platform/LiveResize.hpp"

namespace gc::platform {

struct LiveResize::Impl {};

LiveResize::LiveResize(sf::WindowBase&, std::function<void()>) {}
LiveResize::~LiveResize() = default;

}  // namespace gc::platform
