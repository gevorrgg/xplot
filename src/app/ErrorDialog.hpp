#pragma once

/// @file ErrorDialog.hpp
/// @brief Reporting fatal errors to a user who started the app by double-click.

#include <string_view>

namespace gc {

/// Shows @p message in a native error dialog (macOS, Windows) and also
/// prints it to stderr. A desktop app launched from Finder or the Start menu
/// has no terminal, so stderr alone would go unseen.
void showFatalError(std::string_view message);

}  // namespace gc
