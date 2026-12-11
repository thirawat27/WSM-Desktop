#pragma once
// Pictures on the clipboard: Windows programs use bitmaps (or PNG), Mac apps PNG.
#include <windows.h>
#include <string>

namespace wsm::services {

// Both return an empty string if the picture can't be read.
std::string png_of_bitmap(HBITMAP bitmap);
std::string dib_of_png(const std::string& png);      // CF_DIB: header and rows, bottom first, without alpha

}  // namespace wsm::services
