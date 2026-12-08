#pragma once

/// @file Appearance.hpp
/// @brief Look-and-feel choices that follow the platform's conventions.

namespace gc::platform {

/// True where a sidebar should float over the content as a rounded island
/// (macOS since Big Sur, and especially Tahoe), false where it is docked to
/// the window edge (Windows, Linux desktops). One implementation per OS.
[[nodiscard]] bool prefersFloatingSidebar();

/// How the platform names the key that goes with letters in shortcuts:
/// "Cmd" on macOS, "Ctrl" elsewhere — for hints such as "Cmd+B".
[[nodiscard]] const char* shortcutModifierName();

}  // namespace gc::platform
