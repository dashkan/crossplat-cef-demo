#include "pch.h"
#include "App.xaml.h"
#include "MainWindow.xaml.h"
#include "CEFBridgeWin.h"

using namespace winrt;
using namespace Microsoft::UI::Xaml;

namespace winrt::demo::implementation {

App::App() {
    InitializeComponent();

    // Initialize CEF.
    HINSTANCE hInstance = GetModuleHandle(nullptr);

    // Build path to local HTML in the exe directory.
    wchar_t exe_path[MAX_PATH];
    GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
    std::wstring exe_dir(exe_path);
    exe_dir = exe_dir.substr(0, exe_dir.find_last_of(L"\\") + 1);
    std::wstring url = L"https://www.google.com";  // Start with google for testing

    CEFBridgeWin::Initialize(hInstance, url);
}

App::~App() {
    if (m_cefTimer) {
        m_cefTimer.Stop();
    }
    CEFBridgeWin::Shutdown();
}

void App::OnLaunched(LaunchActivatedEventArgs const&) {
    window = make<MainWindow>();
    window.Activate();

    // Start a DispatcherQueue timer to drive the CEF message loop (~60fps).
    auto dispatcherQueue =
        winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
    m_cefTimer = dispatcherQueue.CreateTimer();
    m_cefTimer.Interval(std::chrono::milliseconds(16));
    m_cefTimer.Tick([](auto&&, auto&&) { CEFBridgeWin::DoMessageLoopWork(); });
    m_cefTimer.Start();
}

}  // namespace winrt::demo::implementation
