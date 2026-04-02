#include "cefsimple/renderer_app.h"

void RendererApp::OnContextCreated(CefRefPtr<CefBrowser> browser,
                                   CefRefPtr<CefFrame> frame,
                                   CefRefPtr<CefV8Context> context) {
  CefRefPtr<CefV8Value> global = context->GetGlobal();

  // Create the "native" object.
  CefRefPtr<CefV8Value> native_obj = CefV8Value::CreateObject(nullptr, nullptr);
  CefRefPtr<NativeV8Handler> handler(new NativeV8Handler());

  // Bind functions to the native object.
  native_obj->SetValue("greeting",
      CefV8Value::CreateFunction("greeting", handler),
      V8_PROPERTY_ATTRIBUTE_READONLY);

  native_obj->SetValue("add",
      CefV8Value::CreateFunction("add", handler),
      V8_PROPERTY_ATTRIBUTE_READONLY);

  // Expose as window.native.
  global->SetValue("native", native_obj, V8_PROPERTY_ATTRIBUTE_READONLY);
}

bool NativeV8Handler::Execute(const CefString& name,
                              CefRefPtr<CefV8Value> object,
                              const CefV8ValueList& arguments,
                              CefRefPtr<CefV8Value>& retval,
                              CefString& exception) {
  if (name == "greeting") {
    retval = CefV8Value::CreateString("Hello from native C++!");
    return true;
  }

  if (name == "add") {
    if (arguments.size() == 2 && arguments[0]->IsInt() && arguments[1]->IsInt()) {
      retval = CefV8Value::CreateInt(arguments[0]->GetIntValue() +
                                     arguments[1]->GetIntValue());
      return true;
    }
    exception = "add() expects two integer arguments";
    return true;
  }

  return false;
}
