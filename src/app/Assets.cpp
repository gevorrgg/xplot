#include "app/Assets.hpp"

#include <array>
#include <optional>
#include <stdexcept>
#include <vector>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

#ifndef GC_ASSETS_DIR
#define GC_ASSETS_DIR "assets"
#endif

namespace gc {
namespace {

/// Directory containing the running executable, if the OS can tell.
std::optional<std::filesystem::path> executableDirectory() {
    std::error_code error;
#if defined(_WIN32)
    std::wstring buffer(MAX_PATH, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (length == 0 || length == buffer.size()) return std::nullopt;
    buffer.resize(length);
    return std::filesystem::path(buffer).parent_path();
#elif defined(__APPLE__)
    std::uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::string buffer(size, '\0');
    if (_NSGetExecutablePath(buffer.data(), &size) != 0) return std::nullopt;
    const auto path = std::filesystem::canonical(buffer.c_str(), error);
    return error ? std::nullopt : std::optional(path.parent_path());
#else
    const auto path = std::filesystem::read_symlink("/proc/self/exe", error);
    return error ? std::nullopt : std::optional(path.parent_path());
#endif
}

bool containsFonts(const std::filesystem::path& directory) {
    std::error_code error;
    return std::filesystem::exists(directory / "fonts" / "Inter-Regular.ttf", error);
}

}  // namespace

std::filesystem::path findAssetsDirectory() {
    std::vector<std::filesystem::path> candidates;

    if (const auto exe = executableDirectory()) {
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
