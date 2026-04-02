#pragma once

#include <d3d11_1.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <winrt/Microsoft.UI.Xaml.Controls.h>
#include <winrt/Microsoft.UI.Xaml.Media.Imaging.h>

class D3D11Renderer {
 public:
  bool Initialize();

  // Called from OnAcceleratedPaint. Copies shared texture into the
  // SurfaceImageSource. Safe to call with any size — recreates the
  // surface if the texture dimensions change.
  void RenderSharedTexture(HANDLE sharedHandle);

  // Returns the current SurfaceImageSource for display in a WinUI Image.
  winrt::Microsoft::UI::Xaml::Media::Imaging::SurfaceImageSource GetImageSource() const;

  void Shutdown();

 private:
  void EnsureSurface(int width, int height);

  Microsoft::WRL::ComPtr<ID3D11Device> m_device;
  Microsoft::WRL::ComPtr<ID3D11Device1> m_device1;
  Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_context;
  Microsoft::WRL::ComPtr<IDXGIDevice> m_dxgiDevice;

  winrt::Microsoft::UI::Xaml::Media::Imaging::SurfaceImageSource m_sis{nullptr};
  int m_sisW = 0;
  int m_sisH = 0;
  bool m_initialized = false;
};
