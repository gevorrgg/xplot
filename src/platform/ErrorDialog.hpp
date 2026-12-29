#pragma once

/// @file ErrorDialog.hpp
/// @brief Reporting fatal errors to a user who started the app by double-click.

#include <string_view>

namespace gc::platform {

/// Prints @p message to stderr and shows it in a native error dialog where
/// the platform has one (macOS, Windows). A desktop app launched from Finder
/// or the Start menu has no terminal, so stderr alone would go unseen.
void show_fatal_error(std::string_view message);

namespace detail {
/// The platform's dialog (one implementation per OS; may do nothing).
void show_error_dialog(std::string_view title, std::string_view message);
}  // namespace detail

}  // namespace gc::platform
