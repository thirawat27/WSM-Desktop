// Pictures between Windows' bitmaps and the PNG that Mac apps use. Doesn't touch the clipboard.
#include "wsm/clipboard_image.hpp"
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>

static int failures = 0;
#define CHECK(x) do { if (!(x)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static HBITMAP bitmap(int w, int h, bool top_down) {
    BITMAPINFO bi{};
    bi.bmiHeader = {sizeof(BITMAPINFOHEADER), w, top_down ? -h : h, 1, 32, BI_RGB};
    void* bits = nullptr;
    HBITMAP b = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    auto* p = static_cast<uint32_t*>(bits);
    // Alpha 0 everywhere, as GDI leaves it.
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) p[(top_down ? y : h - 1 - y) * w + x] = static_cast<uint32_t>((x * 5 & 255) << 16 | (y * 7 & 255) << 8 | ((x + y) & 255));
    return b;
}

int main() {
    using namespace wsm::services;
    for (const bool top_down : {false, true}) {
        const int w = 53, h = 31;          // rows that need padding
        HBITMAP b = bitmap(w, h, top_down);
        const std::string png = png_of_bitmap(b);
        DeleteObject(b);
        CHECK(png.size() > 60 && png.compare(0, 4, "\x89PNG") == 0);
        const std::string dib = dib_of_png(png);
        BITMAPINFOHEADER head{};
        CHECK(dib.size() >= sizeof head);
        if (dib.size() < sizeof head) continue;
        std::memcpy(&head, dib.data(), sizeof head);
        CHECK(head.biWidth == w && head.biHeight == h && head.biBitCount == 24 && head.biCompression == BI_RGB);
        const size_t stride = (w * 3 + 3) & ~3;
        CHECK(dib.size() == sizeof head + stride * h);
        int wrong = 0;
        for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
            const auto* p = reinterpret_cast<const uint8_t*>(dib.data()) + sizeof head + stride * (h - 1 - y) + x * 3;
            wrong += p[2] != (x * 5 & 255) || p[1] != (y * 7 & 255) || p[0] != ((x + y) & 255);
        }
        CHECK(wrong == 0);
    }
    CHECK(png_of_bitmap(nullptr).empty());
    CHECK(dib_of_png("").empty() && dib_of_png("\x89PNG\r\n\x1a\nrubbish that is no picture").empty());
    printf(failures ? "%d failures\n" : "all passed\n", failures);
    return failures != 0;
}
