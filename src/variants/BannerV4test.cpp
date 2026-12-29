#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>
#include <iostream>
#include <string>
#include <algorithm>
#include <shellapi.h>
#include <cstdio>
#include <memory>
#include <array>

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

// Global variables to store the retrieved IP and hostname
std::string g_ip = "IP retrieval or resolution failed";
std::string g_hostname = "Hostname retrieval failed";

bool initWinsock() {
    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    return result == 0;
}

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
                   [](unsigned char c) { return std::toupper(c); });
    return hostStr;
}

std::string getIP() {
    if (!initWinsock()) {
        return "Winsock init failed";
    }

    // Retrieve the hostname and run nslookup on it
    std::string hostname = getHostname();
    std::cout << "Hostname: " << hostname << std::endl;

    std::string nslookupResult = execCommand("nslookup " + hostname);
    std::cout << "Nslookup Result: " << nslookupResult << std::endl;

    // Find the actual IP address for the hostname (ignore DNS server IP)
    std::string nslookupIP;
    size_t pos = nslookupResult.find(hostname);
    if (pos != std::string::npos) {
        pos = nslookupResult.find("Address: ", pos);
        if (pos != std::string::npos) {
            pos += 9; // Move past "Address: "
            size_t endPos = nslookupResult.find("\n", pos);
            nslookupIP = nslookupResult.substr(pos, endPos - pos);
        }
    }

    std::cout << "Resolved IP from Nslookup: " << nslookupIP << std::endl;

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
            std::string adapterDesc(adapter->Description);

            std::cout << "Checking adapter: " << adapterDesc << std::endl;

            if (adapterDesc.find("VMware") == std::string::npos &&
                adapterDesc.find("vEthernet") == std::string::npos &&
                adapter->Type == MIB_IF_TYPE_ETHERNET) {

                std::string adapterIP = adapter->IpAddressList.IpAddress.String;
                std::cout << "Adapter IP: " << adapterIP << std::endl;

                // If the adapter IP matches the resolved IP, update the global variable
                if (adapterIP == nslookupIP) {
                    std::cout << "Matching IP found: " << adapterIP << std::endl;
                    g_ip = adapterIP;  // Update the global IP variable
                    break;  // Break the loop since we found the correct IP
                }
            }
            adapter = adapter->Next;
        }
    }

    free(adapterInfo);
    WSACleanup();
    return g_ip;  // Return the global IP (updated or default)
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

    // Perform IP and hostname lookup before window creation
    g_hostname = getHostname();
    g_ip = getIP();  // Ensure global IP is updated

    std::cout << "Global Hostname: " << g_hostname << std::endl;
    std::cout << "Global IP: " << g_ip << std::endl;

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
