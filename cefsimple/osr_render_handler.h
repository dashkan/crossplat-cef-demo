#pragma once

#include "include/cef_render_handler.h"

#include <functional>
#include <mutex>

// Off-screen render handler for CEF.
// Receives painted frames and exposes them for the host UI to display.
class OsrRenderHandler : public CefRenderHandler {
 public:
  // Software path callback.
  using FrameCallback = std::function<void(const void* buffer, int width,
                                           int height)>;
  // GPU path callback — receives shared texture handle.
  using TextureCallback = std::function<void(void* sharedHandle)>;

  void SetViewSize(int width, int height);
  void SetFrameCallback(FrameCallback cb);
  void SetTextureCallback(TextureCallback cb);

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
  TextureCallback texture_callback_;

  IMPLEMENT_REFCOUNTING(OsrRenderHandler);
};
