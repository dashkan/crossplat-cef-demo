#include <windows.h>
#include <string>
#include "include/cef_app.h"
#include "include/cef_browser.h"
#include "cef_app_browser.h"
#include "cef_client.h"

int APIENTRY wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int) {
    CefMainArgs main_args(hInstance);

    CefSettings settings;
    settings.no_sandbox = true;

    // Set subprocess path
    std::wstring exe_dir;
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    exe_dir = path;
    exe_dir = exe_dir.substr(0, exe_dir.find_last_of(L"\\") + 1);
    CefString(&settings.browser_subprocess_path) = exe_dir + L"cef_subprocess.exe";

    // Point to resources directory
    CefString(&settings.resources_dir_path) = exe_dir;
    CefString(&settings.locales_dir_path) = exe_dir + L"locales";

    CefRefPtr<BrowserApp> app(new BrowserApp());

    CefInitialize(main_args, settings, app, nullptr);

    // Create browser window
    CefWindowInfo window_info;
    window_info.SetAsPopup(nullptr, "CEF POC - Native Bindings");

    CefBrowserSettings browser_settings;
    CefRefPtr<SimpleClient> client(new SimpleClient());

    // Load the test page from resources dir
    std::wstring url = L"file:///" + exe_dir + L"resources/index.html";
    // Replace backslashes with forward slashes for file URL
    for (auto& c : url) { if (c == L'\\') c = L'/'; }

    CefBrowserHost::CreateBrowser(window_info, client, CefString(url),
                                  browser_settings, nullptr, nullptr);

    CefRunMessageLoop();
    CefShutdown();
    return 0;
}
