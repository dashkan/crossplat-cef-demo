// CEF subprocess for macOS
#include "include/cef_app.h"
#include "include/wrapper/cef_library_loader.h"
#include "cef_app_renderer.h"

int main(int argc, char* argv[]) {
    CefScopedLibraryLoader library_loader;
    if (!library_loader.LoadInHelper()) {
        return 1;
    }

    CefMainArgs main_args(argc, argv);
    CefRefPtr<RendererApp> app(new RendererApp());
    return CefExecuteProcess(main_args, app, nullptr);
}
