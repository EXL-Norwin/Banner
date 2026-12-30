#include "Display.hpp"

namespace {
SERVICE_STATUS_HANDLE handle;
SERVICE_STATUS status{SERVICE_WIN32_OWN_PROCESS};
HANDLE stopEvent;
wchar_t serviceName[] = L"EXLNorwinBannerImages";

void report(DWORD state, DWORD error = NO_ERROR) {
    status.dwCurrentState = state;
    status.dwControlsAccepted = state == SERVICE_RUNNING ? SERVICE_ACCEPT_STOP : 0;
    status.dwWin32ExitCode = error;
    status.dwWaitHint = state == SERVICE_STOP_PENDING ? 5000 : 0;
    SetServiceStatus(handle, &status);
}

void WINAPI control(DWORD request) {
    if (request == SERVICE_CONTROL_STOP) SetEvent(stopEvent);
}

void WINAPI run(DWORD, LPWSTR*) {
    handle = RegisterServiceCtrlHandlerW(serviceName, control);
    if (!handle) return;
    stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!stopEvent) return report(SERVICE_STOPPED, GetLastError());
    ULONG_PTR token{};
    Gdiplus::GdiplusStartupInput input;
    if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok) {
        CloseHandle(stopEvent);
        return report(SERVICE_STOPPED, ERROR_DLL_INIT_FAILED);
    }
    report(SERVICE_RUNNING);
    banner::State last{};
    bool saved = false;
    do {
        auto state = readState();
        if (!saved || !(state == last)) {
            saved = saveSnapshot(state, directory / "Images");
            if (saved) last = state;
        }
    } while (WaitForSingleObject(stopEvent, 15000) == WAIT_TIMEOUT);
    report(SERVICE_STOP_PENDING);
    Gdiplus::GdiplusShutdown(token);
    CloseHandle(stopEvent);
    report(SERVICE_STOPPED);
}
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    wchar_t path[32768]{};
    if (!GetModuleFileNameW(nullptr, path, 32768)) return 1;
    directory = fs::path(path).parent_path();
    SERVICE_TABLE_ENTRYW services[] = {{serviceName, run}, {nullptr, nullptr}};
    return StartServiceCtrlDispatcherW(services) ? 0 : 1;
}
