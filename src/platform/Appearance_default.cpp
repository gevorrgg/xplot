// Windows and Linux: a panel docked to the window edge is the norm.

#include "platform/Appearance.hpp"

namespace gc::platform {

bool prefersFloatingSidebar() { return false; }

}  // namespace gc::platform
