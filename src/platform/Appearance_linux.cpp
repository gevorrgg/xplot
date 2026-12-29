// Linux: a panel docked to the window edge is the norm. The desktop's dark
// preference comes from GNOME's settings (also used by most other desktops'
// GTK integration), read by `gsettings` on a background thread.

#include "platform/Appearance.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>

namespace gc::platform {
namespace {

/// How often the setting is read again.
constexpr std::chrono::seconds poll_interval{2};

std::atomic<bool> g_is_dark{false};

bool query_dark_preference();
std::string run_command(const char* command);
bool contains_dark(const std::string& text);

}  // namespace

bool prefers_floating_sidebar() {
    return false;
}

const char* shortcut_modifier_name() {
    return "Ctrl";
}

bool system_prefers_dark() {
    // Running gsettings takes milliseconds: read it once now, then keep it
    // fresh on a thread of its own so no frame waits for it.
    static std::once_flag polling_started;
    std::call_once(polling_started, [] {
        g_is_dark = query_dark_preference();
        std::thread([] {
            for (;;) {
                std::this_thread::sleep_for(poll_interval);
                g_is_dark = query_dark_preference();
            }
        }).detach();
    });
    return g_is_dark;
}

void set_dark_title_bar(sf::WindowBase&, bool) {
    // The window manager draws the title bar, in the desktop's own theme.
}

void extend_into_title_bar(sf::WindowBase&) {}

TitleBar measure_title_bar(const sf::WindowBase&) {
    return {};
}

void drag_window(sf::WindowBase&) {}

namespace {

bool query_dark_preference() {
    const std::string color_scheme =
        run_command("gsettings get org.gnome.desktop.interface color-scheme 2>/dev/null");
    if (color_scheme.find("prefer-dark") != std::string::npos) return true;
    if (color_scheme.find("prefer-light") != std::string::npos) return false;
    if (contains_dark(
            run_command("gsettings get org.gnome.desktop.interface gtk-theme 2>/dev/null")))
        return true;
    const char* gtk_theme = std::getenv("GTK_THEME");
    return gtk_theme != nullptr && contains_dark(gtk_theme);
}

/// The output of @p command, or empty if it cannot run.
std::string run_command(const char* command) {
    std::string output;
    if (FILE* pipe = popen(command, "r")) {
        std::array<char, 256> buffer{};
        while (fgets(buffer.data(), static_cast<int>(buffer.size()), pipe) != nullptr)
            output += buffer.data();
        pclose(pipe);
    }
    return output;
}

bool contains_dark(const std::string& text) {
    return text.find("dark") != std::string::npos || text.find("Dark") != std::string::npos;
}

}  // namespace
}  // namespace gc::platform
