#include <windows.h>
#include "include/cef_app.h"
#include "cefsimple/renderer_app.h"

// Entry point for CEF sub-processes on Windows.
int APIENTRY wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int) {
  CefMainArgs main_args(hInstance);

  // Use RendererApp so the renderer process gets OnContextCreated callbacks.
  CefRefPtr<RendererApp> app(new RendererApp());
  return CefExecuteProcess(main_args, app, nullptr);
}
