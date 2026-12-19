#pragma once
// The window list macOS' reporter sends: entries of wid|pid|layer|x|y|w|h|owner|bundle|parent,
// separated by ';'. The text can be damaged: ssh's own messages share the pipe with it, and macOS
// has reported bounds that are no numbers. Such an entry is left out; it used to end wsmd (the
// conversion threw on the reporter's thread).
#include <array>
#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace wsm::runtime {

struct ListedWindow {
    uint32_t wid = 0, pid = 0;
    int layer = 0, x = 0, y = 0, w = 0, h = 0;
    std::string owner, bundle;
    uint32_t parent = 0;
};

inline std::vector<ListedWindow> parse_window_list(std::string_view list) {
    constexpr int kFar = 1'000'000;   // no screen is this big: sums and scaled sizes stay within an int
    const auto number = [](std::string_view text, auto& out) {
        return std::from_chars(text.data(), text.data() + text.size(), out).ec == std::errc{};
    };
    const auto near_by = [&](int v) { return v > -kFar && v < kFar; };
    std::vector<ListedWindow> windows;
    while (!list.empty()) {
        const size_t end = list.find(';');
        std::string_view item = list.substr(0, end);
        list.remove_prefix(end == std::string_view::npos ? list.size() : end + 1);
        std::array<std::string_view, 10> f{};
        size_t n = 0;
        while (n < f.size()) {
            const size_t bar = item.find('|');
            f[n++] = item.substr(0, bar);
            if (bar == std::string_view::npos) break;
            item.remove_prefix(bar + 1);
        }
        if (n < 8) continue;
        ListedWindow g;
        if (!number(f[0], g.wid) || !number(f[1], g.pid) || !number(f[2], g.layer) || !number(f[3], g.x) ||
            !number(f[4], g.y) || !number(f[5], g.w) || !number(f[6], g.h)) continue;
        if (!near_by(g.x) || !near_by(g.y) || !near_by(g.w) || !near_by(g.h)) continue;
        g.owner = f[7];
        g.bundle = f[8];
        if (!number(f[9], g.parent)) g.parent = 0;
        windows.push_back(std::move(g));
    }
    return windows;
}

} // namespace wsm::runtime
