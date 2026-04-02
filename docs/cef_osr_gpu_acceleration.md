---
name: CEF OSR GPU-accelerated rendering (OnAcceleratedPaint)
description: D3D11 shared texture path for CEF OSR - findings, working code, remaining issues, and reference implementation
type: reference
---

## Overview

CEF's `OnAcceleratedPaint` delivers a shared GPU texture handle instead of a CPU buffer.
Eliminates the CPU round-trip of `OnPaint` → memcpy → WriteableBitmap.

## Platform-specific handles

| Platform | Handle Type | Open With |
|----------|------------|-----------|
| Windows | `HANDLE` (Win32) | `ID3D11Device1::OpenSharedResource1` |
| macOS | `IOSurfaceRef` | Metal `makeTexture(descriptor:iosurface:)` |
| Linux | DMA-BUF fd planes | Vulkan `VkImportMemoryFdInfoKHR` or EGL |

## CEF Setup

```cpp
// CefSettings
settings.windowless_rendering_enabled = true;

// CefWindowInfo (per browser)
window_info.SetAsWindowless(nullptr);
window_info.shared_texture_enabled = true;  // Enables OnAcceleratedPaint

// CefBrowserSettings
browser_settings.windowless_frame_rate = 60;

// Required command-line flags (in OnBeforeCommandLineProcessing)
command_line->AppendSwitch("enable-gpu");
command_line->AppendSwitch("ignore-gpu-blocklist");
```

Without `--enable-gpu` and `--ignore-gpu-blocklist`, CEF falls back to software `OnPaint` even with `shared_texture_enabled = true`. Discovered on ARM64 Windows.

## OnAcceleratedPaint callback

```cpp
void OnAcceleratedPaint(CefRefPtr<CefBrowser> browser,
                        PaintElementType type,
                        const RectList& dirtyRects,
                        const CefAcceleratedPaintInfo& info) {
    // info.shared_texture_handle — HANDLE to D3D11 Texture2D (Windows)
    // info.format — pixel format (cef_color_type_t)
    // Handle changes between frames (pool-based delivery)
}
```

## D3D11 Integration for WinUI 3 SwapChainPanel

### What works
- `D3D11CreateDevice` with feature level 11.1
- `CreateSwapChainForComposition` → `ISwapChainPanelNative::SetSwapChain`
- `OpenSharedResource1` successfully opens CEF's shared texture handle
- `CopyResource` from shared texture to swap chain back buffer
- `Present1` succeeds
- Initial rendering works — page displays correctly

### What doesn't work yet (needs debugging on real hardware)
- **Intermittent rendering**: Renders for a few seconds, then stops, then starts again
- **Flickering**: Occasional flicker without any resize
- **Freeze after resize**: ResizeBuffers succeeds but rendering stops

### Likely causes (to investigate with D3D11 debug layer)
1. **Threading**: `OnAcceleratedPaint` fires from CEF's timer on the WinUI UI thread. `Present` on the same thread might conflict with WinUI's compositor.
2. **Swap chain + WinUI compositor interaction**: `SwapChainPanel` expects specific Present timing. Our Present might be out of sync.
3. **Shared texture lifetime**: CEF docs say handles can't be cached across callbacks. cefclient DOES cache until handle changes — unclear if this is safe on all platforms.

### Texture caching
CEF docs say: "The handle's resource cannot be cached and cannot be accessed outside of this callback."
However, CEF's own cefclient caches: only re-opens when handle changes.
Both approaches were tried — caching is faster but both had the intermittent issue.

### Swap chain resize sequence (from cefclient)
```cpp
// 1. Release render target view
m_rtv = nullptr;
m_context->OMSetRenderTargets(0, nullptr, nullptr);

// 2. Flush pending GPU work
m_context->Flush();

// 3. Resize buffers
m_swapChain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0);

// 4. Re-create RTV from new back buffer
ComPtr<ID3D11Texture2D> backBuffer;
m_swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
m_device->CreateRenderTargetView(backBuffer.Get(), nullptr, m_rtv.ReleaseAndGetAddressOf());
```

### Swap chain creation
```cpp
DXGI_SWAP_CHAIN_DESC1 desc = {};
desc.Width = width;
desc.Height = height;
desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
desc.SampleDesc.Count = 1;
desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
desc.BufferCount = 2;
desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;  // Required for composition

factory->CreateSwapChainForComposition(device, &desc, nullptr, &swapChain);
panel.as<ISwapChainPanelNative>()->SetSwapChain(swapChain.Get());
```

## Official CEF Reference Implementation

Located in `tests/cefclient/browser/` in the CEF repo:

| File | Purpose |
|------|---------|
| `osr_d3d11_win.h/cc` | D3D11 helper classes (Device, SwapChain, Texture2D, Effect, Geometry, Layer, Composition) |
| `osr_render_handler_win_d3d11.h/cc` | D3D11 render handler with BrowserLayer + PopupLayer |

### Key differences from our approach
1. **cefclient renders as a fullscreen quad with shaders** — compiles a vertex + pixel shader at runtime via `D3DCompile`, renders the shared texture as a textured quad. We used `CopyResource` which should also work but is simpler.
2. **cefclient uses `CreateSwapChainForHwnd`** — they have a plain Win32 HWND. We use `CreateSwapChainForComposition` for SwapChainPanel.
3. **cefclient has a full Layer/Composition system** — supports multiple layers (browser + popup), animation, blending. We just need a single copy.
4. **Pre-multiplied alpha blending** — cefclient uses `SrcBlend = D3D11_BLEND_ONE`, `DestBlend = D3D11_BLEND_INV_SRC_ALPHA`.

## Files in this project

- `platform/windows/D3D11Renderer.h/cpp` — D3D11 + SurfaceImageSource implementation (working)
- Toggled via CMake: `-DUSE_SHARED_TEXTURES=ON` (GPU) or `OFF` (software OnPaint)
- `CEFBridgeWin.cpp` sets `shared_texture_enabled` based on the toggle

## Implementation history (2026-04-02)

### SwapChainPanel approach (abandoned)
Tried `CreateSwapChainForComposition` + `SwapChainPanel`. Had fundamental issues:
1. **Swap chain thrashing during resize** — CEF's texture pool delivers old-size frames after resize, causing swap chain to bounce between sizes. Each `ResizeBuffers` clears the back buffer.
2. **Win32 modal resize loop blocks DispatcherQueue timers** — CEF message pump stops during drag-resize, so no new frames arrive. Only input events (mouse move) break the stall.
3. **Present timing conflicts with WinUI compositor** — `Present1` with VSync blocks the UI thread, starving CEF's message pump. `DXGI_PRESENT_DO_NOT_WAIT` helps but doesn't fix the resize issues.
4. **No keyed mutex on CEF shared textures** — CEF docs: "The shared texture is instantiated without a keyed mutex." Synchronization relies on the callback scope contract instead.

### SurfaceImageSource approach (working)
Replaced SwapChainPanel with `SurfaceImageSource` — the proper WinUI pattern for external D3D content:
1. `BeginDraw()` → get D3D surface → `CopySubresourceRegion` from shared texture → `EndDraw()`
2. SIS is an `ImageSource` — set directly on a WinUI `Image` control
3. No swap chain, no Present, no compositor conflict
4. SIS is recreated when texture size changes (CEF delivers new size after `WasResized`)
5. `Invalidate(PET_VIEW)` called from `SizeChanged` to force CEF repaint after resize
6. Performance comparable to software OnPaint path; real benefit expected with heavy GPU content (WebGL, video)
