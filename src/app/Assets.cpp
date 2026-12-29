#include "app/Assets.hpp"

#include "platform/ExecutablePath.hpp"

#include <stdexcept>
#include <vector>

#ifndef GC_ASSETS_DIR
#define GC_ASSETS_DIR "assets"
#endif

namespace gc {
namespace {

bool contains_fonts(const std::filesystem::path& directory);

}  // namespace

std::filesystem::path find_assets_directory() {
    std::vector<std::filesystem::path> candidates;

    if (const auto executable = platform::executable_directory()) {
        candidates.push_back(*executable / ".." / "Resources" / "assets");  // macOS .app
        candidates.push_back(*executable / "assets");                       // Windows, build tree
        candidates.push_back(*executable / ".." / "share" / "xplot" / "assets");  // Linux install
    }
    candidates.push_back(std::filesystem::current_path() / "assets");
    candidates.push_back(GC_ASSETS_DIR);  // the source tree, for development builds

    for (const auto& directory : candidates) {
        if (contains_fonts(directory)) return directory.lexically_normal();
    }

    throw std::runtime_error("The application's data files (fonts) were not found. "
                             "Please reinstall the application.");
}

namespace {

bool contains_fonts(const std::filesystem::path& directory) {
    std::error_code error;
    return std::filesystem::exists(directory / "fonts" / "Inter-Regular.ttf", error);
}

}  // namespace
}  // namespace gc
