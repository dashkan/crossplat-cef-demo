#pragma once
#include "include/cef_client.h"
#include "include/cef_life_span_handler.h"

// Simple CefClient for embedding the browser
class SimpleClient : public CefClient, public CefLifeSpanHandler {
public:
    CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override {
        return this;
    }

    void OnAfterCreated(CefRefPtr<CefBrowser> browser) override {
        browser_ = browser;
    }

    void OnBeforeClose(CefRefPtr<CefBrowser> browser) override {
        browser_ = nullptr;
    }

    CefRefPtr<CefBrowser> GetBrowser() { return browser_; }

private:
    CefRefPtr<CefBrowser> browser_;
    IMPLEMENT_REFCOUNTING(SimpleClient);
};
