// Shared by all platforms: stderr first, then the native dialog.

#include "platform/ErrorDialog.hpp"

#include <iostream>

namespace gc::platform {

void showFatalError(std::string_view message) {
    std::cerr << "Fatal error: " << message << '\n';
    detail::showErrorDialog("Graphing Calculator could not start", message);
}

}  // namespace gc::platform
