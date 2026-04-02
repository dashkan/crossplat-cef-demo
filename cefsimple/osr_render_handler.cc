#include "cefsimple/osr_render_handler.h"
#include <cstdio>

static void DebugLog(const char* fmt, ...) {
  FILE* f = nullptr;
#ifdef _WIN32
  fopen_s(&f, "cef_osr_debug.log", "a");
#else
  f = fopen("/tmp/cef_osr_debug.log", "a");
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

void OsrRenderHandler::SetViewSize(int width, int height) {
  std::lock_guard<std::mutex> lock(mutex_);
  view_width_ = width;
  view_height_ = height;
}

void OsrRenderHandler::SetFrameCallback(FrameCallback cb) {
  std::lock_guard<std::mutex> lock(mutex_);
  frame_callback_ = std::move(cb);
}

void OsrRenderHandler::SetTextureCallback(TextureCallback cb) {
  std::lock_guard<std::mutex> lock(mutex_);
  texture_callback_ = std::move(cb);
}

void OsrRenderHandler::GetViewRect(CefRefPtr<CefBrowser> browser,
                                    CefRect& rect) {
  std::lock_guard<std::mutex> lock(mutex_);
  rect = CefRect(0, 0, view_width_, view_height_);
  DebugLog("GetViewRect: %dx%d\n", view_width_, view_height_);
}

void OsrRenderHandler::OnPaint(CefRefPtr<CefBrowser> browser,
                                PaintElementType type,
                                const RectList& dirtyRects,
                                const void* buffer,
                                int width,
                                int height) {
  DebugLog("OnPaint: type=%d, w=%d, h=%d, buffer=%p\n", type, width, height, buffer);

  // Only handle the main view, not popups (for now).
  if (type != PET_VIEW) return;

  std::lock_guard<std::mutex> lock(mutex_);
  if (frame_callback_) {
    DebugLog("OnPaint: calling frame_callback_\n");
    frame_callback_(buffer, width, height);
  } else {
    DebugLog("OnPaint: NO frame_callback_ set!\n");
  }
}

void OsrRenderHandler::OnAcceleratedPaint(
    CefRefPtr<CefBrowser> browser,
    PaintElementType type,
    const RectList& dirtyRects,
    const CefAcceleratedPaintInfo& info) {
  DebugLog("OnAcceleratedPaint: type=%d, handle=%p, has_cb=%d\n",
           type, info.shared_texture_handle, texture_callback_ ? 1 : 0);
  if (type != PET_VIEW) return;

  std::lock_guard<std::mutex> lock(mutex_);
  if (texture_callback_) {
    // Pass the shared texture handle to the host for GPU compositing.
    texture_callback_(info.shared_texture_handle);
  }
}
