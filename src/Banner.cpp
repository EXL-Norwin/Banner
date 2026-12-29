#include <windows.h>
#include <shellapi.h> // Include for SHAppBarMessage
#include <iostream>
#include <string>
#include <array>
#include <cstdio>
#include <memory>
#include <algorithm>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib") // Link against shell32.lib

#define IDT_INITIAL_POSITION_TIMER 1 // Timer ID

// RGB color codes for the banner and text
COLORREF g_BannerColor = RGB(255, 255, 0); // Banner background color
COLORREF g_TextColor = RGB(0, 0, 0);       // Text color
const int bannerOriginalHeight = 20;
const int bannerHeight = (bannerOriginalHeight * 2) / 3; // Set to two-thirds of original height

// Global variables to store the IP and hostname
std::string g_ip = "IP retrieval or resolution failed";
std::string g_hostname = "Hostname retrieval failed";

UINT g_uAppBarMessage; // Global variable for the AppBar callback message

std::string execCommand(const std::string& cmd) {
    std::string result;
    std::array<char, 128> buffer;
    std::shared_ptr<FILE> pipe(_popen(cmd.c_str(), "r"), _pclose);
    if (!pipe) return "popen failed!";
    while (fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
        result += buffer.data();
    }
    return result;
}

std::string getIP(const std::string& hostname) {
    std::string nslookupResult = execCommand("nslookup " + hostname);
    std::cout << "Nslookup Result: " << nslookupResult << std::endl;

    // Extract the correct IP address from the nslookup result
    size_t pos = nslookupResult.find("Name:");
    if (pos != std::string::npos) {
        // Look for the "Address:" following the "Name:"
        pos = nslookupResult.find("Address:", pos);
        if (pos != std::string::npos) {
            pos += 9; // Skip "Address: "
            size_t endPos = nslookupResult.find("\n", pos);
            return nslookupResult.substr(pos, endPos - pos);
        }
    }
    return "IP retrieval failed";
}

std::string getSystemHostname() {
    char hostnameBuffer[MAX_COMPUTERNAME_LENGTH + 1];
    DWORD size = sizeof(hostnameBuffer);
    if (GetComputerNameA(hostnameBuffer, &size)) {
        return std::string(hostnameBuffer);
    }
    return "Hostname retrieval failed";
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
    // Set the position
    SHAppBarMessage(ABM_SETPOS, &abd);
    MoveWindow(hwnd, abd.rc.left, abd.rc.top,
               abd.rc.right - abd.rc.left, abd.rc.bottom - abd.rc.top, TRUE);
}

LRESULT CALLBACK WindowProcedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    static HFONT hFont = NULL;
    switch (msg) {
        case WM_CREATE: {
            hFont = CreateFont(14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, ANSI_CHARSET,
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

        case WM_TIMER:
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
            SetTextColor(hdc, g_TextColor);
            HBRUSH hBrush = CreateSolidBrush(g_BannerColor);
            FillRect(hdc, &rect, hBrush); // Set banner background color
            DeleteObject(hBrush); // Delete the brush after use

            // Calculate text vertical position
            SIZE textSize;
            GetTextExtentPoint32(hdc, g_hostname.c_str(), static_cast<int>(g_hostname.length()), &textSize);
            int textYPos = (bannerHeight - textSize.cy) / 2;

            // Draw hostname
            TextOut(hdc, 10, textYPos, g_hostname.c_str(), static_cast<int>(g_hostname.length()));

            // Draw IP address
            GetTextExtentPoint32(hdc, g_ip.c_str(), static_cast<int>(g_ip.length()), &textSize);
            TextOut(hdc, rect.right - textSize.cx - 10, textYPos, g_ip.c_str(), static_cast<int>(g_ip.length()));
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
            return DefWindowProc(hwnd, msg, wp, lp);
    }
    return 0;
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrevInst, LPSTR args, int ncmdshow) {
    // Register the AppBar callback message
    g_uAppBarMessage = RegisterWindowMessage(TEXT("AppBarMessage"));

    WNDCLASSW wc = {0};
    wc.style = 0;
    wc.lpfnWndProc = WindowProcedure;
    wc.hInstance = hInst;
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(g_BannerColor);
    wc.lpszClassName = L"myWindowClass";

    if (!RegisterClassW(&wc))
        return -1;

    g_hostname = getSystemHostname(); // Dynamically retrieve system hostname
    g_ip = getIP(g_hostname);         // Fetch the IP for the retrieved hostname

    HWND hwnd = CreateWindowExW(
        WS_EX_TOOLWINDOW,         // Extended window style for no taskbar icon
        L"myWindowClass",         // Class name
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
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return 0;
}
