// Separate subprocess executable for CEF renderer/GPU processes.
#include "include/cef_app.h"
#include "cef_app_renderer.h"

#if defined(_WIN32)
#include <windows.h>
int APIENTRY wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int) {
    CefMainArgs main_args(hInstance);
    CefRefPtr<RendererApp> app(new RendererApp());
    return CefExecuteProcess(main_args, app, nullptr);
}
#else
#include "include/wrapper/cef_library_loader.h"
int main(int argc, char* argv[]) {
    // Load CEF framework — subprocess is next to the framework
    @autoreleasepool {
        NSString *execPath = [[NSString stringWithUTF8String:argv[0]] stringByDeletingLastPathComponent];
        NSString *frameworkPath = [execPath stringByAppendingPathComponent:
            @"Chromium Embedded Framework.framework/Chromium Embedded Framework"];
        if (!cef_load_library([frameworkPath UTF8String])) {
            return 1;
        }
    }
    CefMainArgs main_args(argc, argv);
    CefRefPtr<RendererApp> app(new RendererApp());
    return CefExecuteProcess(main_args, app, nullptr);
}
#endif
