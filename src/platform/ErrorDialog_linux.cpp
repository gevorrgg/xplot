// Linux: no dialog toolkit is linked, so the message goes to stderr only
// (printed by show_fatal_error) — visible when started from a terminal.

#include "platform/ErrorDialog.hpp"

namespace gc::platform::detail {

void show_error_dialog(std::string_view, std::string_view) {}

}  // namespace gc::platform::detail
