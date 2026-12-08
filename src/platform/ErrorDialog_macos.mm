// macOS: NSAlert. Compiled with ARC.

#include "platform/ErrorDialog.hpp"

#import <AppKit/AppKit.h>

#include <string>

namespace gc::platform::detail {
namespace {

NSString* toNSString(std::string_view text) {
    return [[NSString alloc] initWithBytes:text.data() length:text.size() encoding:NSUTF8StringEncoding];
}

}  // namespace

void showErrorDialog(std::string_view title, std::string_view message) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSAlert* alert = [[NSAlert alloc] init];
        alert.alertStyle = NSAlertStyleCritical;
        alert.messageText = toNSString(title);
        alert.informativeText = toNSString(message);
        [alert addButtonWithTitle:@"Quit"];
        [NSApp activateIgnoringOtherApps:YES];
        [alert runModal];
    }
}

}  // namespace gc::platform::detail
