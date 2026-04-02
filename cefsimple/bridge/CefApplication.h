#import <Cocoa/Cocoa.h>

// NSApplication subclass that implements CEF's CefAppProtocol.
// Must be created before any other NSApp reference.
@interface CefApplication : NSApplication
@end
