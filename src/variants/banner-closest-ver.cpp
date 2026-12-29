#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>
#include <iostream>
#include <string>
#include <algorithm> // For std::transform
#include <shellapi.h> // For appbar functionality

#pragma comment(lib, "Ws2_32.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

// Initialize Winsock
bool initWinsock() {
    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2,2), &wsaData);
    return result == 0;
}

// Function to get hostname
std::string getHostname() {
    if (!initWinsock()) {
        return "Winsock init failed";
    }

    char hostname[256];
    if (gethostname(hostname, sizeof(hostname)) != 0) {
        WSACleanup();
        return "Hostname retrieval failed";
    }
    WSACleanup();
    std::string hostStr(hostname);
    std::transform(hostStr.begin(), hostStr.end(), hostStr.begin(),
                   [](unsigned char c){ return std::toupper(c); }); // Convert to uppercase
    return hostStr;
}

// Function to get IP address
std::string getIP() {
    if (!initWinsock()) {
        return "Winsock init failed";
    }

    char ac[80];
    if (gethostname(ac, sizeof(ac)) == SOCKET_ERROR) {
        WSACleanup();
        return "IP retrieval failed";
    }

    struct hostent *phe = gethostbyname(ac);
    if (phe == nullptr) {
        WSACleanup();
        return "IP retrieval failed";
    }

    std::string ip = inet_ntoa(*(struct in_addr*)phe->h_addr_list[0]);
    WSACleanup();
    return ip;
}

// Appbar registration function
void RegisterAppBar(HWND hwnd, BOOL fRegister) {
    APPBARDATA abd;
    abd.cbSize = sizeof(APPBARDATA);
    abd.hWnd = hwnd;

    if (fRegister) {
        // Register the appbar
        SHAppBarMessage(ABM_NEW, &abd);
    } else {
        // Unregister the appbar
        SHAppBarMessage(ABM_REMOVE, &abd);
    }
}

// Function to set the position of the appbar
void SetAppBarPosition(HWND hwnd) {
    APPBARDATA abd;
    abd.cbSize = sizeof(APPBARDATA);
    abd.hWnd = hwnd;
    abd.uEdge = ABE_TOP; // Position at the top of the screen

    // Get the work area of the screen to calculate the appbar position
    RECT rc;
    SystemParametersInfo(SPI_GETWORKAREA, 0, &rc, 0);

    // Define the size of the appbar
    int appBarWidth = rc.right / 1; // Half the screen width
    int appBarHeight = 20; // Fixed height

    // Center the appbar at the top
    abd.rc.left = (rc.right - appBarWidth) / 2;
    abd.rc.top = 0;
    abd.rc.right = abd.rc.left + appBarWidth;
    abd.rc.bottom = appBarHeight;

    // Query the system for an approved size and position
    SHAppBarMessage(ABM_QUERYPOS, &abd);
    SHAppBarMessage(ABM_SETPOS, &abd);

    // Adjust the window size based on the approved position
    MoveWindow(hwnd, abd.rc.left, abd.rc.top, abd.rc.right - abd.rc.left, abd.rc.bottom - abd.rc.top, TRUE);
}

LRESULT CALLBACK WindowProcedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    static HFONT hFont = NULL; // Handle to the font
    switch (msg) {
        case WM_CREATE:
            hFont = CreateFont(14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, ANSI_CHARSET,
                               OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                               DEFAULT_PITCH | FF_SWISS, "Arial");
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            SelectObject(hdc, hFont); // Use the custom font
            RECT rect;
            GetClientRect(hwnd, &rect);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(255, 255, 255)); // White text

            // Hostname
            std::string hostname = getHostname();
            TextOut(hdc, 10, 2, hostname.c_str(), hostname.length()); // Minimized vertical padding

            // IP Address
            std::string ip = getIP();
            SIZE size;
            GetTextExtentPoint32(hdc, ip.c_str(), ip.length(), &size);
            TextOut(hdc, rect.right - size.cx - 10, 2, ip.c_str(), ip.length()); // Minimized vertical padding

            EndPaint(hwnd, &ps);
            break;
        }
        case WM_DESTROY:
            if (hFont) {
                DeleteObject(hFont); // Clean up the font object
            }
            RegisterAppBar(hwnd, FALSE); // Unregister the appbar
            PostQuitMessage(0);
            break;
        default:
            return DefWindowProc(hwnd, msg, wp, lp);
    }
    return 0;
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrevInst, LPSTR args, int ncmdshow) {
    WNDCLASSW wc = {0};
    wc.hbrBackground = CreateSolidBrush(RGB(0, 0, 255)); // Blue background
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hInstance = hInst;
    wc.lpszClassName = L"myWindowClass";
    wc.lpfnWndProc = WindowProcedure;

    if (!RegisterClassW(&wc))
        return -1;

    int appBarWidth = GetSystemMetrics(SM_CXSCREEN) / 2;
    int appBarHeight = 20; // Desired height of the banner

    HWND hwnd = CreateWindowW(L"myWindowClass", L"System Information Banner", WS_POPUP | WS_VISIBLE, 0, 0, appBarWidth, appBarHeight, NULL, NULL, hInst, NULL);
    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, appBarWidth, appBarHeight, SWP_SHOWWINDOW);

    // Register as appbar before the message loop
    RegisterAppBar(hwnd, TRUE);
    SetAppBarPosition(hwnd);

    MSG msg = {0};
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return 0;
}