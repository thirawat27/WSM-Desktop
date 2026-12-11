#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace wsm::runtime {
struct FocusBounds { int x, y, w, h, z; };
inline bool guest_point_covered(int x, int y, int z, const std::vector<FocusBounds>& windows) {
    for (const auto& w : windows)
        if (w.z > z && x >= w.x && y >= w.y && x < w.x + w.w && y < w.y + w.h) return true;
    return false;
}
// The largest size a Mac window may have: what fits on the Mac screen below its menu bar, and on the
// monitor. Windows shows Mac windows at its own scale: at 125% a Mac window 1920 points wide takes
// 2400 pixels, and the right part of it lay outside a 1920 pixel monitor.
inline std::pair<int,int> largest_window(int screen_w, int screen_h, int menubar, int monitor_w, int monitor_h, float scale) {
    const float k = scale > 0 ? scale : 1;
    return {std::min(screen_w, static_cast<int>(monitor_w / k)), std::min(screen_h - menubar, static_cast<int>(monitor_h / k))};
}
// A window's picture is cut out of the Mac screen where the window is. Whether those pixels are its
// own right now; if not, its last picture stays. Otherwise a window that just opened, just closed
// or just changed places with another showed a piece of the window behind it for a moment.
struct PictureState {
    bool app_window = true;        // not a menu
    bool shown = false;            // has a picture already
    bool missing = false;          // not in macOS' newest list: closing
    bool covered = false;          // partly behind a window of another app
    int64_t seen_ms = 0;           // since it appeared
    int64_t order_ms = 0;          // since the windows' order changed
    int64_t raise_ms = INT64_MAX;  // since WSM brought another window forward that overlaps this one
};
inline bool picture_is_its_own(const PictureState& s) {
    if (s.missing) return false;
    if (!s.shown) return s.seen_ms >= (s.app_window ? 160 : 60);
    return !(s.covered && s.order_ms < 250) && s.raise_ms >= 250;
}
// A full-screen app covers the Mac screen exactly, from its very top: not for resizing.
inline bool too_large(const FocusBounds& w, int screen_w, std::pair<int,int> largest) {
    if (w.x == 0 && w.y == 0 && w.w <= screen_w + 4) return false;
    return w.w > largest.first + 4 || w.h > largest.second + 4;
}

inline std::optional<std::pair<int,int>> visible_title_point(const FocusBounds& w,
    const std::vector<FocusBounds>& windows, int screen_w, int screen_h) {
    const int y = w.y + 8;
    if (w.h < 24 || y < 0 || y >= screen_h) return {};
    const auto usable = [&](int x) { return x >= 0 && x < screen_w && !guest_point_covered(x, y, w.z, windows); };
    const int center = w.x + w.w / 2;
    if (usable(center)) return std::pair{center,y};
    // Avoid the traffic lights and the outer rounded edge.
    for (int x = w.x + std::min(110, w.w / 2); x < w.x + w.w - 28; x += 16)
        if (usable(x)) return std::pair{x,y};
    return {};
}
}
