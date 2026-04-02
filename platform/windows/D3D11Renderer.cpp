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

bool D3D11Renderer::Initialize(
    winrt::Microsoft::UI::Xaml::Controls::SwapChainPanel const& panel,
    int width, int height) {

  D3D_FEATURE_LEVEL featureLevels[] = {
      D3D_FEATURE_LEVEL_11_1,
      D3D_FEATURE_LEVEL_11_0,
  };
  D3D_FEATURE_LEVEL selectedLevel;

  HRESULT hr = D3D11CreateDevice(
      nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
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

  // Get DXGI factory.
  Microsoft::WRL::ComPtr<IDXGIDevice> dxgiDevice;
  m_device.As(&dxgiDevice);
  Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
  dxgiDevice->GetAdapter(&adapter);
  Microsoft::WRL::ComPtr<IDXGIFactory2> factory;
  adapter->GetParent(IID_PPV_ARGS(&factory));

  // Create swap chain for composition.
  m_width = (width > 0) ? width : 1;
  m_height = (height > 0) ? height : 1;

  DXGI_SWAP_CHAIN_DESC1 desc = {};
  desc.Width = m_width;
  desc.Height = m_height;
  desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
  desc.SampleDesc.Count = 1;
  desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  desc.BufferCount = 2;
  desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
  desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;

  hr = factory->CreateSwapChainForComposition(
      m_device.Get(), &desc, nullptr, m_swapChain.ReleaseAndGetAddressOf());
  if (FAILED(hr)) {
    D3DLog("CreateSwapChainForComposition FAILED: 0x%08X\n", hr);
    return false;
  }

  // Bind to SwapChainPanel.
  auto panelNative = panel.as<ISwapChainPanelNative>();
  hr = panelNative->SetSwapChain(m_swapChain.Get());
  if (FAILED(hr)) {
    D3DLog("SetSwapChain FAILED: 0x%08X\n", hr);
    return false;
  }

  // Create initial RTV.
  Microsoft::WRL::ComPtr<ID3D11Texture2D> backBuffer;
  m_swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
  m_device->CreateRenderTargetView(backBuffer.Get(), nullptr, m_rtv.ReleaseAndGetAddressOf());

  m_initialized = true;
  D3DLog("Initialize OK: %dx%d\n", m_width, m_height);
  return true;
}

void D3D11Renderer::EnsureSwapChainSize(int width, int height) {
  if (width == m_width && height == m_height) return;
  if (width <= 0 || height <= 0) return;

  // Release RTV before resizing (required by DXGI).
  m_rtv = nullptr;
  m_context->OMSetRenderTargets(0, nullptr, nullptr);
  m_context->Flush();

  HRESULT hr = m_swapChain->ResizeBuffers(0, width, height,
                                           DXGI_FORMAT_UNKNOWN, 0);
  if (FAILED(hr)) {
    D3DLog("ResizeBuffers FAILED: 0x%08X\n", hr);
    return;
  }

  // Re-create RTV.
  Microsoft::WRL::ComPtr<ID3D11Texture2D> backBuffer;
  m_swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
  m_device->CreateRenderTargetView(backBuffer.Get(), nullptr, m_rtv.ReleaseAndGetAddressOf());

  m_width = width;
  m_height = height;
}

void D3D11Renderer::RenderSharedTexture(HANDLE sharedHandle) {
  if (!m_initialized || !sharedHandle) return;

  // Cache shared texture — re-open only when handle changes (cefclient pattern).
  if (sharedHandle != m_cachedHandle) {
    m_cachedTexture = nullptr;
    HRESULT hr = m_device1->OpenSharedResource1(
        sharedHandle, IID_PPV_ARGS(&m_cachedTexture));
    if (FAILED(hr)) {
      D3DLog("OpenSharedResource1 FAILED: 0x%08X\n", hr);
      m_cachedHandle = nullptr;
      return;
    }
    m_cachedHandle = sharedHandle;

    // Log format on first open.
    static bool logged = false;
    if (!logged) {
      D3D11_TEXTURE2D_DESC desc;
      m_cachedTexture->GetDesc(&desc);
      D3DLog("SharedTexture: %ux%u, format=%d\n", desc.Width, desc.Height, desc.Format);
      logged = true;
    }
  }

  if (!m_cachedTexture) return;

  // Get source size and resize swap chain if needed.
  D3D11_TEXTURE2D_DESC srcDesc;
  m_cachedTexture->GetDesc(&srcDesc);
  EnsureSwapChainSize(srcDesc.Width, srcDesc.Height);

  // Get back buffer and copy.
  Microsoft::WRL::ComPtr<ID3D11Texture2D> backBuffer;
  HRESULT hr = m_swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
  if (FAILED(hr)) return;

  m_context->CopyResource(backBuffer.Get(), m_cachedTexture.Get());

  DXGI_PRESENT_PARAMETERS params = {};
  m_swapChain->Present1(0, 0, &params);
}

void D3D11Renderer::Shutdown() {
  m_cachedTexture = nullptr;
  m_cachedHandle = nullptr;
  m_rtv = nullptr;
  m_swapChain = nullptr;
  m_context = nullptr;
  m_device1 = nullptr;
  m_device = nullptr;
  m_initialized = false;
}
