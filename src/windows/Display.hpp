#pragma once
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <gdiplus.h>
#include <vector>
#include "banner.hpp"

namespace fs = std::filesystem;
inline fs::path directory;

inline std::string address() {
    ULONG size = 16384;
    std::vector<unsigned char> buffer(size);
    for (int attempt = 0; attempt < 3; ++attempt) {
        buffer.resize(size);
        auto first = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buffer.data());
        auto result = GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_GATEWAYS, nullptr, first, &size);
        if (result == ERROR_BUFFER_OVERFLOW) continue;
        if (result != NO_ERROR) break;
        std::string fallback;
        for (auto a = first; a; a = a->Next) {
            if (a->OperStatus != IfOperStatusUp || a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
            for (auto u = a->FirstUnicastAddress; u; u = u->Next) {
                if (u->DadState != IpDadStatePreferred) continue;
                auto ip = reinterpret_cast<sockaddr_in*>(u->Address.lpSockaddr);
                char text[INET_ADDRSTRLEN]{};
                if (!ip || !InetNtopA(AF_INET, &ip->sin_addr, text, sizeof(text))) continue;
                if (a->FirstGatewayAddress) return text;
                if (fallback.empty()) fallback = text;
            }
        }
        if (!fallback.empty()) return fallback;
        break;
    }
    return "Offline";
}

inline banner::State readState() {
    char host[MAX_COMPUTERNAME_LENGTH+1]{};
    DWORD size = sizeof host;
    if (!GetComputerNameA(host, &size)) return {"Unknown", address(), banner::readColor(directory / "color.txt")};
    return {host, address(), banner::readColor(directory / "color.txt")};
}

inline bool saveSnapshot(const banner::State& s, const fs::path& output) {
    using namespace Gdiplus;
    using namespace banner;
    Bitmap image(width, depth, PixelFormat24bppRGB);
    {
        Graphics g(&image);
        SolidBrush bg(Color(0xff000000 | s.color));
        SolidBrush fg(Color(0xff000000 | foreground(s.color)));
        Font font(L"Segoe UI", 24, FontStyleBold, UnitPixel);
        if (g.Clear(Color(20,31,48)) != Ok ||
            g.FillRectangle(&bg, 0, stripY, width, stripHeight) != Ok) return false;
        StringFormat format;
        format.SetLineAlignment(StringAlignmentCenter);
        RectF rect(96, stripY, width-192, stripHeight);
        std::wstring host(s.host.begin(), s.host.end()), ip(s.ip.begin(), s.ip.end());
        if (g.DrawString(host.c_str(), -1, &font, rect, &format, &fg) != Ok) return false;
        format.SetAlignment(StringAlignmentFar);
        if (g.DrawString(ip.c_str(), -1, &font, rect, &format, &fg) != Ok) return false;
    }
    const CLSID png = {0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    auto temp = output / L"Banner.tmp";
    return image.Save(temp.c_str(), &png) == Ok &&
        MoveFileExW(temp.c_str(), (output / L"Banner.png").c_str(), MOVEFILE_REPLACE_EXISTING);
}
inline bool snapshot(const banner::State& s) { return saveSnapshot(s, directory); }
