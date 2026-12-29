// Shared by all platforms: stderr first, then the native dialog.

#include "platform/ErrorDialog.hpp"

#include <iostream>

namespace gc::platform {

void show_fatal_error(std::string_view message) {
    std::cerr << "Fatal error: " << message << '\n';
    detail::show_error_dialog("XPlot could not start", message);
}

}  // namespace gc::platform
