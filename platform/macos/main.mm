#import <Cocoa/Cocoa.h>
#include "include/cef_app.h"
#include "include/cef_browser.h"
#include "include/cef_command_line.h"
#include "include/cef_application_mac.h"
#include "include/wrapper/cef_helpers.h"
#include "include/wrapper/cef_library_loader.h"
#include "cef_app_browser.h"
#include "cef_client.h"

// Provide the CefAppProtocol implementation required by CEF.
@interface DemoApplication : NSApplication <CefAppProtocol> {
@private
    BOOL handlingSendEvent_;
}
@end

@implementation DemoApplication
- (BOOL)isHandlingSendEvent {
    return handlingSendEvent_;
}
- (void)setHandlingSendEvent:(BOOL)handlingSendEvent {
    handlingSendEvent_ = handlingSendEvent;
}
- (void)sendEvent:(NSEvent*)event {
    CefScopedSendingEvent sendingEventScoper;
    [super sendEvent:event];
}
- (void)terminate:(id)sender {
    CefQuitMessageLoop();
}
@end

@interface AppDelegate : NSObject <NSApplicationDelegate>
@end

@implementation AppDelegate
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication*)sender {
    return NSTerminateNow;
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)sender {
    return YES;
}
@end

int main(int argc, char* argv[]) {
    // Load CEF framework
    CefScopedLibraryLoader library_loader;
    if (!library_loader.LoadInMain()) {
        return 1;
    }

    CefMainArgs main_args(argc, argv);

    @autoreleasepool {
        // Initialize DemoApplication (must be CefAppProtocol-compliant)
        [DemoApplication sharedApplication];

        CefSettings settings;
        settings.no_sandbox = true;
        CefString(&settings.cache_path) = "";  // in-memory cache, no keychain access

        // Subprocess path
        NSString *bundlePath = [[NSBundle mainBundle] bundlePath];
        NSString *subprocessPath = [bundlePath stringByAppendingPathComponent:
            @"Contents/Frameworks/cef_subprocess"];
        CefString(&settings.browser_subprocess_path) = [subprocessPath UTF8String];

        // Framework path
        NSString *fwDirPath = [bundlePath stringByAppendingPathComponent:
            @"Contents/Frameworks/Chromium Embedded Framework.framework"];
        CefString(&settings.framework_dir_path) = [fwDirPath UTF8String];

        // Build URL to local HTML
        NSString *execPath = [[[NSBundle mainBundle] executablePath] stringByDeletingLastPathComponent];
        NSString *htmlPath = [execPath stringByAppendingPathComponent:@"resources/index.html"];
        NSString *urlStr = [NSString stringWithFormat:@"file://%@", htmlPath];

        // BrowserApp creates the browser in OnContextInitialized
        CefRefPtr<BrowserApp> app(new BrowserApp());
        app->SetStartUrl([urlStr UTF8String]);

        if (!CefInitialize(main_args, settings, app.get(), nullptr)) {
            return 1;
        }

        // Set delegate
        AppDelegate *delegate = [[AppDelegate alloc] init];
        NSApp.delegate = delegate;

        // Run CEF message loop (integrates with Cocoa internally)
        CefRunMessageLoop();

        CefShutdown();
    }
    return 0;
}
