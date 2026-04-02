#include "pch.h"
#include "D3D11Renderer.h"

#include <microsoft.ui.xaml.media.dxinterop.h>
#include <cstdio>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

static void D3DLog(const char* fmt, ...) {
  FILE* f = nullptr;
  fopen_s(&f, "cef_d3d.log", "a");
  if (f) {
    va_list args;
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fflush(f);
    fclose(f);
  }
}

bool D3D11Renderer::Initialize() {
  D3D_FEATURE_LEVEL featureLevels[] = {
      D3D_FEATURE_LEVEL_11_1,
      D3D_FEATURE_LEVEL_11_0,
  };
  D3D_FEATURE_LEVEL selectedLevel;

  // SurfaceImageSource requires D3D11_CREATE_DEVICE_BGRA_SUPPORT.
  UINT createFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;

  HRESULT hr = D3D11CreateDevice(
      nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createFlags,
      featureLevels, ARRAYSIZE(featureLevels),
      D3D11_SDK_VERSION, m_device.ReleaseAndGetAddressOf(),
      &selectedLevel, m_context.ReleaseAndGetAddressOf());
  if (FAILED(hr)) {
    D3DLog("D3D11CreateDevice FAILED: 0x%08X\n", hr);
    return false;
  }

  hr = m_device.As(&m_device1);
  if (FAILED(hr)) {
    D3DLog("QI Device1 FAILED: 0x%08X\n", hr);
    return false;
  }

  hr = m_device.As(&m_dxgiDevice);
  if (FAILED(hr)) {
    D3DLog("QI IDXGIDevice FAILED: 0x%08X\n", hr);
    return false;
  }

  m_initialized = true;
  D3DLog("Initialize OK\n");
  return true;
}

void D3D11Renderer::EnsureSurface(int width, int height) {
  if (m_sis && m_sisW == width && m_sisH == height) return;

  m_sis = winrt::Microsoft::UI::Xaml::Media::Imaging::SurfaceImageSource(
      width, height, true /* isOpaque */);

  auto sisNative = m_sis.as<ISurfaceImageSourceNativeWithD2D>();
  sisNative->SetDevice(m_dxgiDevice.Get());

  m_sisW = width;
  m_sisH = height;
  D3DLog("SurfaceImageSource created: %dx%d\n", width, height);
}

winrt::Microsoft::UI::Xaml::Media::Imaging::SurfaceImageSource
D3D11Renderer::GetImageSource() const {
  return m_sis;
}

void D3D11Renderer::RenderSharedTexture(HANDLE sharedHandle) {
  if (!m_initialized || !sharedHandle) return;

  // Open shared texture (fresh each frame per CEF docs).
  Microsoft::WRL::ComPtr<ID3D11Texture2D> sharedTexture;
  HRESULT hr = m_device1->OpenSharedResource1(
      sharedHandle, IID_PPV_ARGS(&sharedTexture));
  if (FAILED(hr)) {
    D3DLog("OpenSharedResource1 FAILED: 0x%08X\n", hr);
    return;
  }

  D3D11_TEXTURE2D_DESC srcDesc;
  sharedTexture->GetDesc(&srcDesc);

  // Recreate surface if texture size changed.
  EnsureSurface(srcDesc.Width, srcDesc.Height);

  // BeginDraw → get D3D surface → copy → EndDraw.
  auto sisNative = m_sis.as<ISurfaceImageSourceNativeWithD2D>();

  RECT updateRect = {0, 0, (LONG)srcDesc.Width, (LONG)srcDesc.Height};
  POINT offset = {};
  Microsoft::WRL::ComPtr<IDXGISurface> surface;

  hr = sisNative->BeginDraw(updateRect, IID_PPV_ARGS(&surface), &offset);
  if (FAILED(hr)) {
    D3DLog("BeginDraw FAILED: 0x%08X\n", hr);
    return;
  }

  Microsoft::WRL::ComPtr<ID3D11Texture2D> target;
  hr = surface.As(&target);
  if (FAILED(hr)) {
    D3DLog("QI ID3D11Texture2D from surface FAILED: 0x%08X\n", hr);
    sisNative->EndDraw();
    return;
  }

  // Copy at the offset returned by BeginDraw.
  D3D11_BOX srcBox = {0, 0, 0, srcDesc.Width, srcDesc.Height, 1};
  m_context->CopySubresourceRegion(
      target.Get(), 0, (UINT)offset.x, (UINT)offset.y, 0,
      sharedTexture.Get(), 0, &srcBox);

  sisNative->EndDraw();
}

void D3D11Renderer::Shutdown() {
  m_sis = nullptr;
  m_dxgiDevice = nullptr;
  m_context = nullptr;
  m_device1 = nullptr;
  m_device = nullptr;
  m_initialized = false;
}
