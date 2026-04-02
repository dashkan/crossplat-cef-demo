#pragma once

#include "include/cef_render_handler.h"

#include <functional>
#include <mutex>

// Off-screen render handler for CEF.
// Receives painted frames and exposes them for the host UI to display.
class OsrRenderHandler : public CefRenderHandler {
 public:
  // Callback when a new frame is ready. Called on CEF UI thread.
  using FrameCallback = std::function<void(const void* buffer, int width,
                                           int height)>;

  void SetViewSize(int width, int height);
  void SetFrameCallback(FrameCallback cb);

  // CefRenderHandler methods:
  void GetViewRect(CefRefPtr<CefBrowser> browser, CefRect& rect) override;

  void OnPaint(CefRefPtr<CefBrowser> browser,
               PaintElementType type,
               const RectList& dirtyRects,
               const void* buffer,
               int width,
               int height) override;

  void OnAcceleratedPaint(CefRefPtr<CefBrowser> browser,
                          PaintElementType type,
                          const RectList& dirtyRects,
                          const CefAcceleratedPaintInfo& info) override;

 private:
  std::mutex mutex_;
  int view_width_ = 800;
  int view_height_ = 600;
  FrameCallback frame_callback_;

  IMPLEMENT_REFCOUNTING(OsrRenderHandler);
};
