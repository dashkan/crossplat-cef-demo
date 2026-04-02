#pragma once
#include "pch.h"
#include "App.xaml.g.h"

namespace winrt::demo::implementation {
    struct App : AppT<App> {
        App();
        ~App();
        void OnLaunched(Microsoft::UI::Xaml::LaunchActivatedEventArgs const&);

    private:
        winrt::Microsoft::UI::Xaml::Window window{nullptr};
        winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_cefTimer{nullptr};
    };
}
