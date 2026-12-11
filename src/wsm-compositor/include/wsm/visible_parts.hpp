#pragma once
// The parts of a w x h area that none of the covering rectangles touch.
#include <algorithm>
#include <vector>

namespace wsm::compositor {

template <typename Rect>
std::vector<Rect> visible_parts(int w, int h, const std::vector<Rect>& covered) {
    std::vector<Rect> parts{{0, 0, w, h}};
    for (const Rect& c : covered) {
        std::vector<Rect> next;
        for (const Rect& p : parts) {
            const int x0 = std::max(p.x0, c.x0), y0 = std::max(p.y0, c.y0), x1 = std::min(p.x1, c.x1), y1 = std::min(p.y1, c.y1);
            if (x0 >= x1 || y0 >= y1) { next.push_back(p); continue; }
            if (p.y0 < y0) next.push_back({p.x0, p.y0, p.x1, y0});
            if (y1 < p.y1) next.push_back({p.x0, y1, p.x1, p.y1});
            if (p.x0 < x0) next.push_back({p.x0, y0, x0, y1});
            if (x1 < p.x1) next.push_back({x1, y0, p.x1, y1});
        }
        parts = std::move(next);
    }
    return parts;
}

}  // namespace wsm::compositor
