#include <windows.h>
#include <iostream>
#include <string>
#include <array>
#include <cstdio>
#include <memory>
#include <algorithm>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

#define IDT_INITIAL_POSITION_TIMER 1 // Timer ID
#define MAX_SETUP_RETRIES 5

// RGB color codes for the banner and text
COLORREF g_BannerColor = RGB(255, 255, 0); // Banner background color
COLORREF g_TextColor = RGB(0, 0, 0); // Text color
const int bannerOriginalHeight = 20;
const int bannerHeight = bannerOriginalHeight * 2 / 3; // Set to two-thirds of original height

// Global variables to store the IP and hostname
std::string g_ip = "IP retrieval or resolution failed";
std::string g_hostname = "Hostname retrieval failed";

std::string execCommand(const std::string& cmd) {
    std::string result;
    std::array<char, 128> buffer;
    std::shared_ptr<FILE> pipe(_popen(cmd.c_str(), "r"), _pclose); // Fix shared_ptr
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
    APPBARDATA abd;
    abd.cbSize = sizeof(APPBARDATA);
    abd.hWnd = hwnd;
    abd.uEdge = ABE_TOP;
    int appBarWidth = GetSystemMetrics(SM_CXSCREEN);
    abd.rc.left = 0;
    abd.rc.top = 0;
    abd.rc.right = appBarWidth;
    abd.rc.bottom = bannerHeight;
    SHAppBarMessage(ABM_SETPOS, &abd);
    MoveWindow(hwnd, abd.rc.left, abd.rc.top, abd.rc.right - abd.rc.left, abd.rc.bottom - abd.rc.top, TRUE);
}

LRESULT CALLBACK WindowProcedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    static HFONT hFont = NULL;
    switch (msg) {
        case WM_CREATE:
            hFont = CreateFont(14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, ANSI_CHARSET,
                               OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                               DEFAULT_PITCH | FF_SWISS, "Arial");
            SetTimer(hwnd, IDT_INITIAL_POSITION_TIMER, 100, NULL); // Delay initial position
            return 0;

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
            FillRect(hdc, &rect, CreateSolidBrush(g_BannerColor)); // Set banner background color

            // Calculate text vertical position
            SIZE textSize;
            GetTextExtentPoint32(hdc, g_hostname.c_str(), g_hostname.length(), &textSize);
            int textYPos = (bannerHeight - textSize.cy) / 2;

            // Draw hostname
            TextOut(hdc, 10, textYPos, g_hostname.c_str(), g_hostname.length());

            // Draw IP address
            GetTextExtentPoint32(hdc, g_ip.c_str(), g_ip.length(), &textSize);
            TextOut(hdc, rect.right - textSize.cx - 10, textYPos, g_ip.c_str(), g_ip.length());
            EndPaint(hwnd, &ps);
            break;
        }

        case WM_DESTROY:
            if (hFont) {
                DeleteObject(hFont);
            }
            PostQuitMessage(0);
            break;

        default:
            return DefWindowProc(hwnd, msg, wp, lp);
    }
    return 0;
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrevInst, LPSTR args, int ncmdshow) {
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
    g_ip = getIP(g_hostname);  // Fetch the IP for the retrieved hostname

    HWND hwnd = CreateWindowExW(
        WS_EX_TOOLWINDOW,   // Extended window style for no taskbar icon
        L"myWindowClass",   // Class name
        L"System Information Banner", // Window title
        WS_POPUP | WS_VISIBLE, // Standard window style
        0,                    // Initial x position
        0,                    // Initial y position
        GetSystemMetrics(SM_CXSCREEN), // Width
        bannerHeight,         // Height
        NULL,                 // Parent window
        NULL,                 // Menu
        hInst,                // Instance handle
        NULL                  // Additional application data
    );

    if (!hwnd) return -1;

    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, GetSystemMetrics(SM_CXSCREEN), bannerHeight, SWP_SHOWWINDOW);

    MSG msg = {0};
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return 0;
}
