// Windows: DefWindowProc runs a modal loop while the window is resized or
// moved. It still sends the window its messages, so a subclass procedure in
// front of SFML's draws from there.

#include "platform/LiveResize.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>  // first: the other Windows headers need it

#include <commctrl.h>

#include <utility>

namespace gc::platform {
namespace {

/// Identify the subclass and its timer among others of the window.
constexpr UINT_PTR subclass_id = 0x58504C54;  // "XPLT"
constexpr UINT_PTR timer_id = 0x58504C54;
constexpr UINT frame_milliseconds = 16;

}  // namespace

struct LiveResize::Impl {
    HWND window = nullptr;
    std::function<void()> redraw;

    static LRESULT CALLBACK on_message(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
                                       UINT_PTR, DWORD_PTR data) {
        const Impl& live_resize = *reinterpret_cast<const Impl*>(data);
        switch (message) {
            case WM_ENTERSIZEMOVE:
                SetTimer(window, timer_id, frame_milliseconds, nullptr);
                break;
            case WM_EXITSIZEMOVE:
                KillTimer(window, timer_id);
                break;
            case WM_TIMER:
                if (wParam != timer_id) break;
                live_resize.redraw();
                return 0;
            case WM_SIZE: {
                const LRESULT result = DefSubclassProc(window, message, wParam, lParam);
                if (wParam != SIZE_MINIMIZED) live_resize.redraw();
                return result;
            }
            case WM_NCDESTROY:  // closed before this object is gone
                KillTimer(window, timer_id);
                RemoveWindowSubclass(window, &Impl::on_message, subclass_id);
                break;
            default: break;
        }
        return DefSubclassProc(window, message, wParam, lParam);
    }
};

LiveResize::LiveResize(sf::WindowBase& window, std::function<void()> redraw) : m_impl(std::make_unique<Impl>()) {
    m_impl->window = window.getNativeHandle();
    m_impl->redraw = std::move(redraw);
    SetWindowSubclass(m_impl->window, &Impl::on_message, subclass_id,
                      reinterpret_cast<DWORD_PTR>(m_impl.get()));
}

LiveResize::~LiveResize() {
    KillTimer(m_impl->window, timer_id);
    RemoveWindowSubclass(m_impl->window, &Impl::on_message, subclass_id);
}

}  // namespace gc::platform
