// Windows: a panel docked to the window edge is the norm; the app mode
// (Settings → Personalization → Colors) says light or dark.

#include "platform/Appearance.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>  // first: the other Windows headers need it

#include <dwmapi.h>

namespace gc::platform {
namespace {

/// DWMWA_USE_IMMERSIVE_DARK_MODE, missing from older SDK headers.
constexpr DWORD kUseImmersiveDarkMode = 20;

}  // namespace

bool prefersFloatingSidebar() { return false; }

const char* shortcutModifierName() { return "Ctrl"; }

bool systemPrefersDark() {
    DWORD light_theme_flag = 1;
    DWORD flag_bytes = sizeof(light_theme_flag);
    const LSTATUS status = RegGetValueW(
        HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light_theme_flag, &flag_bytes);
    return status == ERROR_SUCCESS && light_theme_flag == 0;
}

void setDarkTitleBar(sf::WindowBase& window, bool is_dark) {
    const BOOL use_dark_title_bar = is_dark ? TRUE : FALSE;
    DwmSetWindowAttribute(window.getNativeHandle(), kUseImmersiveDarkMode, &use_dark_title_bar,
                          sizeof(use_dark_title_bar));
}

void extendIntoTitleBar(sf::WindowBase&) {}

TitleBar measure_title_bar(const sf::WindowBase&) {
    return {};
}

void dragWindow(sf::WindowBase&) {}

}  // namespace gc::platform
