#include "cefsimple/simple_handler.h"

#include <windows.h>
#include <string>

#include "include/cef_browser.h"

void SimpleHandler::PlatformTitleChange(CefRefPtr<CefBrowser> browser,
                                        const CefString& title) {
  CefWindowHandle hwnd = browser->GetHost()->GetWindowHandle();
  if (hwnd) {
    SetWindowTextW(hwnd, std::wstring(title).c_str());
  }
}

void SimpleHandler::PlatformShowWindow(CefRefPtr<CefBrowser> browser) {
  CefWindowHandle hwnd = browser->GetHost()->GetWindowHandle();
  if (hwnd) {
    ShowWindow(hwnd, SW_SHOW);
  }
}
