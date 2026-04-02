#pragma once

#include <windows.h>
#include <string>
#include <functional>

// Plain C++ bridge to CEF OSR — callable from C++/WinRT code.
class CEFBridgeWin {
 public:
  // Software path: BGRA buffer callback.
  using FrameCallback = std::function<void(const void* buffer, int width,
                                           int height)>;
  // GPU path: shared texture handle callback.
  using TextureCallback = std::function<void(HANDLE sharedHandle)>;

  // Initialize CEF with external message pump + OSR mode.
  static bool Initialize(HINSTANCE hInstance, const std::wstring& defaultURL);

  // Create an off-screen browser. Frames delivered via the callback.
  static void CreateBrowser(int width, int height);

  // Set the callback for receiving rendered frames (software path).
  static void SetFrameCallback(FrameCallback cb);

  // Set the callback for receiving shared textures (GPU path).
  static void SetTextureCallback(TextureCallback cb);

  // Notify CEF that the view size changed.
  static void ResizeView(int width, int height);

  // Must be called periodically to drive the CEF message loop.
  static void DoMessageLoopWork();

  // Shut down CEF.
  static void Shutdown();

  // Close all browser windows.
  static void CloseAllBrowsers();

  // Forward input events to CEF.
  static void SendMouseClick(int x, int y, int button, bool up, int clickCount);
  static void SendMouseMove(int x, int y, bool leave);
  static void SendMouseWheel(int x, int y, int deltaX, int deltaY);
  static void SendKeyEvent(int windowsKeyCode, int nativeKeyCode,
                           bool isKeyUp, bool isSystemKey, bool isChar);

  // Tell CEF the browser got/lost focus.
  static void SetFocus(bool focus);

  // Callback for cursor type changes (cef_cursor_type_t value).
  using CursorCallback = std::function<void(int cursorType)>;
  static void SetCursorCallback(CursorCallback cb);

  // Context menu item for native UI.
  struct ContextMenuItem {
    int command_id;
    std::string label;
    bool enabled;
    bool is_separator;
  };

  // Callback when CEF wants to show a context menu.
  using ContextMenuCallback = std::function<void(
      const std::vector<ContextMenuItem>& items,
      std::function<void(int commandId)> onSelect,
      std::function<void()> onDismiss)>;
  static void SetContextMenuCallback(ContextMenuCallback cb);

  // Force CEF to repaint the current view.
  static void Invalidate();

  static bool IsInitialized();
};
