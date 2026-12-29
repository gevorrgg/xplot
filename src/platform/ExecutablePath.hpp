#pragma once

/// @file ExecutablePath.hpp
/// @brief Where the running program is, for finding files installed beside it.

#include <filesystem>
#include <optional>

namespace gc::platform {

/// The directory containing the running executable, with symbolic links
/// resolved, or nothing if the OS cannot tell (one implementation per OS).
[[nodiscard]] std::optional<std::filesystem::path> executable_directory();

}  // namespace gc::platform
