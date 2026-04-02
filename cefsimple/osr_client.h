#pragma once

#include <functional>
#include "include/cef_client.h"
#include "cefsimple/simple_handler.h"
#include "cefsimple/osr_render_handler.h"

// CefClient for OSR mode. Wraps SimpleHandler for life span/load handling
// and OsrRenderHandler for off-screen rendering.
class OsrClient : public CefClient,
                   public CefDisplayHandler,
                   public CefLifeSpanHandler,
                   public CefLoadHandler,
                   public CefContextMenuHandler {
 public:
  OsrClient();

  CefRefPtr<OsrRenderHandler> GetOsrHandler() { return render_handler_; }

  // CefClient methods:
  CefRefPtr<CefRenderHandler> GetRenderHandler() override {
    return render_handler_;
  }
  CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
  CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
  CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
  CefRefPtr<CefContextMenuHandler> GetContextMenuHandler() override { return this; }

  // CefContextMenuHandler — intercept context menu for native UI display.
  bool RunContextMenu(CefRefPtr<CefBrowser> browser,
                      CefRefPtr<CefFrame> frame,
                      CefRefPtr<CefContextMenuParams> params,
                      CefRefPtr<CefMenuModel> model,
                      CefRefPtr<CefRunContextMenuCallback> callback) override;

  // Struct to hold a menu item for the native UI layer.
  struct NativeMenuItem {
    int command_id;
    std::string label;
    bool enabled;
    bool is_separator;
  };

  // Callback types for context menu integration.
  using ContextMenuCallback = std::function<void(
      const std::vector<NativeMenuItem>& items,
      std::function<void(int commandId)> onSelect,
      std::function<void()> onDismiss)>;

  void SetContextMenuCallback(ContextMenuCallback cb) {
    context_menu_callback_ = std::move(cb);
  }

  // Execute a pending context menu command by ID.
  void ExecuteContextMenuCommand(int command_id);
  void CancelContextMenu();

  // CefLifeSpanHandler methods:
  void OnAfterCreated(CefRefPtr<CefBrowser> browser) override;
  bool DoClose(CefRefPtr<CefBrowser> browser) override;
  void OnBeforeClose(CefRefPtr<CefBrowser> browser) override;

  // CefDisplayHandler methods:
  void OnTitleChange(CefRefPtr<CefBrowser> browser,
                     const CefString& title) override {}

  bool OnCursorChange(CefRefPtr<CefBrowser> browser,
                      CefCursorHandle cursor,
                      cef_cursor_type_t type,
                      const CefCursorInfo& custom_cursor_info) override;

  // CefLoadHandler methods:
  void OnLoadError(CefRefPtr<CefBrowser> browser,
                   CefRefPtr<CefFrame> frame,
                   ErrorCode errorCode,
                   const CefString& errorText,
                   const CefString& failedUrl) override {}

  using CursorCallback = std::function<void(cef_cursor_type_t)>;
  void SetCursorCallback(CursorCallback cb) { cursor_callback_ = std::move(cb); }

  CefRefPtr<CefBrowser> GetBrowser() { return browser_; }

  void CloseAllBrowsers(bool force_close);
  bool IsClosing() const { return is_closing_; }

  static OsrClient* GetInstance();

 private:
  CefRefPtr<OsrRenderHandler> render_handler_;
  CefRefPtr<CefBrowser> browser_;
  CursorCallback cursor_callback_;
  ContextMenuCallback context_menu_callback_;
  CefRefPtr<CefRunContextMenuCallback> pending_context_menu_callback_;
  bool is_closing_ = false;

  static OsrClient* g_instance_;

  IMPLEMENT_REFCOUNTING(OsrClient);
};
