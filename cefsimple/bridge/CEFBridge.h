#import <Cocoa/Cocoa.h>

// Obj-C bridge to CEF — callable from Swift.
@interface CEFBridge : NSObject

// Initialize CEF with external message loop mode.
// Call once at app startup, after CefApplication is created.
+ (BOOL)initializeWithURL:(NSString*)defaultURL;

// Create a browser that renders into the given parent view.
// Returns immediately; the browser loads asynchronously.
+ (void)createBrowserInView:(NSView*)parentView;

// Must be called periodically to drive the CEF message loop.
// Typically hooked to a timer or display link.
+ (void)doMessageLoopWork;

// Shut down CEF. Call once at app termination.
+ (void)shutdown;

// Close all browser windows (triggers app quit flow).
+ (void)closeAllBrowsers;

// Returns YES if CEF is initialized.
+ (BOOL)isInitialized;

@end
