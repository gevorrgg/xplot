// Linux: the /proc/self/exe link.

#include "platform/ExecutablePath.hpp"

namespace gc::platform {

std::optional<std::filesystem::path> executable_directory() {
    std::error_code error;
    const auto path = std::filesystem::read_symlink("/proc/self/exe", error);
    return error ? std::nullopt : std::optional(path.parent_path());
}

}  // namespace gc::platform
