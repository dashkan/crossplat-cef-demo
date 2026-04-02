#import "CEFBridge.h"

#include "include/cef_app.h"
#include "include/cef_browser.h"
#include "include/cef_command_line.h"
#include "include/wrapper/cef_helpers.h"
#include "include/wrapper/cef_library_loader.h"
#include "cefsimple/simple_app.h"
#include "cefsimple/simple_handler.h"

static BOOL g_cefInitialized = NO;
static CefScopedLibraryLoader* g_libraryLoader = nullptr;
static std::string g_defaultURL;

@implementation CEFBridge

+ (BOOL)initializeWithURL:(NSString*)defaultURL {
  if (g_cefInitialized) return YES;

  // Load the CEF framework library at runtime.
  g_libraryLoader = new CefScopedLibraryLoader();
  if (!g_libraryLoader->LoadInMain()) {
    delete g_libraryLoader;
    g_libraryLoader = nullptr;
    return NO;
  }

  g_defaultURL = defaultURL ? [defaultURL UTF8String] : "https://www.google.com";

  CefMainArgs main_args(0, nullptr);

  CefRefPtr<SimpleApp> app(new SimpleApp);
  app->SetStartUrl(g_defaultURL);
  app->SetExternalBrowserCreation(true);

  CefSettings settings;
  settings.no_sandbox = true;
  settings.external_message_pump = true;

#if !defined(CEF_USE_SANDBOX)
  settings.no_sandbox = true;
#endif

  if (!CefInitialize(main_args, settings, app.get(), nullptr)) {
    return NO;
  }

  g_cefInitialized = YES;
  return YES;
}

+ (void)createBrowserInView:(NSView*)parentView {
  if (!g_cefInitialized || !parentView) return;

  CefWindowInfo window_info;
  // Embed the browser as a child of the provided NSView.
  NSRect bounds = parentView.bounds;
  CefRect cef_rect(0, 0, (int)bounds.size.width, (int)bounds.size.height);

  window_info.SetAsChild((__bridge CefWindowHandle)parentView, cef_rect);
  window_info.runtime_style = CEF_RUNTIME_STYLE_ALLOY;

  CefBrowserSettings browser_settings;

  CefRefPtr<SimpleHandler> handler(new SimpleHandler(/*is_alloy_style=*/true));

  CefBrowserHost::CreateBrowser(window_info, handler, g_defaultURL,
                                browser_settings, nullptr, nullptr);
}

+ (void)doMessageLoopWork {
  if (g_cefInitialized) {
    CefDoMessageLoopWork();
  }
}

+ (void)shutdown {
  if (g_cefInitialized) {
    CefShutdown();
    g_cefInitialized = NO;
  }
  if (g_libraryLoader) {
    delete g_libraryLoader;
    g_libraryLoader = nullptr;
  }
}

+ (void)closeAllBrowsers {
  SimpleHandler* handler = SimpleHandler::GetInstance();
  if (handler && !handler->IsClosing()) {
    handler->CloseAllBrowsers(false);
  }
}

+ (BOOL)isInitialized {
  return g_cefInitialized;
}

@end
