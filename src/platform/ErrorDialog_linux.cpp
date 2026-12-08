// Linux: no dialog toolkit is linked, so the message goes to stderr only
// (printed by showFatalError) — visible when started from a terminal.

#include "platform/ErrorDialog.hpp"

namespace gc::platform::detail {

void showErrorDialog(std::string_view, std::string_view) {}

}  // namespace gc::platform::detail
