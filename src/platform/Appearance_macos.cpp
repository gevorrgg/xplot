// macOS: sidebars are inset, rounded panels the content shows through.

#include "platform/Appearance.hpp"

namespace gc::platform {

bool prefersFloatingSidebar() { return true; }

const char* shortcutModifierName() { return "Cmd"; }

}  // namespace gc::platform
