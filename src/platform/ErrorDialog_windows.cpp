// Windows: MessageBox.

#include "platform/ErrorDialog.hpp"

#include <string>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace gc::platform::detail {
namespace {

std::wstring to_utf16(std::string_view text);

}  // namespace

void show_error_dialog(std::string_view title, std::string_view message) {
    MessageBoxW(nullptr, to_utf16(message).c_str(), to_utf16(title).c_str(), MB_OK | MB_ICONERROR);
}

namespace {

/// UTF-8 → UTF-16 for the wide-character API.
std::wstring to_utf16(std::string_view text) {
    if (text.empty()) return {};
    const int byte_count = static_cast<int>(text.size());
    const int character_count =
        MultiByteToWideChar(CP_UTF8, 0, text.data(), byte_count, nullptr, 0);
    std::wstring utf16_text(static_cast<std::size_t>(character_count), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), byte_count, utf16_text.data(), character_count);
    return utf16_text;
}

}  // namespace
}  // namespace gc::platform::detail
