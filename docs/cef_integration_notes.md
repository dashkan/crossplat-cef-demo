---
name: CEF integration status and architecture
description: CEF embedded browser integration - macOS (SwiftUI + Obj-C++ bridge) and Windows (WinUI 3 + OSR). Key learnings on WinUI child HWND limitation, OSR approach, cursor handling.
type: project
---

## Architecture (working as of 2026-04-01)

### macOS: CEF + SwiftUI
- Obj-C++ bridge layer wraps CEF for Swift consumption
- `CefApplication` subclass (CefAppProtocol) created before NSApp
- External message pump (`external_message_pump = true`) + Timer at 60fps
- CEF browser embedded via Alloy style `SetAsChild` in NSView (NSViewRepresentable)
- Ad-hoc codesign required to prevent keychain prompts
- `OnBeforeCommandLineProcessing`: `--use-mock-keychain`, `--password-store=basic`, `--disable-cookie-encryption`
- Helper app bundles (5 variants) for renderer/GPU/plugin/alerts subprocesses
- Renderer subprocess injects `window.native` JS bindings via CefV8Handler

### Windows: CEF + WinUI 3 (OSR)
- **Child HWNDs DO NOT render inside WinUI 3** — DirectComposition layer paints over them. Fundamental WinUI 3 limitation, not CEF-specific. Even a plain Win32 STATIC control is invisible.
- **Solution: Off-Screen Rendering (OSR)** — CEF renders to BGRA buffer via `OnPaint`, copied to WinUI `WriteableBitmap` on an `Image` control
- Performance is excellent — even WebGL runs at full speed with software OSR path
- `CefSettings.windowless_rendering_enabled = true` + `external_message_pump = true`
- `CefWindowInfo::SetAsWindowless(nullptr)` + `shared_texture_enabled = false` (software path)
- Input forwarding: PointerPressed/Released/Moved → SendMouseClickEvent/SendMouseMoveEvent
- Keyboard: KeyDown → SendKeyEvent(RAWKEYDOWN) + ToUnicode() → SendKeyEvent(CHAR)
- WinUI `CharacterReceived` event does NOT fire reliably — use `ToUnicode()` from KeyDown instead
- `GetKeyState()` used to compute CEF modifier flags (EVENTFLAG_SHIFT_DOWN etc.)
- **Cursor: WinUI overrides Win32 SetCursor()** — must use `ProtectedCursor` via subclassed Grid (`CefHostGrid` extending Grid, exposes `SetCursorShape()` public method). This is the official WinUI pattern.
- `CefHostGrid.idl` + `.h` + `.cpp` — custom control, include header in `pch.h` so `XamlTypeInfo.g.cpp` can find it
- Double-click via WinUI `DoubleTapped` event → SendMouseClickEvent with clickCount=2
- `Directory.Build.props/targets` in build dir (not project root) for MSBuild/NuGet

### Shared
- Same `simple_app.cc/h`, `simple_handler.cc/h` across platforms
- Same `renderer_app.cc/h` for JS bindings in subprocess
- Same `resources/index.html` test page
- CMake drives everything: Ninja on macOS, VS 2026 on Windows
- CEF auto-downloads per-platform minimal distribution via `DownloadCEF.cmake`

## Key gotchas
- `GetCurrentTime` Win32 macro conflicts with WinRT — `#undef GetCurrentTime` in pch.h
- `base::BindOnce` from CEF headers conflicts with C++/WinRT exceptions — avoid in bridge code
- CEF `OnCursorChange` HCURSOR can become invalid after callback returns — copy if needed
- WinUI `Image` control with no source has zero size — use a parent Grid for SizeChanged
- `SizeChanged` on Grid fires reliably; use it to create browser on first valid size
- macOS keychain prompts: caused by unsigned app, fixed by ad-hoc codesign (`codesign --force --deep --sign -`)

## Docs
- CEF docs: https://cef-builds.spotifycdn.com/docs/147.0/index.html
- General Usage: https://chromiumembedded.github.io/cef/general_usage
- Downloads: https://cef-builds.spotifycdn.com/index.html (use minimal distribution)

## Platform Rendering Strategy
- **macOS**: Apple Silicon only (no Intel Mac support). CEF renders directly via `SetAsChild` — no OSR needed. SwiftUI wraps the NSView.
- **Windows**: CEF uses OSR. Two paths available via CMake toggle (`-DUSE_SHARED_TEXTURES=ON/OFF`):
  - **GPU path (ON)**: `OnAcceleratedPaint` + D3D11 shared textures + `SurfaceImageSource`. GPU-to-GPU copy, no CPU round-trip.
  - **Software path (OFF)**: `OnPaint` → BGRA buffer → `WriteableBitmap`. Simpler, comparable performance for static content.
- Software OSR matches Chrome FPS on all WebGL samples tested (Windows ARM64). GPU path avoids CPU round-trip for heavy GPU content.

## OSR use cases
1. **This project (design tool):** OSR needed on Windows only (WinUI 3 can't host child HWNDs). macOS uses SetAsChild.
2. **Playout engine (separate project):** OSR on all platforms for rendering CEF to textures. Also used for design-time preview.

See `docs/cef_osr_gpu_acceleration.md` for detailed D3D11 shared texture findings.

## Future work
- GPU path for playout engine: D3D11 (Win), Metal/IOSurface (macOS), Vulkan/DMA-BUF (Linux)
- Load local HTML on Windows (currently google.com for testing)
- Wire up native JS bindings test page on Windows
- IME support for text input
