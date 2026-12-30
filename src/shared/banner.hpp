#pragma once
#include <charconv>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

namespace banner {
constexpr int height = 24;
constexpr int width = 1920, depth = 1080, stripY = 72, stripHeight = 44;
constexpr unsigned yellow = 0xffff00;

inline unsigned parse(const std::string& value) {
    if (value.size() != 7 || value.front() != '#') return yellow;
    unsigned color = 0;
    auto end = value.data() + value.size();
    auto result = std::from_chars(value.data()+1, end, color, 16);
    return result.ec == std::errc{} && result.ptr == end ? color : yellow;
}

inline unsigned foreground(unsigned rgb) {
    return (rgb >> 16)*299 + ((rgb >> 8)&255)*587 + (rgb&255)*114 >= 128000
        ? 0 : 0xffffff;
}

struct State {
    std::string host, ip;
    unsigned color;
    bool operator==(const State& b) const {
        return host == b.host && ip == b.ip && color == b.color;
    }
};

inline unsigned readColor(const std::filesystem::path& file) {
    std::ifstream input(file);
    std::string line;
    input >> line;
    return parse(line);
}

// Only publish a complete PNG. A failed refresh leaves the previous snapshot intact.
template<class Read, class Draw>
int render(bool watch, Read read, Draw draw) {
    State last{};
    bool published = false;
    do {
        auto current = read();
        if (!published || !(current == last)) {
            published = draw(current);
            if (!published && !watch) return 1;
            if (published) last = current;
        }
        if (watch) std::this_thread::sleep_for(std::chrono::seconds(15));
    } while (watch);
    return 0;
}
}
