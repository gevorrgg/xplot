# Patch applied to SFML's sources by FetchContent (see Dependencies.cmake).
#
# sf::WindowBase::getSize() returns a copy of the size that is only updated by
# Resized events. While the user drags a window edge, macOS and Windows hold
# the program in a loop of their own and SFML sends that event at the end, so
# a frame drawn during the drag (platform/LiveResize.hpp) would be laid out
# for the old size. This makes getSize() ask the window itself there.
#
# A minimised window on Windows is 0 x 0; as before, the last real size is
# returned for it. On Linux the events arrive during the drag, and asking the
# X server every time would be slow, so nothing changes.
#
# Run as: cmake -P SfmlLiveWindowSize.cmake   (working directory: SFML source root)

set(file "src/SFML/Window/WindowBase.cpp")
file(READ "${file}" content)

set(original "Vector2u WindowBase::getSize() const\n{\n    return m_size;\n}")
set(patched  "Vector2u WindowBase::getSize() const
{
#if defined(SFML_SYSTEM_MACOS) || defined(SFML_SYSTEM_WINDOWS)
    // patched: the current size, also while the window is being resized
    if (m_impl)
    {
        const Vector2u size = m_impl->getSize();
        if (size.x > 0 && size.y > 0)
            return size;
    }
#endif
    return m_size;
}")

string(FIND "${content}" "${patched}" already_patched)
if(already_patched GREATER -1)
    return()
endif()

string(FIND "${content}" "${original}" position)
if(position EQUAL -1)
    message(FATAL_ERROR "SfmlLiveWindowSize.cmake: pattern not found in ${file}; update the patch for this SFML version.")
endif()

string(REPLACE "${original}" "${patched}" content "${content}")
file(WRITE "${file}" "${content}")
