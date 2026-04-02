#pragma once

#include <d3d11_1.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>

class D3D11Renderer {
 public:
  bool Initialize(winrt::Microsoft::UI::Xaml::Controls::SwapChainPanel const& panel,
                  int width, int height);
  void RenderSharedTexture(HANDLE sharedHandle);
  void Shutdown();

 private:
  void EnsureSwapChainSize(int width, int height);

  Microsoft::WRL::ComPtr<ID3D11Device> m_device;
  Microsoft::WRL::ComPtr<ID3D11Device1> m_device1;
  Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_context;
  Microsoft::WRL::ComPtr<IDXGISwapChain1> m_swapChain;
  Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_rtv;

  HANDLE m_cachedHandle = nullptr;
  Microsoft::WRL::ComPtr<ID3D11Texture2D> m_cachedTexture;
  int m_width = 0;
  int m_height = 0;
  bool m_initialized = false;
};
