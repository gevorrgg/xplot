#pragma once

/// @file Assets.hpp
/// @brief Locating the application's data files (fonts, icon).

#include <filesystem>

namespace gc {

/// Returns the `assets` directory. Searched, in order:
///  1. next to the executable, wherever the package put it —
///     `Contents/Resources/assets` in a macOS .app bundle,
///     `assets` beside the .exe on Windows and in the build tree,
///     `share/graphing-calculator/assets` in a Linux install;
///  2. `./assets` in the working directory;
///  3. the source tree the program was built from (development builds).
/// @throws std::runtime_error if none contains the fonts.
[[nodiscard]] std::filesystem::path findAssetsDirectory();

}  // namespace gc
