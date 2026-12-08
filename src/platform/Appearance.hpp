#pragma once

/// @file Appearance.hpp
/// @brief Look-and-feel choices that follow the platform's conventions.

namespace gc::platform {

/// True where a sidebar should float over the content as a rounded island
/// (macOS since Big Sur, and especially Tahoe), false where it is docked to
/// the window edge (Windows, Linux desktops). One implementation per OS.
[[nodiscard]] bool prefersFloatingSidebar();

}  // namespace gc::platform
