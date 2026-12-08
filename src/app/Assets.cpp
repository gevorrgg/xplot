#include "app/Assets.hpp"

#include "platform/ExecutablePath.hpp"

#include <stdexcept>
#include <vector>

#ifndef GC_ASSETS_DIR
#define GC_ASSETS_DIR "assets"
#endif

namespace gc {
namespace {

bool containsFonts(const std::filesystem::path& directory) {
    std::error_code error;
    return std::filesystem::exists(directory / "fonts" / "Inter-Regular.ttf", error);
}

}  // namespace

std::filesystem::path findAssetsDirectory() {
    std::vector<std::filesystem::path> candidates;

    if (const auto exe = platform::executableDirectory()) {
        candidates.push_back(*exe / ".." / "Resources" / "assets");                     // macOS .app
        candidates.push_back(*exe / "assets");                                          // Windows, build tree
        candidates.push_back(*exe / ".." / "share" / "graphing-calculator" / "assets");  // Linux install
    }
    candidates.push_back(std::filesystem::current_path() / "assets");
    candidates.push_back(GC_ASSETS_DIR);  // the source tree, for development builds

    for (const auto& directory : candidates) {
        if (containsFonts(directory)) return directory.lexically_normal();
    }

    throw std::runtime_error("The application's data files (fonts) were not found. "
                             "Please reinstall the application.");
}

}  // namespace gc
