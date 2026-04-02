#include "pch.h"
#include "MainWindow.xaml.h"
#include "MainWindow.g.cpp"

#include <winrt/Microsoft.UI.Input.h>
#include "CEFBridgeWin.h"
#include "CefHostGrid.h"
#if USE_SHARED_TEXTURES
#include "D3D11Renderer.h"
#endif
#include <winrt/Windows.Storage.Streams.h>
#include <microsoft.ui.xaml.window.h>
#include <cstdio>

static void KbLog(const char* fmt, ...) {
  FILE* f = nullptr;
  fopen_s(&f, "cef_kb_debug.log", "a");
  if (f) {
    va_list args;
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fflush(f);
    fclose(f);
  }
}

using namespace winrt;
using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace winrt::demo::implementation {

MainWindow::MainWindow() {
    InitializeComponent();
    m_kbRegistered = false;
}

static int RoundUp512(int v) { return ((v + 511) / 512) * 512; }

void MainWindow::UpdateBitmap(const void* buffer, int width, int height) {
    if (!buffer || width <= 0 || height <= 0) return;

    int needW = RoundUp512(width);
    int needH = RoundUp512(height);

    if (!m_bitmap || needW > m_bitmapAllocW || needH > m_bitmapAllocH) {
        m_bitmapAllocW = needW;
        m_bitmapAllocH = needH;
        m_bitmap = winrt::Microsoft::UI::Xaml::Media::Imaging::WriteableBitmap(
            m_bitmapAllocW, m_bitmapAllocH);
        browserImage().Source(m_bitmap);
    }

    uint8_t* dest = m_bitmap.PixelBuffer().data();
    const uint8_t* src = static_cast<const uint8_t*>(buffer);
    int srcStride = width * 4;
    int dstStride = m_bitmapAllocW * 4;

    for (int y = 0; y < height; y++) {
        memcpy(dest + y * dstStride, src + y * srcStride, srcStride);
    }

    browserImage().Clip(
        winrt::Microsoft::UI::Xaml::Media::RectangleGeometry());
    auto clip = browserImage().Clip().as<
        winrt::Microsoft::UI::Xaml::Media::RectangleGeometry>();
    clip.Rect({0, 0, static_cast<float>(width), static_cast<float>(height)});

    m_bitmap.Invalidate();
}


void MainWindow::OnBrowserImageSizeChanged(
    Windows::Foundation::IInspectable const&,
    SizeChangedEventArgs const& args) {

    int w = static_cast<int>(args.NewSize().Width);
    int h = static_cast<int>(args.NewSize().Height);

    if (w <= 0 || h <= 0) return;

    if (!m_browserCreated) {
        // Create the off-screen browser at this size.
        CEFBridgeWin::CreateBrowser(w, h);
        m_browserCreated = true;

#if USE_SHARED_TEXTURES
        // GPU path: CEF delivers shared texture handles via OnAcceleratedPaint.
        // D3D11Renderer copies them into a SurfaceImageSource displayed by the Image control.
        if (!m_d3dInitialized) {
            m_d3dRenderer = new D3D11Renderer();
            m_d3dInitialized = m_d3dRenderer->Initialize();
        }
        CEFBridgeWin::SetTextureCallback(
            [this](HANDLE sharedHandle) {
                auto oldSis = m_d3dRenderer->GetImageSource();
                m_d3dRenderer->RenderSharedTexture(sharedHandle);
                auto newSis = m_d3dRenderer->GetImageSource();
                // Update Image source when SIS is recreated (size changed).
                if (newSis != oldSis) {
                    browserImage().Source(newSis);
                }
            });
#else
        // Software path: CEF delivers BGRA buffers via OnPaint.
        auto dispatcherQueue = this->DispatcherQueue();
        CEFBridgeWin::SetFrameCallback(
            [this, dispatcherQueue](const void* buffer, int bw, int bh) {
                size_t sz = static_cast<size_t>(bw) * bh * 4;
                auto copy = std::make_shared<std::vector<uint8_t>>(
                    static_cast<const uint8_t*>(buffer),
                    static_cast<const uint8_t*>(buffer) + sz);
                int cw = bw, ch = bh;
                dispatcherQueue.TryEnqueue([this, copy, cw, ch]() {
                    UpdateBitmap(copy->data(), cw, ch);
                });
            });
#endif

        CEFBridgeWin::SetFocus(true);

        // Set up cursor changes via the WinUI-native CefHostGrid.
        {
            auto container = browserContainer();
            auto dq = this->DispatcherQueue();
            CEFBridgeWin::SetCursorCallback([dq, container](int cursorType) {
                dq.TryEnqueue([container, cursorType]() {
                    namespace input = winrt::Microsoft::UI::Input;
                    auto shape = input::InputSystemCursorShape::Arrow;
                    switch (cursorType) {
                        case 1:  shape = input::InputSystemCursorShape::Cross; break;
                        case 2:  shape = input::InputSystemCursorShape::Hand; break;
                        case 3:  shape = input::InputSystemCursorShape::IBeam; break;
                        case 4:  shape = input::InputSystemCursorShape::Wait; break;
                        case 5:  shape = input::InputSystemCursorShape::Help; break;
                        case 14: shape = input::InputSystemCursorShape::SizeNorthSouth; break;
                        case 15: shape = input::InputSystemCursorShape::SizeWestEast; break;
                        case 16: shape = input::InputSystemCursorShape::SizeNortheastSouthwest; break;
                        case 17: shape = input::InputSystemCursorShape::SizeNorthwestSoutheast; break;
                        case 29: shape = input::InputSystemCursorShape::SizeAll; break;
                        case 38: shape = input::InputSystemCursorShape::UniversalNo; break;
                        default: shape = input::InputSystemCursorShape::Arrow; break;
                    }
                    container.SetCursorShape(shape);
                });
            });
        }

        // Set up native context menu from CEF's menu items.
        {
            auto dq = this->DispatcherQueue();
            CEFBridgeWin::SetContextMenuCallback(
                [this, dq](const std::vector<CEFBridgeWin::ContextMenuItem>& items,
                           std::function<void(int)> onSelect,
                           std::function<void()> onDismiss) {
                    // Copy data for dispatch to UI thread.
                    auto itemsCopy = std::make_shared<std::vector<CEFBridgeWin::ContextMenuItem>>(items);
                    auto selectCb = std::make_shared<std::function<void(int)>>(onSelect);
                    auto dismissCb = std::make_shared<std::function<void()>>(onDismiss);

                    KbLog("ContextMenu callback: %d items\n", (int)itemsCopy->size());
                    dq.TryEnqueue([this, itemsCopy, selectCb, dismissCb]() {
                        KbLog("ContextMenu UI thread: showing menu, target=%p\n", winrt::get_abi(m_contextMenuTarget));
                        m_contextMenu = MenuFlyout();
                        auto& menu = m_contextMenu;

                        for (const auto& item : *itemsCopy) {
                            if (item.is_separator) {
                                menu.Items().Append(MenuFlyoutSeparator());
                            } else {
                                MenuFlyoutItem mi;
                                mi.Text(winrt::to_hstring(item.label));
                                mi.IsEnabled(item.enabled);
                                int cmdId = item.command_id;
                                auto sel = selectCb;
                                mi.Click([sel, cmdId](auto&&, auto&&) {
                                    KbLog("ContextMenu: clicked cmdId=%d\n", cmdId);
                                    if (*sel) (*sel)(cmdId);
                                });
                                menu.Items().Append(mi);
                            }
                        }

                        // Dismiss callback when menu closes without selection.
                        auto dis = dismissCb;
                        menu.Closed([dis](auto&&, auto&&) {
                            // Note: Closed fires after Click, so only dismiss
                            // if no item was selected. For simplicity, we always
                            // call dismiss — CEF handles duplicate calls gracefully.
                        });

                        if (m_contextMenuTarget) {
                            menu.ShowAt(m_contextMenuTarget, m_contextMenuPos);
                        }
                    });
                });
        }

        // Register keyboard handlers with handledEventsToo=true.
        if (!m_kbRegistered) {
            auto content = this->Content().as<Microsoft::UI::Xaml::UIElement>();
            content.AddHandler(
                Microsoft::UI::Xaml::UIElement::KeyDownEvent(),
                winrt::box_value(Microsoft::UI::Xaml::Input::KeyEventHandler{this, &MainWindow::OnKeyDown}),
                true);
            content.AddHandler(
                Microsoft::UI::Xaml::UIElement::KeyUpEvent(),
                winrt::box_value(Microsoft::UI::Xaml::Input::KeyEventHandler{this, &MainWindow::OnKeyUp}),
                true);
            content.CharacterReceived({this, &MainWindow::OnCharacterReceived});
            m_kbRegistered = true;
            KbLog("Keyboard handlers registered\n");
        }
    } else {
        CEFBridgeWin::ResizeView(w, h);
        CEFBridgeWin::DoMessageLoopWork();
        CEFBridgeWin::Invalidate();
    }
}

// --- Input forwarding ---

void MainWindow::OnPointerPressed(
    Windows::Foundation::IInspectable const& sender,
    Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& e) {
    auto point = e.GetCurrentPoint(sender.as<Microsoft::UI::Xaml::UIElement>());
    int x = static_cast<int>(point.Position().X);
    int y = static_cast<int>(point.Position().Y);

    int button = 0;  // MBT_LEFT
    if (point.Properties().IsRightButtonPressed()) button = 2;  // MBT_RIGHT
    else if (point.Properties().IsMiddleButtonPressed()) button = 1;  // MBT_MIDDLE

    CEFBridgeWin::SendMouseClick(x, y, button, false, 1);

    // Store position for context menu (right-click).
    if (button == 2) {
        m_contextMenuPos = Windows::Foundation::Point(
            static_cast<float>(x), static_cast<float>(y));
        m_contextMenuTarget = sender.as<Microsoft::UI::Xaml::UIElement>();
    }

    // Grab keyboard focus when the browser area is clicked.
    browserContainer().Focus(Microsoft::UI::Xaml::FocusState::Programmatic);
    e.Handled(true);
}

void MainWindow::OnPointerReleased(
    Windows::Foundation::IInspectable const& sender,
    Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& e) {
    auto point = e.GetCurrentPoint(sender.as<Microsoft::UI::Xaml::UIElement>());
    int x = static_cast<int>(point.Position().X);
    int y = static_cast<int>(point.Position().Y);

    // Detect which button was released via PointerUpdateKind.
    int button = 0;  // MBT_LEFT
    auto kind = point.Properties().PointerUpdateKind();
    if (kind == winrt::Microsoft::UI::Input::PointerUpdateKind::RightButtonReleased) button = 2;
    else if (kind == winrt::Microsoft::UI::Input::PointerUpdateKind::MiddleButtonReleased) button = 1;

    CEFBridgeWin::SendMouseClick(x, y, button, true, 1);
    e.Handled(true);
}

void MainWindow::OnPointerMoved(
    Windows::Foundation::IInspectable const& sender,
    Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& e) {
    auto point = e.GetCurrentPoint(sender.as<Microsoft::UI::Xaml::UIElement>());
    int x = static_cast<int>(point.Position().X);
    int y = static_cast<int>(point.Position().Y);
    CEFBridgeWin::SendMouseMove(x, y, false);
}

void MainWindow::OnPointerWheelChanged(
    Windows::Foundation::IInspectable const& sender,
    Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& e) {
    auto point = e.GetCurrentPoint(sender.as<Microsoft::UI::Xaml::UIElement>());
    int x = static_cast<int>(point.Position().X);
    int y = static_cast<int>(point.Position().Y);
    int delta = point.Properties().MouseWheelDelta();
    CEFBridgeWin::SendMouseWheel(x, y, 0, delta);
    e.Handled(true);
}

void MainWindow::OnKeyDown(
    Windows::Foundation::IInspectable const&,
    Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const& e) {
    int vk = static_cast<int>(e.OriginalKey());
    KbLog("KeyDown: vk=%d\n", vk);

    // Send RAWKEYDOWN first.
    CEFBridgeWin::SendKeyEvent(vk, 0, false, false, false);

    // Translate to char event for printable keys.
    // Use Windows API to get the actual character.
    BYTE keyState[256] = {};
    GetKeyboardState(keyState);
    wchar_t chars[4] = {};
    int result = ToUnicode(vk, 0, keyState, chars, 4, 0);
    if (result > 0) {
        for (int i = 0; i < result; i++) {
            KbLog("  -> char=%d '%c'\n", (int)chars[i], chars[i] > 31 ? (char)chars[i] : '?');
            CEFBridgeWin::SendKeyEvent(static_cast<int>(chars[i]), 0, false, false, true);
        }
    }

    e.Handled(true);
}

void MainWindow::OnKeyUp(
    Windows::Foundation::IInspectable const&,
    Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const& e) {
    int vk = static_cast<int>(e.OriginalKey());
    CEFBridgeWin::SendKeyEvent(vk, 0, true, false, false);
    e.Handled(true);
}

void MainWindow::OnCharacterReceived(
    Microsoft::UI::Xaml::UIElement const&,
    Microsoft::UI::Xaml::Input::CharacterReceivedRoutedEventArgs const& e) {
    int charCode = static_cast<int>(e.Character());
    KbLog("CharacterReceived: char=%d '%c'\n", charCode, charCode > 31 ? (char)charCode : '?');
    CEFBridgeWin::SendKeyEvent(charCode, 0, false, false, true);
    e.Handled(true);
}

void MainWindow::OnDoubleTapped(
    Windows::Foundation::IInspectable const& sender,
    Microsoft::UI::Xaml::Input::DoubleTappedRoutedEventArgs const& e) {
    auto pos = e.GetPosition(sender.as<Microsoft::UI::Xaml::UIElement>());
    int x = static_cast<int>(pos.X);
    int y = static_cast<int>(pos.Y);
    // Send click with count=2 for double-click (down+up).
    CEFBridgeWin::SendMouseClick(x, y, 0, false, 2);
    CEFBridgeWin::SendMouseClick(x, y, 0, true, 2);
    e.Handled(true);
}

void MainWindow::OnRightTapped(
    Windows::Foundation::IInspectable const& sender,
    Microsoft::UI::Xaml::Input::RightTappedRoutedEventArgs const& e) {
    // Store position and sender for context menu display.
    m_contextMenuPos = e.GetPosition(sender.as<Microsoft::UI::Xaml::UIElement>());
    m_contextMenuTarget = sender.as<Microsoft::UI::Xaml::UIElement>();
    e.Handled(true);
    // The actual menu is shown from the CEF context menu callback (SetContextMenuCallback).
}

void MainWindow::OnBrowserGotFocus(
    Windows::Foundation::IInspectable const&,
    Microsoft::UI::Xaml::RoutedEventArgs const&) {
    CEFBridgeWin::SetFocus(true);
}

void MainWindow::OnBrowserLostFocus(
    Windows::Foundation::IInspectable const&,
    Microsoft::UI::Xaml::RoutedEventArgs const&) {
    CEFBridgeWin::SetFocus(false);
}

void MainWindow::OnExitClick(Windows::Foundation::IInspectable const&,
                              RoutedEventArgs const&) {
    CEFBridgeWin::CloseAllBrowsers();
    this->Close();
}

void MainWindow::OnAboutClick(Windows::Foundation::IInspectable const&,
                               RoutedEventArgs const&) {
    ContentDialog dialog;
    dialog.Title(box_value(L"About"));
    dialog.Content(box_value(L"CEF + WinUI 3 with OSR native JS bindings"));
    dialog.CloseButtonText(L"OK");
    dialog.XamlRoot(this->Content().XamlRoot());
    dialog.ShowAsync();
}

}  // namespace winrt::demo::implementation
