#include "CEFBridgeWin.h"

#include <cstdio>
#include <cstdarg>

#include "include/cef_app.h"
#include "include/cef_browser.h"
#include "include/wrapper/cef_helpers.h"
#include "cefsimple/simple_app.h"
#include "cefsimple/osr_client.h"
#include "cefsimple/osr_render_handler.h"

static bool g_cefInitialized = false;
static std::string g_defaultURL;
static CefRefPtr<OsrClient> g_client;
static CEFBridgeWin::CursorCallback g_cursorCallback;
static CEFBridgeWin::ContextMenuCallback g_contextMenuCallback;
static void ApplyContextMenuCallback();  // forward decl

static void DebugLog(const char* fmt, ...) {
  FILE* f = nullptr;
  fopen_s(&f, "cef_debug.log", "a");
  if (f) {
    va_list args;
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fflush(f);
    fclose(f);
  }
}

bool CEFBridgeWin::Initialize(HINSTANCE hInstance,
                               const std::wstring& defaultURL) {
  if (g_cefInitialized) return true;

  CefMainArgs main_args(hInstance);

  // Convert wide URL to UTF-8.
  int len = WideCharToMultiByte(CP_UTF8, 0, defaultURL.c_str(), -1, nullptr, 0,
                                nullptr, nullptr);
  if (len > 0) {
    g_defaultURL.resize(len - 1);
    WideCharToMultiByte(CP_UTF8, 0, defaultURL.c_str(), -1, &g_defaultURL[0],
                        len, nullptr, nullptr);
  }

  CefRefPtr<SimpleApp> app(new SimpleApp);
  app->SetStartUrl(g_defaultURL);
  app->SetExternalBrowserCreation(true);

  CefSettings settings;
  settings.no_sandbox = true;
  settings.external_message_pump = true;
  settings.windowless_rendering_enabled = true;

  // Set subprocess path relative to the exe.
  wchar_t exe_path[MAX_PATH];
  GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
  std::wstring exe_dir(exe_path);
  exe_dir = exe_dir.substr(0, exe_dir.find_last_of(L"\\") + 1);

  CefString(&settings.browser_subprocess_path) =
      exe_dir + L"cef_subprocess.exe";
  CefString(&settings.resources_dir_path) = exe_dir;
  CefString(&settings.locales_dir_path) = exe_dir + L"locales";

  DebugLog("CefInitialize starting...\n");
  if (!CefInitialize(main_args, settings, app, nullptr)) {
    DebugLog("CefInitialize FAILED\n");
    return false;
  }

  g_cefInitialized = true;
  DebugLog("CefInitialize succeeded\n");
  return true;
}

void CEFBridgeWin::CreateBrowser(int width, int height) {
  DebugLog("CreateBrowser called: %dx%d, initialized=%d\n", width, height, g_cefInitialized);
  if (!g_cefInitialized) return;

  g_client = new OsrClient();
  g_client->GetOsrHandler()->SetViewSize(width, height);

  CefWindowInfo window_info;
  window_info.SetAsWindowless(nullptr);
#if USE_SHARED_TEXTURES
  window_info.shared_texture_enabled = true;
  DebugLog("CreateBrowser: shared_texture_enabled = TRUE (GPU path)\n");
#else
  window_info.shared_texture_enabled = false;
  DebugLog("CreateBrowser: shared_texture_enabled = FALSE (software path)\n");
#endif

  CefBrowserSettings browser_settings;
  browser_settings.windowless_frame_rate = 60;

  // Apply any callbacks that were registered before the client existed.
  if (g_cursorCallback) {
    g_client->SetCursorCallback([](cef_cursor_type_t type) {
      if (g_cursorCallback) g_cursorCallback(static_cast<int>(type));
    });
  }
  ApplyContextMenuCallback();

  CefBrowserHost::CreateBrowser(window_info, g_client, g_defaultURL,
                                browser_settings, nullptr, nullptr);
}

void CEFBridgeWin::SetFrameCallback(FrameCallback cb) {
  if (g_client) {
    g_client->GetOsrHandler()->SetFrameCallback(std::move(cb));
  }
}

void CEFBridgeWin::SetTextureCallback(TextureCallback cb) {
  if (g_client) {
    g_client->GetOsrHandler()->SetTextureCallback(
        [cb](void* handle) { if (cb) cb(static_cast<HANDLE>(handle)); });
  }
}

void CEFBridgeWin::ResizeView(int width, int height) {
  if (g_client) {
    g_client->GetOsrHandler()->SetViewSize(width, height);
    if (auto browser = g_client->GetBrowser()) {
      browser->GetHost()->WasResized();
    }
  }
}

void CEFBridgeWin::DoMessageLoopWork() {
  if (g_cefInitialized) {
    CefDoMessageLoopWork();
  }
}

void CEFBridgeWin::Shutdown() {
  if (g_cefInitialized) {
    g_client = nullptr;
    CefShutdown();
    g_cefInitialized = false;
  }
}

void CEFBridgeWin::CloseAllBrowsers() {
  if (g_client && !g_client->IsClosing()) {
    g_client->CloseAllBrowsers(false);
  }
}

