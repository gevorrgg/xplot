// Windows: GetModuleFileNameW of the process's own module.

#include "platform/ExecutablePath.hpp"

#include <string>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace gc::platform {

std::optional<std::filesystem::path> executable_directory() {
    std::wstring buffer(MAX_PATH, L'\0');
    // Long paths: grow the buffer until the name fits.
    for (;;) {
        const DWORD length =
            GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0) return std::nullopt;
        if (length < buffer.size()) {
            buffer.resize(length);
            return std::filesystem::path(buffer).parent_path();
        }
        if (buffer.size() >= 32768) return std::nullopt;
        buffer.resize(buffer.size() * 2);
    }
}

}  // namespace gc::platform
