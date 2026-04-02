#include <windows.h>
#include "CEFBridgeWin.h"

static bool g_browserCreated = false;

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_SIZE:
        if (g_browserCreated) {
            int w = LOWORD(lParam);
            int h = HIWORD(lParam);
            CEFBridgeWin::ResizeBrowser(hwnd, 0, 0, w, h);
        }
        return 0;
    case WM_CLOSE:
        CEFBridgeWin::CloseAllBrowsers();
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int APIENTRY wWinMain(HINSTANCE hInstance, HINSTANCE, LPWSTR, int nCmdShow) {
    // Register window class.
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"CEFWin32Test";
    RegisterClassExW(&wc);

    // Create window.
    HWND hwnd = CreateWindowExW(0, L"CEFWin32Test", L"CEF + Win32",
                                 WS_OVERLAPPEDWINDOW,
                                 CW_USEDEFAULT, CW_USEDEFAULT, 1280, 800,
                                 nullptr, nullptr, hInstance, nullptr);

    // Build URL to local HTML.
    wchar_t exe_path[MAX_PATH];
    GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
    std::wstring exe_dir(exe_path);
    exe_dir = exe_dir.substr(0, exe_dir.find_last_of(L"\\") + 1);
    std::wstring url = L"file:///" + exe_dir + L"resources/index.html";
    for (auto& c : url) { if (c == L'\\') c = L'/'; }

    // Initialize CEF.
    if (!CEFBridgeWin::Initialize(hInstance, url)) {
        MessageBoxW(nullptr, L"CEF init failed", L"Error", MB_OK);
        return 1;
    }

    ShowWindow(hwnd, nCmdShow);

    // Create browser filling the client area.
    RECT rc;
    GetClientRect(hwnd, &rc);
    CEFBridgeWin::CreateBrowserInHWND(hwnd, 0, 0, rc.right, rc.bottom);
    g_browserCreated = true;

    // Message loop with CEF pump.
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
        CEFBridgeWin::DoMessageLoopWork();
    }

    CEFBridgeWin::Shutdown();
    return 0;
}
