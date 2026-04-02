#include "include/cef_app.h"
#include "include/wrapper/cef_library_loader.h"
#include "cefsimple/renderer_app.h"

// Entry point function for sub-processes.
int main(int argc, char* argv[]) {
  CefScopedLibraryLoader library_loader;
  if (!library_loader.LoadInHelper()) {
    return 1;
  }

  CefMainArgs main_args(argc, argv);

  // Use RendererApp so the renderer process gets OnContextCreated callbacks.
  CefRefPtr<RendererApp> app(new RendererApp());
  return CefExecuteProcess(main_args, app, nullptr);
}
