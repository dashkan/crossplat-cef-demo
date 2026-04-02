#include "cefsimple/osr_client.h"

#include <cstdio>
#include "include/cef_app.h"
#include "include/cef_menu_model.h"
#include "include/wrapper/cef_helpers.h"
#include "include/wrapper/cef_closure_task.h"

static void OsrLog(const char* fmt, ...) {
  FILE* f = nullptr;
#ifdef _WIN32
  fopen_s(&f, "C:/Users/ashkan/cef_osr_client.log", "a");
#endif
  if (f) {
    va_list args;
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fflush(f);
    fclose(f);
  }
}

OsrClient* OsrClient::g_instance_ = nullptr;

OsrClient::OsrClient()
    : render_handler_(new OsrRenderHandler()) {
  DCHECK(!g_instance_);
  g_instance_ = this;
}

OsrClient* OsrClient::GetInstance() {
  return g_instance_;
}

void OsrClient::OnAfterCreated(CefRefPtr<CefBrowser> browser) {
  CEF_REQUIRE_UI_THREAD();
  browser_ = browser;
  // Set focus so CEF sends cursor change events.
  browser->GetHost()->SetFocus(true);
  OsrLog("OnAfterCreated: browser created, focus set\n");
}

bool OsrClient::DoClose(CefRefPtr<CefBrowser> browser) {
  CEF_REQUIRE_UI_THREAD();
  is_closing_ = true;
  return false;
}

void OsrClient::OnBeforeClose(CefRefPtr<CefBrowser> browser) {
  CEF_REQUIRE_UI_THREAD();
  browser_ = nullptr;
  g_instance_ = nullptr;
}

void OsrClient::CloseAllBrowsers(bool force_close) {
  if (browser_) {
    browser_->GetHost()->CloseBrowser(force_close);
  }
}

bool OsrClient::RunContextMenu(CefRefPtr<CefBrowser> browser,
                                CefRefPtr<CefFrame> frame,
                                CefRefPtr<CefContextMenuParams> params,
                                CefRefPtr<CefMenuModel> model,
                                CefRefPtr<CefRunContextMenuCallback> callback) {
  if (!context_menu_callback_) {
    return false;  // Let CEF show its default menu.
  }

  // Extract menu items from CEF's model.
  std::vector<NativeMenuItem> items;
  for (int i = 0; i < model->GetCount(); i++) {
    NativeMenuItem item;
    item.command_id = model->GetCommandIdAt(i);
    item.is_separator = (model->GetTypeAt(i) == MENUITEMTYPE_SEPARATOR);
    item.enabled = model->IsEnabledAt(i);
    if (!item.is_separator) {
      std::string label = model->GetLabelAt(i).ToString();
      // Strip '&' accelerator prefixes (e.g., "&Back" → "Back").
      std::string clean;
      for (size_t j = 0; j < label.size(); j++) {
        if (label[j] == '&') continue;
        clean += label[j];
      }
      item.label = clean;
    }
    items.push_back(item);
  }

  // Store the CEF callback for later execution.
  pending_context_menu_callback_ = callback;

  context_menu_callback_(
      items,
      [this](int commandId) { ExecuteContextMenuCommand(commandId); },
      [this]() { CancelContextMenu(); });

  return true;  // We handled it.
}

void OsrClient::ExecuteContextMenuCommand(int command_id) {
  OsrLog("ExecuteContextMenuCommand: cmdId=%d\n", command_id);

  // Use the callback first.
  if (pending_context_menu_callback_) {
    pending_context_menu_callback_->Continue(command_id, EVENTFLAG_NONE);
    pending_context_menu_callback_ = nullptr;
  }

  // Execute directly — the callback alone doesn't work in OSR mode.
  if (browser_) {
    auto frame = browser_->GetMainFrame();
    auto host = browser_->GetHost();

    switch (command_id) {
      // Editing commands (on CefFrame).
      case MENU_ID_COPY: if (frame) frame->Copy(); break;
      case MENU_ID_CUT: if (frame) frame->Cut(); break;
      case MENU_ID_PASTE: if (frame) frame->Paste(); break;
      case MENU_ID_SELECT_ALL: if (frame) frame->SelectAll(); break;
      case MENU_ID_UNDO: if (frame) frame->Undo(); break;
      case MENU_ID_REDO: if (frame) frame->Redo(); break;

      // Navigation commands (on CefBrowserHost / CefBrowser).
      case MENU_ID_BACK: browser_->GoBack(); break;
      case MENU_ID_FORWARD: browser_->GoForward(); break;
      case MENU_ID_PRINT: if (host) host->Print(); break;
      case MENU_ID_VIEW_SOURCE: if (frame) frame->ViewSource(); break;

      default: break;
    }
  }
}

void OsrClient::CancelContextMenu() {
  if (pending_context_menu_callback_) {
    pending_context_menu_callback_->Cancel();
    pending_context_menu_callback_ = nullptr;
  }
}

bool OsrClient::OnCursorChange(CefRefPtr<CefBrowser> browser,
                                CefCursorHandle cursor,
                                cef_cursor_type_t type,
                                const CefCursorInfo& custom_cursor_info) {
  OsrLog("OnCursorChange: type=%d\n", (int)type);
  if (cursor_callback_) {
    cursor_callback_(type);
  }
  return true;
}
