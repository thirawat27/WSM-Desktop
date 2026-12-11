#pragma once
// Which Mac windows get a window of their own on Windows.
//
// macOS tells which window another one belongs to (kWindowScript asks its window server; that needs
// no permission). A sheet, popover, list or bubble is part of its window, not a second window of the
// app: inside it, the window's own picture already shows it and nothing is made for it; where it
// sticks out, it gets a Windows window that its window owns, without a taskbar button.
#include <cstdint>
#include <map>

namespace wsm::runtime {

struct TreeWindow {
    uint32_t wid = 0, pid = 0;
    uint32_t parent = 0;          // as macOS reports it; 0: none, or not known
    int layer = 0;
    int x = 0, y = 0, w = 0, h = 0, z = 0;
};

inline constexpr bool tree_app_layer(int layer) { return layer >= 0 && layer < 20; }

// Chrome's status line starts one point left of and below its window.
inline bool inside_window(const TreeWindow& c, const TreeWindow& p, int slack = 3) {
    return c.x >= p.x - slack && c.y >= p.y - slack && c.x + c.w <= p.x + p.w + slack && c.y + c.h <= p.y + p.h + slack;
}

// The window `c` belongs to, always one that has no owner itself; 0 for a window of its own.
inline uint32_t owner_window(const TreeWindow& c, const std::map<uint32_t, TreeWindow>& all) {
    uint32_t at = c.parent;
    for (int depth = 0; at && depth < 16; ++depth) {
        const auto p = all.find(at);
        if (p == all.end() || p->second.pid != c.pid || p->first == c.wid) break;
        if (!p->second.parent || !all.count(p->second.parent)) return at;
        at = p->second.parent;
    }
    if (tree_app_layer(c.layer)) {
        // macOS names no parent for some lists that hang from a toolbar (Safari's address bar
        // suggestions, #162): small, inside another window of the app, near its top.
        if (c.layer != 0) return 0;
        for (const auto& [wid, p] : all)
            if (wid != c.wid && p.pid == c.pid && p.layer == 0 && !p.parent && p.z < c.z && inside_window(c, p) &&
                c.y - p.y <= 140 && 2ll * c.w * c.h < 1ll * p.w * p.h) return wid;
        return 0;
    }
    // A menu: of the app's window in front.
    const TreeWindow* front = nullptr;
    for (const auto& [wid, p] : all)
        if (p.pid == c.pid && tree_app_layer(p.layer) && !p.parent && (!front || p.z > front->z)) front = &p;
    if (!front) return 0;
    const uint32_t of_list = owner_window(*front, all);      // a menu over such a list
    return of_list ? of_list : front->wid;
}

// A bubble can be there before its window (Chrome's "Restore pages?"): not shown on its own meanwhile.
inline bool waits_for_parent(const TreeWindow& c, const std::map<uint32_t, TreeWindow>& all, int64_t seen_ms) {
    return c.parent && !all.count(c.parent) && seen_ms < 3000;
}

}  // namespace wsm::runtime
