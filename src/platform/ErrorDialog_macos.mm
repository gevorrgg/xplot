// macOS: NSAlert. Compiled with ARC.

#include "platform/ErrorDialog.hpp"

#import <AppKit/AppKit.h>

#include <string>

namespace gc::platform::detail {
namespace {

NSString* to_ns_string(std::string_view text);

}  // namespace

void show_error_dialog(std::string_view title, std::string_view message) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSAlert* alert = [[NSAlert alloc] init];
        alert.alertStyle = NSAlertStyleCritical;
        alert.messageText = to_ns_string(title);
        alert.informativeText = to_ns_string(message);
        [alert addButtonWithTitle:@"Quit"];
        [NSApp activateIgnoringOtherApps:YES];
        [alert runModal];
    }
}

namespace {

NSString* to_ns_string(std::string_view text) {
    return [[NSString alloc] initWithBytes:text.data()
                                    length:text.size()
                                  encoding:NSUTF8StringEncoding];
}

}  // namespace
}  // namespace gc::platform::detail
