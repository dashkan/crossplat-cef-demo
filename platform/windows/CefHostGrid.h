#pragma once
#include "CefHostGrid.g.h"

#include <winrt/Microsoft.UI.Input.h>

namespace winrt::demo::implementation {
    struct CefHostGrid : CefHostGridT<CefHostGrid> {
        CefHostGrid() = default;

        void SetCursorShape(winrt::Microsoft::UI::Input::InputSystemCursorShape shape) {
            ProtectedCursor(
                winrt::Microsoft::UI::Input::InputSystemCursor::Create(shape));
        }
    };
}

namespace winrt::demo::factory_implementation {
    struct CefHostGrid : CefHostGridT<CefHostGrid, implementation::CefHostGrid> {};
}
