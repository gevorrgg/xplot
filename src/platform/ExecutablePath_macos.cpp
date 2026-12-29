// macOS: _NSGetExecutablePath, then resolve links.

#include "platform/ExecutablePath.hpp"

#include <mach-o/dyld.h>

#include <cstdint>
#include <string>

namespace gc::platform {

std::optional<std::filesystem::path> executable_directory() {
    std::uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::string buffer(size, '\0');
    if (_NSGetExecutablePath(buffer.data(), &size) != 0) return std::nullopt;

    std::error_code error;
    const auto path = std::filesystem::canonical(buffer.c_str(), error);
    return error ? std::nullopt : std::optional(path.parent_path());
}

}  // namespace gc::platform
