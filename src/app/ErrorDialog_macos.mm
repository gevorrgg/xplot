// macOS: NSAlert. Compiled with ARC.

#include "app/ErrorDialog.hpp"

#import <AppKit/AppKit.h>

#include <iostream>
#include <string>

namespace gc {

void showFatalError(std::string_view message) {
    std::cerr << "Fatal error: " << message << '\n';

    @autoreleasepool {
        [NSApplication sharedApplication];
        NSAlert* alert = [[NSAlert alloc] init];
        alert.alertStyle = NSAlertStyleCritical;
        alert.messageText = @"Graphing Calculator could not start";
        alert.informativeText = [NSString stringWithUTF8String:std::string(message).c_str()];
        [alert addButtonWithTitle:@"Quit"];
        [NSApp activateIgnoringOtherApps:YES];
        [alert runModal];
    }
}

}  // namespace gc
