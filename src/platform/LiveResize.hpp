#pragma once

/// @file LiveResize.hpp
/// @brief Keeps the app drawing while the user drags a window edge.

#include <SFML/Window/WindowBase.hpp>

#include <functional>
#include <memory>

namespace gc::platform {

/// Asks for a new frame whenever the window changes size, at once.
///
/// While a window edge is dragged, macOS and Windows run an event loop of
/// their own inside sf::Window::pollEvent(), which does not return until the
/// mouse is released; SFML reports the new size only then. Without new
/// frames the system stretches the last one to the window's size. This
/// listens to the system directly and calls back from inside that loop: on
/// every change of size and, so that animations go on while the mouse rests,
/// about 60 times a second in between.
///
/// On Linux resizing does not block pollEvent(), so the main loop draws every
/// size by itself and the callback is never called.
class LiveResize {
public:
    /// @param window must outlive this object.
    /// @param redraw draws and displays one frame at the window's current
    ///               size. Called on the main thread, usually from inside
    ///               pollEvent(), but also from anything else that resizes
    ///               the window. Must not throw: system code is in between.
    LiveResize(sf::WindowBase& window, std::function<void()> redraw);
    ~LiveResize();

    LiveResize(const LiveResize&) = delete;
    LiveResize& operator=(const LiveResize&) = delete;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

}  // namespace gc::platform
