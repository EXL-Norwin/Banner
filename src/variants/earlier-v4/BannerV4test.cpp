#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>
#include <iostream>
#include <string>
#include <algorithm>
#include <shellapi.h>

#pragma comment(lib, "Ws2_32.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

#define IDT_INITIAL_POSITION_TIMER 2
#define MAX_SETUP_RETRIES 5

COLORREF g_BannerColor = RGB(0, 255, 0); // Banner RGB color code.
COLORREF g_TextColor = RGB(0, 0, 0); // Text RGB color code.
int setupRetryCount = 0;
const int bannerOriginalHeight = 20;
const int bannerHeight = bannerOriginalHeight * 2 / 3; // Set to two-thirds of original height

bool initWinsock() {
    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2,2), &wsaData);
    return result == 0;
}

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
                   [](unsigned char c){ return std::toupper(c); });
    return hostStr;
}

std::string getIP() {
    if (!initWinsock()) {
        return "Winsock init failed";
    }

    PIP_ADAPTER_INFO adapterInfo;
    PIP_ADAPTER_INFO adapter = nullptr;
    DWORD adapterInfoSize = sizeof(IP_ADAPTER_INFO);
    adapterInfo = (IP_ADAPTER_INFO *)malloc(adapterInfoSize);

    if (GetAdaptersInfo(adapterInfo, &adapterInfoSize) == ERROR_BUFFER_OVERFLOW) {
        free(adapterInfo);
        adapterInfo = (IP_ADAPTER_INFO *)malloc(adapterInfoSize);
    }

    if (GetAdaptersInfo(adapterInfo, &adapterInfoSize) == NO_ERROR) {
        adapter = adapterInfo;
        while (adapter) {
            std::string adapterName(adapter->AdapterName);
            std::string adapterDesc(adapter->Description);
            
            if (adapterDesc.find("VMware") == std::string::npos &&
                adapterDesc.find("vEthernet") == std::string::npos &&
                adapter->Type == MIB_IF_TYPE_ETHERNET) {
                
                if (adapter->IpAddressList.IpAddress.String[0] != '0') {
                    std::string ip = adapter->IpAddressList.IpAddress.String;
                    free(adapterInfo);
                    WSACleanup();
                    return ip;
                }
            }
            adapter = adapter->Next;
        }
    }
    
    free(adapterInfo);
    WSACleanup();
    return "IP retrieval failed";
}

void RegisterAppBar(HWND hwnd, BOOL fRegister) {
    APPBARDATA abd;
    abd.cbSize = sizeof(APPBARDATA);
    abd.hWnd = hwnd;
    if (fRegister) {
        SHAppBarMessage(ABM_NEW, &abd);
    } else {
        SHAppBarMessage(ABM_REMOVE, &abd);
    }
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
    SHAppBarMessage(ABM_QUERYPOS, &abd);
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
            RegisterAppBar(hwnd, TRUE);
            SetTimer(hwnd, IDT_INITIAL_POSITION_TIMER, 100, NULL); // Delay initial position
            return 0;

        case WM_DISPLAYCHANGE:
            // Display settings change, reset retry count
            setupRetryCount = 0;
            SetTimer(hwnd, IDT_INITIAL_POSITION_TIMER, 100, NULL);
            return 0;

        case WM_TIMER:
            if (wp == IDT_INITIAL_POSITION_TIMER) {
                SetAppBarPosition(hwnd);
                if (++setupRetryCount < MAX_SETUP_RETRIES) {
                    SetTimer(hwnd, IDT_INITIAL_POSITION_TIMER, 100, NULL); // Retry after 100 ms
                } else {
                    KillTimer(hwnd, IDT_INITIAL_POSITION_TIMER);
                }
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
            std::string hostname = getHostname();
            std::string ip = getIP();
            
            // Calculate text vertical position
            SIZE textSize;
            GetTextExtentPoint32(hdc, hostname.c_str(), hostname.length(), &textSize);
            int textYPos = (bannerHeight - textSize.cy) / 2;

            // Draw hostname
            TextOut(hdc, 10, textYPos, hostname.c_str(), hostname.length());

            // Draw IP address
            GetTextExtentPoint32(hdc, ip.c_str(), ip.length(), &textSize);
            TextOut(hdc, rect.right - textSize.cx - 10, textYPos, ip.c_str(), ip.length());
            EndPaint(hwnd, &ps);
            break;
        }

        case WM_DESTROY:
            if (hFont) {
                DeleteObject(hFont);
            }
            RegisterAppBar(hwnd, FALSE);
            PostQuitMessage(0);
            break;

        default:
            return DefWindowProc(hwnd, msg, wp, lp);
    }
    return 0;
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrevInst, LPSTR args, int ncmdshow) {
    WNDCLASSW wc = {0};
    wc.style = 0; // No extra window styles
    wc.lpfnWndProc = WindowProcedure;
    wc.hInstance = hInst;
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(g_BannerColor);
    wc.lpszMenuName = NULL;
    wc.lpszClassName = L"myWindowClass";
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;

    if (!RegisterClassW(&wc))
        return -1;

    HWND hwnd = CreateWindowExW(
        WS_EX_TOOLWINDOW,   // Extended window style for no taskbar icon
        L"myWindowClass",   // Class name
        L"System Information Banner", // Window title
        WS_POPUP | WS_VISIBLE, // Standard window style
        0,                    // Initial x position
        0,                    // Initial y position
        GetSystemMetrics(SM_CXSCREEN), // Width
        bannerHeight,         // Height set to two-thirds of original
        NULL,                 // Parent window (none)
        NULL,                 // Menu (none)
        hInst,                // Instance handle
        NULL                  // Additional application data
    );

    if (!hwnd) return -1;

    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, GetSystemMetrics(SM_CXSCREEN), bannerHeight, SWP_SHOWWINDOW);
    RegisterAppBar(hwnd, TRUE);
    SetAppBarPosition(hwnd);

    MSG msg = {0};
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return 0;
}
