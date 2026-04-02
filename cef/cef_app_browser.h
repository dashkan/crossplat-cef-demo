#pragma once
#include <string>
#include "include/cef_app.h"
#include "include/cef_browser.h"
#include "include/wrapper/cef_helpers.h"
#include "cef_client.h"

// Browser process handler — creates the browser in OnContextInitialized
class BrowserApp : public CefApp, public CefBrowserProcessHandler {
public:
    // Set the URL to load before CefInitialize
    void SetStartUrl(const std::string& url) { start_url_ = url; }

    CefRefPtr<CefBrowserProcessHandler> GetBrowserProcessHandler() override {
        return this;
    }

    void OnContextInitialized() override {
        CEF_REQUIRE_UI_THREAD();

        CefWindowInfo window_info;
        CefBrowserSettings browser_settings;
        CefRefPtr<SimpleClient> client(new SimpleClient());

#if defined(OS_WIN)
        window_info.SetAsPopup(nullptr, "CEF POC - Native Bindings");
#else
        // macOS: Alloy style creates a native window
        window_info.runtime_style = CEF_RUNTIME_STYLE_ALLOY;
#endif

        CefBrowserHost::CreateBrowser(window_info, client, start_url_,
                                      browser_settings, nullptr, nullptr);
    }

private:
    std::string start_url_;
    IMPLEMENT_REFCOUNTING(BrowserApp);
};
