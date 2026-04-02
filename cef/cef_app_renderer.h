#pragma once
#include "include/cef_app.h"
#include "include/cef_v8.h"
#include "core.h"

// V8 handler — exposes native C++ functions to JavaScript
class NativeV8Handler : public CefV8Handler {
public:
    bool Execute(const CefString& name,
                 CefRefPtr<CefV8Value> object,
                 const CefV8ValueList& arguments,
                 CefRefPtr<CefV8Value>& retval,
                 CefString& exception) override {
        if (name == "nativeGreeting") {
            retval = CefV8Value::CreateString(core::greeting());
            return true;
        }
        if (name == "nativeAdd") {
            if (arguments.size() == 2 && arguments[0]->IsInt() && arguments[1]->IsInt()) {
                int result = core::add(arguments[0]->GetIntValue(), arguments[1]->GetIntValue());
                retval = CefV8Value::CreateInt(result);
                return true;
            }
            exception = "nativeAdd requires two integer arguments";
            return true;
        }
        return false;
    }

    IMPLEMENT_REFCOUNTING(NativeV8Handler);
};

// Renderer process handler — registers V8 bindings
class RendererApp : public CefApp, public CefRenderProcessHandler {
public:
    CefRefPtr<CefRenderProcessHandler> GetRenderProcessHandler() override {
        return this;
    }

    void OnContextCreated(CefRefPtr<CefBrowser> browser,
                          CefRefPtr<CefFrame> frame,
                          CefRefPtr<CefV8Context> context) override {
        CefRefPtr<CefV8Value> global = context->GetGlobal();
        CefRefPtr<NativeV8Handler> handler = new NativeV8Handler();

        // Register window.native.greeting() and window.native.add(a, b)
        CefRefPtr<CefV8Value> native = CefV8Value::CreateObject(nullptr, nullptr);
        native->SetValue("greeting",
            CefV8Value::CreateFunction("greeting", handler),
            V8_PROPERTY_ATTRIBUTE_READONLY);
        native->SetValue("add",
            CefV8Value::CreateFunction("add", handler),
            V8_PROPERTY_ATTRIBUTE_READONLY);
        global->SetValue("native", native, V8_PROPERTY_ATTRIBUTE_READONLY);
    }

    IMPLEMENT_REFCOUNTING(RendererApp);
};
