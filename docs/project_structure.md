---
name: Project structure and CMake constraints
description: File layout, what goes where, and CMake/WinUI constraints that dictate the structure
type: reference
---

## Project Structure

```
├── CMakeLists.txt                  # Root CMake — drives everything
├── resources/
│   └── index.html                  # Shared HTML loaded by CEF on both platforms
├── core/
│   ├── core.h                      # Shared C++ core library (cross-platform)
│   └── core.cpp
├── cef/
│   └── cmake/
│       └── DownloadCEF.cmake       # Auto-downloads CEF binary distribution at configure time
├── cefsimple/                      # CEF integration layer (shared + platform-specific)
│   ├── simple_app.h/cc             # CefApp — browser process handler, OnContextInitialized
│   ├── simple_handler.h/cc         # CefClient — lifecycle, load, display handlers
│   ├── simple_handler_mac.mm       # macOS PlatformTitleChange/PlatformShowWindow
│   ├── simple_handler_win.cpp      # Windows PlatformTitleChange/PlatformShowWindow
│   ├── renderer_app.h/cc           # CefRenderProcessHandler — injects window.native JS bindings
│   ├── osr_render_handler.h/cc     # CefRenderHandler for OSR (OnPaint/OnAcceleratedPaint)
│   ├── osr_client.h/cc             # CefClient for OSR mode (Windows) — combines render+display+lifespan
│   ├── bridge/
│   │   ├── CefApplication.h/mm     # macOS: NSApplication subclass with CefAppProtocol
│   │   ├── CEFBridge.h/mm          # macOS: Obj-C bridge to CEF (callable from Swift)
│   │   └── CEFBridgeWin.h/cpp      # Windows: plain C++ bridge to CEF (callable from C++/WinRT)
│   ├── swift/
│   │   ├── main.swift              # macOS entry point — creates CefApplication, inits CEF, runs NSApp
│   │   ├── AppDelegate.swift       # macOS NSApplicationDelegate — window, menu, CEF timer
│   │   ├── ContentView.swift       # macOS SwiftUI main view (toolbar + BrowserView)
│   │   └── BrowserView.swift       # macOS NSViewRepresentable wrapping CEF NSView
│   ├── Bridging-Header.h           # Swift-to-ObjC bridge header
│   ├── cefsimple_mac.mm            # Standalone cefsimple entry point (pre-SwiftUI, kept for reference)
│   ├── helper_mac.mm               # macOS subprocess entry point (uses RendererApp)
│   ├── subprocess_win.cpp          # Windows subprocess entry point (uses RendererApp)
│   └── mac/
│       ├── Info.plist.in           # Main app bundle Info.plist template
│       └── helper-Info.plist.in    # Helper app bundle Info.plist template
├── platform/
│   ├── macos/
│   │   └── main.mm                 # Old Cocoa entry point (pre-SwiftUI, kept for reference)
│   └── windows/
│       ├── App.xaml                # WinUI 3 Application definition (XamlControlsResources)
│       ├── App.idl                 # Empty namespace (NOT a runtimeclass — key gotcha)
│       ├── App.xaml.h/cpp          # App init: CEF Initialize + DispatcherQueue timer
│       ├── MainWindow.xaml         # Menu bar + toolbar + CefHostGrid with Image
│       ├── MainWindow.idl          # MainWindow runtimeclass
│       ├── MainWindow.xaml.h/cpp   # Browser creation, input forwarding, cursor setup
│       ├── CefHostGrid.idl         # Custom Grid subclass exposing SetCursorShape()
│       ├── CefHostGrid.h/cpp       # Implements ProtectedCursor for WinUI cursor changes
│       ├── Directory.Build.props   # NuGet/RuntimeIdentifiers (conditional on ProjectName)
│       ├── Directory.Build.targets # module.g.cpp + MIDL OutputDirectory fix
│       ├── pch.h                   # Precompiled header — WinRT includes + #undef GetCurrentTime
│       ├── main_cef.cpp            # Old standalone CEF Win32 entry (pre-WinUI, reference)
│       └── main_win32.cpp          # Win32 test window (reference, not built)
└── third_party/
    └── cef/                        # Auto-downloaded CEF distributions (per-platform)
```

## CMake Structure

### Targets
| Target | Platform | Type | Description |
|--------|----------|------|-------------|
| `libcef_dll_wrapper` | Both | Static lib | CEF's C++ wrapper (built from CEF distribution) |
| `cef_bridge` | Both | Static lib | Our bridge wrapping CEF for platform consumption |
| `cefsimple` (macOS) | macOS | App bundle | Swift/SwiftUI executable linking cef_bridge |
| `cefsimple_Helper*` (×5) | macOS | App bundles | Subprocess helpers (renderer, GPU, plugin, alerts, base) |
| `demo` (Windows) | Windows | WinUI 3 exe | C++/WinRT executable linking cef_bridge |
| `cef_subprocess` (Windows) | Windows | Win32 exe | CEF subprocess with renderer JS bindings |

### CMake Constraints (WinUI 3 / XAML)

1. **`Directory.Build.props` and `.targets` must NOT be in project root** — MSBuild walks up from the build directory and will break CMake's compiler detection if found at root. Use `configure_file()` to copy them to the build dir.

2. **`App.idl` must be an empty namespace block** — NOT a runtimeclass. Declaring App as a runtimeclass generates conflicting factory functions.

3. **`App.xaml.cpp` should NOT include `App.g.cpp`** — Other windows (MainWindow, CefHostGrid) SHOULD include their `.g.cpp`.

4. **XAML ApplicationDefinition** — `App.xaml` must be tagged: `set_property(SOURCE App.xaml PROPERTY VS_XAML_TYPE "ApplicationDefinition")`

5. **IDL/XAML dependency wiring** — Required for `module.g.cpp` to include correct headers. Loop over sources, find `.idl` files, set `VS_SETTINGS "SubType=Code" "DependentUpon=<matching.xaml>"`.

6. **Custom controls (like CefHostGrid)** — Include the header in `pch.h` so `XamlTypeInfo.g.cpp` can find it. Code-only controls (no .xaml file) just need `.idl` + `.h` + `.cpp`.

7. **`#undef GetCurrentTime`** — Required in `pch.h` after `#include <windows.h>` to prevent Win32 macro collision with WinRT animation headers.

8. **`/WX` (warnings as errors)** — CEF sets this. WinRT generated headers may trigger warnings (e.g., C4002 from GetCurrentTime). Fix with `#undef`, not `/WX-`.

9. **Swift + Obj-C++ on macOS** — CMake can't mix Swift and Obj-C++ in one target with Ninja. Split into `cef_bridge` (Obj-C++ static lib) and `cefsimple` (Swift executable). Use `-import-objc-header` for bridging header.

10. **NuGet packages** — Set via `VS_PACKAGE_REFERENCES` property on the WinUI target. Required: `Microsoft.Windows.CppWinRT`, `Microsoft.WindowsAppSDK`, `Microsoft.Windows.SDK.BuildTools`.

### Build Commands
```bash
# macOS
cd build-macos && cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -DUSE_SANDBOX=OFF .. && ninja

# Windows ARM64
mutagen sync flush crossplat
ssh win 'cd ~/crossplat-demo/build-win-arm64 && cmake -G "Visual Studio 18 2026" -A ARM64 -DUSE_SANDBOX=OFF .. && cmake --build . --config Release'
```
