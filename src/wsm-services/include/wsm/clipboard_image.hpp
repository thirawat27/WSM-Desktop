#pragma once
// Pictures on the clipboard: Windows programs use bitmaps (or PNG), Mac apps PNG.
#include <windows.h>
#include <cstdint>
#include <string>
#include <vector>

namespace wsm::services {

// Both return an empty string if the picture can't be read.
std::string png_of_bitmap(HBITMAP bitmap);
std::string dib_of_png(const std::string& png);      // CF_DIB: header and rows, bottom first, without alpha

// Straight (not premultiplied) BGRA, rows from the top; empty if it can't be read or is larger than `most` a side.
std::vector<uint8_t> bgra_of_png(const std::string& png, int& width, int& height, int most);

}  // namespace wsm::services
