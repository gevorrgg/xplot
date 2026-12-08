// Windows: MessageBox. Other platforms: stderr only.

#include "app/ErrorDialog.hpp"

#include <iostream>
#include <string>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace gc {

void showFatalError(std::string_view message) {
    std::cerr << "Fatal error: " << message << '\n';

#ifdef _WIN32
    // Convert UTF-8 to UTF-16 for the wide-character API.
    const std::string text(message);
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, wide.data(), length);
    MessageBoxW(nullptr, wide.c_str(), L"Graphing Calculator could not start", MB_OK | MB_ICONERROR);
#endif
}

}  // namespace gc
