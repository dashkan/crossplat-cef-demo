#pragma once
#include "MainWindow.g.h"

#include <winrt/Microsoft.UI.Xaml.Media.Imaging.h>

#if USE_SHARED_TEXTURES
class D3D11Renderer;
#endif

namespace winrt::demo::implementation {
    struct MainWindow : MainWindowT<MainWindow> {
        MainWindow();

        void OnExitClick(Windows::Foundation::IInspectable const&,
                         Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnAboutClick(Windows::Foundation::IInspectable const&,
                          Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnBrowserImageSizeChanged(Windows::Foundation::IInspectable const&,
                                       Microsoft::UI::Xaml::SizeChangedEventArgs const&);

        // Input forwarding
        void OnPointerPressed(Windows::Foundation::IInspectable const&,
                              Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const&);
        void OnPointerReleased(Windows::Foundation::IInspectable const&,
                               Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const&);
        void OnPointerMoved(Windows::Foundation::IInspectable const&,
                            Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const&);
        void OnPointerWheelChanged(Windows::Foundation::IInspectable const&,
                                   Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const&);
        void OnKeyDown(Windows::Foundation::IInspectable const&,
                       Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const&);
        void OnKeyUp(Windows::Foundation::IInspectable const&,
                     Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const&);
        void OnCharacterReceived(Microsoft::UI::Xaml::UIElement const&,
                                 Microsoft::UI::Xaml::Input::CharacterReceivedRoutedEventArgs const&);
        void OnDoubleTapped(Windows::Foundation::IInspectable const&,
                            Microsoft::UI::Xaml::Input::DoubleTappedRoutedEventArgs const&);
        void OnRightTapped(Windows::Foundation::IInspectable const&,
                           Microsoft::UI::Xaml::Input::RightTappedRoutedEventArgs const&);
        void OnBrowserGotFocus(Windows::Foundation::IInspectable const&,
                               Microsoft::UI::Xaml::RoutedEventArgs const&);
        void OnBrowserLostFocus(Windows::Foundation::IInspectable const&,
                                Microsoft::UI::Xaml::RoutedEventArgs const&);

    private:
        bool m_browserCreated = false;
        bool m_kbRegistered = false;
        Windows::Foundation::Point m_contextMenuPos{0, 0};
        Microsoft::UI::Xaml::UIElement m_contextMenuTarget{nullptr};
        Microsoft::UI::Xaml::Controls::MenuFlyout m_contextMenu{nullptr};
        winrt::Microsoft::UI::Xaml::Media::Imaging::WriteableBitmap m_bitmap{nullptr};
        int m_bitmapAllocW = 0;
        int m_bitmapAllocH = 0;
        void UpdateBitmap(const void* buffer, int width, int height);
#if USE_SHARED_TEXTURES
        D3D11Renderer* m_d3dRenderer = nullptr;
        bool m_d3dInitialized = false;
#endif
    };
}

namespace winrt::demo::factory_implementation {
    struct MainWindow : MainWindowT<MainWindow, implementation::MainWindow> {};
}
