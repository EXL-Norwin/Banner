#include "Display.hpp"
#include <commdlg.h>
#include <shlobj.h>
#include <cstdio>
#include <shellapi.h> // Include for SHAppBarMessage
#include <string>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib") // Link against shell32.lib

#define IDT_INITIAL_POSITION_TIMER 1 // Timer ID

constexpr int bannerHeight = 18;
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
bool managedInstallation() {
    PWSTR folder = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_ProgramFiles, 0, nullptr, &folder)))
        return true; // Fail closed if Windows cannot resolve Program Files.
    auto installed = fs::path(folder) / L"EXL-Norwin Banner";
    CoTaskMemFree(folder);
    std::error_code error;
    return !_wcsicmp(directory.c_str(), installed.c_str()) ||
           fs::equivalent(directory, installed, error);
}

UINT_PTR CALLBACK colorTitle(HWND dialog, UINT message, WPARAM, LPARAM param) {
    if (message == WM_INITDIALOG) {
        auto options = reinterpret_cast<CHOOSECOLORW*>(param);
        SetWindowTextW(dialog, options->lCustData ? L"Banner Color - Administrator" :
                                                   L"Banner Color - Portable Preview");
        SetDlgItemTextW(dialog, IDOK, L"Apply");
    }
    return 0;
}

int chooseBannerColor(HWND owner, const wchar_t* executable) {
    const bool managed = managedInstallation();
    if (managed && !IsUserAnAdmin()) {
        SHELLEXECUTEINFOW launch{sizeof(launch)};
        launch.hwnd = owner;
        launch.lpVerb = L"runas";
        launch.lpFile = executable;
        launch.lpParameters = L"--settings";
        launch.lpDirectory = directory.c_str();
        launch.nShow = SW_SHOWNORMAL;
        if (ShellExecuteExW(&launch) || GetLastError() == ERROR_CANCELLED) return 0;
        MessageBoxW(owner, L"Windows could not open administrator settings.", L"Banner", MB_ICONERROR);
        return 1;
    }
    COLORREF palette[16] = {
        RGB(255,255,0), RGB(0,128,80), RGB(200,32,32), RGB(0,90,180),
        RGB(255,145,0), RGB(112,48,160), RGB(255,255,255), RGB(0,0,0),
        RGB(255,230,120), RGB(80,200,120), RGB(255,112,112), RGB(120,190,255),
        RGB(255,185,90), RGB(190,145,255), RGB(180,180,180), RGB(50,50,50)
    };
    auto target = directory / L"color.txt";
    CHOOSECOLORW dialog{sizeof(dialog)};
    dialog.hwndOwner = owner;
    dialog.rgbResult = nativeColor(banner::readColor(target));
    dialog.lpCustColors = palette;
    dialog.Flags = CC_RGBINIT | CC_FULLOPEN | CC_ENABLEHOOK;
    dialog.lpfnHook = colorTitle;
    dialog.lCustData = managed;
    if (!ChooseColorW(&dialog)) {
        if (!CommDlgExtendedError()) return 0;
        MessageBoxW(owner, L"Unable to open the color picker.", L"Banner", MB_ICONERROR);
        return 1;
    }

    char hex[9]{};
    auto rgb = dialog.rgbResult;
    std::snprintf(hex, sizeof hex, "#%02X%02X%02X\n", unsigned(GetRValue(rgb)),
                  unsigned(GetGValue(rgb)), unsigned(GetBValue(rgb)));
    auto temp = directory / (L"color-" + std::to_wstring(GetCurrentProcessId()) + L".tmp");
    HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD bytes = 0;
        bool written = WriteFile(file, hex, 8, &bytes, nullptr) && bytes == 8;
        if (CloseHandle(file) && written &&
            MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            if (owner) refresh(owner);
            return 0;
        }
        DeleteFileW(temp.c_str());
    }
    MessageBoxW(owner, L"Unable to save the color. Check folder permissions and try again.",
                L"Banner", MB_ICONERROR);
    return 1;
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
        case WM_RBUTTONUP: {
            auto exe = directory / L"Banner.exe";
            chooseBannerColor(hwnd, exe.c_str());
            return 0;
        }
        case WM_CREATE: {
            SetTimer(hwnd, 2, 5000, nullptr);
            hFont = CreateFont(bannerHeight - 3, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, ANSI_CHARSET,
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
    if (mode == "--settings") return chooseBannerColor(nullptr, path);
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