// Compute current modifier flags from Windows key state.
static unsigned int GetCefModifiers() {
  unsigned int modifiers = 0;
  if (GetKeyState(VK_SHIFT) & 0x8000)   modifiers |= EVENTFLAG_SHIFT_DOWN;
  if (GetKeyState(VK_CONTROL) & 0x8000) modifiers |= EVENTFLAG_CONTROL_DOWN;
  if (GetKeyState(VK_MENU) & 0x8000)    modifiers |= EVENTFLAG_ALT_DOWN;
  if (GetKeyState(VK_LBUTTON) & 0x8000) modifiers |= EVENTFLAG_LEFT_MOUSE_BUTTON;
  if (GetKeyState(VK_MBUTTON) & 0x8000) modifiers |= EVENTFLAG_MIDDLE_MOUSE_BUTTON;
  if (GetKeyState(VK_RBUTTON) & 0x8000) modifiers |= EVENTFLAG_RIGHT_MOUSE_BUTTON;
  if (GetKeyState(VK_CAPITAL) & 0x0001) modifiers |= EVENTFLAG_CAPS_LOCK_ON;
  if (GetKeyState(VK_NUMLOCK) & 0x0001) modifiers |= EVENTFLAG_NUM_LOCK_ON;
  return modifiers;
}

void CEFBridgeWin::SendMouseClick(int x, int y, int button, bool up,
                                   int clickCount) {
  if (!g_client) return;
  auto browser = g_client->GetBrowser();
  if (!browser) return;

  CefMouseEvent event;
  event.x = x;
  event.y = y;
  event.modifiers = GetCefModifiers();

  auto btn = static_cast<cef_mouse_button_type_t>(button);
  browser->GetHost()->SendMouseClickEvent(event, btn, up, clickCount);
}

void CEFBridgeWin::SendMouseMove(int x, int y, bool leave) {
  if (!g_client) return;
  auto browser = g_client->GetBrowser();
  if (!browser) return;

  CefMouseEvent event;
  event.x = x;
  event.y = y;
  event.modifiers = GetCefModifiers();

  browser->GetHost()->SendMouseMoveEvent(event, leave);
}

void CEFBridgeWin::SendMouseWheel(int x, int y, int deltaX, int deltaY) {
  if (!g_client) return;
  auto browser = g_client->GetBrowser();
  if (!browser) return;

  CefMouseEvent event;
  event.x = x;
  event.y = y;
  event.modifiers = GetCefModifiers();

  browser->GetHost()->SendMouseWheelEvent(event, deltaX, deltaY);
}

void CEFBridgeWin::SendKeyEvent(int windowsKeyCode, int nativeKeyCode,
                                 bool isKeyUp, bool isSystemKey, bool isChar) {
  if (!g_client) return;
  auto browser = g_client->GetBrowser();
  if (!browser) return;

  CefKeyEvent event;
  event.windows_key_code = windowsKeyCode;
  event.native_key_code = nativeKeyCode;
  event.is_system_key = isSystemKey;
  event.modifiers = GetCefModifiers();

  if (isChar) {
    event.type = KEYEVENT_CHAR;
  } else {
    event.type = isKeyUp ? KEYEVENT_KEYUP : KEYEVENT_RAWKEYDOWN;
  }

  browser->GetHost()->SendKeyEvent(event);
}

void CEFBridgeWin::SetFocus(bool focus) {
  if (!g_client) return;
  auto browser = g_client->GetBrowser();
  if (browser) {
    browser->GetHost()->SetFocus(focus);
  }
}

void CEFBridgeWin::SetCursorCallback(CursorCallback cb) {
  g_cursorCallback = std::move(cb);
  if (g_client) {
    g_client->SetCursorCallback([](cef_cursor_type_t type) {
      if (g_cursorCallback) g_cursorCallback(static_cast<int>(type));
    });
  }
}

static void ApplyContextMenuCallback() {
  if (g_client && g_contextMenuCallback) {
    g_client->SetContextMenuCallback(
        [](const std::vector<OsrClient::NativeMenuItem>& cefItems,
           std::function<void(int)> onSelect,
           std::function<void()> onDismiss) {
          std::vector<CEFBridgeWin::ContextMenuItem> items;
          for (const auto& ci : cefItems) {
            items.push_back({ci.command_id, ci.label, ci.enabled, ci.is_separator});
          }
          // Pass onSelect that calls OsrClient::ExecuteContextMenuCommand.
          if (g_contextMenuCallback) {
            g_contextMenuCallback(items,
                [](int cmdId) {
                  if (g_client) g_client->ExecuteContextMenuCommand(cmdId);
                },
                [](){
                  if (g_client) g_client->CancelContextMenu();
                });
          }
        });
  }
}

void CEFBridgeWin::SetContextMenuCallback(ContextMenuCallback cb) {
  g_contextMenuCallback = std::move(cb);
  ApplyContextMenuCallback();
}

void CEFBridgeWin::Invalidate() {
  if (!g_client) return;
  auto browser = g_client->GetBrowser();
  if (browser) {
    browser->GetHost()->Invalidate(PET_VIEW);
  }
}

bool CEFBridgeWin::IsInitialized() {
  return g_cefInitialized;
}
