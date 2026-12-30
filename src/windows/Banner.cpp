#include "Display.hpp"
#include <shellapi.h> // Include for SHAppBarMessage
#include <string>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib") // Link against shell32.lib

#define IDT_INITIAL_POSITION_TIMER 1 // Timer ID

constexpr int bannerHeight = banner::height;
UINT g_uAppBarMessage;
banner::State current;
void refresh(HWND hwnd) {
    auto next = readState();
    if (!(current == next)) {
        current = next;
        InvalidateRect(hwnd, nullptr, FALSE);
    }
}

COLORREF nativeColor(unsigned c) {
    return RGB(c >> 16, c >> 8, c);
}
void SetAppBarPosition(HWND hwnd) {
    APPBARDATA abd = {0};
    abd.cbSize = sizeof(APPBARDATA);
    abd.hWnd = hwnd;
    abd.uEdge = ABE_TOP;
    abd.rc.left = 0;
    abd.rc.top = 0;
    abd.rc.right = GetSystemMetrics(SM_CXSCREEN);
    abd.rc.bottom = bannerHeight;

    // Query the system for the correct position
    SHAppBarMessage(ABM_QUERYPOS, &abd);
    abd.rc.bottom = abd.rc.top + bannerHeight;
    // Set the position
    SHAppBarMessage(ABM_SETPOS, &abd);
    MoveWindow(hwnd, abd.rc.left, abd.rc.top,
               abd.rc.right - abd.rc.left, abd.rc.bottom - abd.rc.top, TRUE);
}

LRESULT CALLBACK WindowProcedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    static HFONT hFont = NULL;
    switch (msg) {
        case WM_CREATE: {
            SetTimer(hwnd, 2, 5000, nullptr);
            hFont = CreateFont(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, ANSI_CHARSET,
                               OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                               DEFAULT_PITCH | FF_SWISS, "Arial");
            SetTimer(hwnd, IDT_INITIAL_POSITION_TIMER, 100, NULL); // Delay initial position

            // Register the AppBar
            APPBARDATA abd = {0};
            abd.cbSize = sizeof(APPBARDATA);
            abd.hWnd = hwnd;
            abd.uCallbackMessage = g_uAppBarMessage; // Set the callback message
            SHAppBarMessage(ABM_NEW, &abd);
            return 0;
        }

        case WM_DISPLAYCHANGE:
            SetAppBarPosition(hwnd);
            return 0;
        case WM_TIMER:
            if (wp == 2) refresh(hwnd);
            if (wp == IDT_INITIAL_POSITION_TIMER) {
                SetAppBarPosition(hwnd);
                KillTimer(hwnd, IDT_INITIAL_POSITION_TIMER);
                InvalidateRect(hwnd, NULL, TRUE); // Force redraw
            }
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            SelectObject(hdc, hFont);
            RECT rect;
            GetClientRect(hwnd, &rect);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, nativeColor(banner::foreground(current.color)));
            HBRUSH hBrush = CreateSolidBrush(nativeColor(current.color));
            FillRect(hdc, &rect, hBrush); // Set banner background color
            DeleteObject(hBrush); // Delete the brush after use

            // Calculate text vertical position
            SIZE textSize;
            GetTextExtentPoint32(hdc, current.host.c_str(), static_cast<int>(current.host.length()), &textSize);
            int textYPos = (bannerHeight - textSize.cy) / 2;

            // Draw hostname
            TextOut(hdc, 10, textYPos, current.host.c_str(), static_cast<int>(current.host.length()));

            // Draw IP address
            GetTextExtentPoint32(hdc, current.ip.c_str(), static_cast<int>(current.ip.length()), &textSize);
            TextOut(hdc, rect.right - textSize.cx - 10, textYPos, current.ip.c_str(), static_cast<int>(current.ip.length()));
            EndPaint(hwnd, &ps);
            break;
        }

        case WM_DESTROY: {
            if (hFont) {
                DeleteObject(hFont);
            }

            // Unregister the AppBar
            APPBARDATA abd = {0};
            abd.cbSize = sizeof(APPBARDATA);
            abd.hWnd = hwnd;
            SHAppBarMessage(ABM_REMOVE, &abd);

            PostQuitMessage(0);
            return 0;
        }

        default:
            if (msg == g_uAppBarMessage) {
                switch (wp) {
                    case ABN_POSCHANGED:
                        SetAppBarPosition(hwnd);
                        break;
                    // Handle other notifications if necessary
                }
                return 0;
            }
            return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return 0;
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrevInst, LPSTR args, int ncmdshow) {
    wchar_t path[32768]{};
    if (!GetModuleFileNameW(nullptr, path, 32768)) return 1;
    directory = fs::path(path).parent_path();
    std::string mode(args);
    if (mode == "--render" || mode == "--watch") {
        ULONG_PTR token;
        Gdiplus::GdiplusStartupInput input;
        if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok) return 1;
        int result = banner::render(mode == "--watch", readState, snapshot);
        Gdiplus::GdiplusShutdown(token);
        return result;
    }
    if (!mode.empty()) return 2;
    HANDLE instance = CreateMutexW(nullptr, FALSE, L"Local\\EXLNorwinBanner");
    if (!instance || GetLastError() == ERROR_ALREADY_EXISTS) return 1;
    current = readState();
    g_uAppBarMessage = RegisterWindowMessage(TEXT("AppBarMessage"));

    WNDCLASSW wc = {0};
    wc.style = 0;
    wc.lpfnWndProc = WindowProcedure;
    wc.hInstance = hInst;
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"EXLNorwinBanner";

    if (!RegisterClassW(&wc))
        return -1;

    HWND hwnd = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE,         // Extended window style for no taskbar icon
        L"EXLNorwinBanner",         // Class name
        L"System Information Banner", // Window title
        WS_POPUP | WS_VISIBLE,    // Standard window style
        0,                        // Initial x position
        0,                        // Initial y position
        GetSystemMetrics(SM_CXSCREEN), // Width
        bannerHeight,             // Height
        NULL,                     // Parent window
        NULL,                     // Menu
        hInst,                    // Instance handle
        NULL                      // Additional application data
    );

    if (!hwnd) return -1;

    SetWindowPos(hwnd, NULL, 0, 0, GetSystemMetrics(SM_CXSCREEN), bannerHeight,
                 SWP_SHOWWINDOW | SWP_NOZORDER | SWP_NOACTIVATE);

    MSG msg = {0};
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return 0;
}
