#pragma once
// Full desktop mode: macOS's whole screen (Dock, menu bar, desktop) in one window of its own, as
// in any VM program, instead of each Mac app in a Windows window. reims-vgpu draws that window
// itself from the GPU (REIMS_VGPU_WINDOW=1) and the guest follows its size, so nothing is copied
// through VNC. The choice is kept in runtime\config\desktop-mode and applies at a macOS start. WSM
// 0.2.9 keeps its own Mac mode in the same file, as "on".
#include <cstdint>
#include <string>
#include <string_view>

namespace wsm::runtime {

enum class DesktopMode { Off, Window, Fullscreen };

inline DesktopMode parse_desktop_mode(std::string_view text) {
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ')) text.remove_suffix(1);
    if (text == "window" || text == "on") return DesktopMode::Window;
    if (text == "fullscreen") return DesktopMode::Fullscreen;
    return DesktopMode::Off;
}

inline const char* desktop_mode_name(DesktopMode mode) {
    return mode == DesktopMode::Window ? "window" : mode == DesktopMode::Fullscreen ? "fullscreen" : "off";
}

inline bool valid_desktop_mode(std::string_view text) {
    return text == "off" || text == "window" || text == "fullscreen";
}

// Setup gives macOS 5 GB, enough for a few app windows with its services off. A whole desktop has
// them on: 8 GB on PCs with 24 GB or more. Only the default is raised, never a size the user chose.
inline uint64_t desktop_memory_mib(uint64_t host_mib, uint64_t current_mib) {
    return current_mib == 5120 && host_mib >= 24 * 1024 ? 8192 : current_mib;
}

// Back to app windows: undoes that raise. `saved` is the size noted when the desktop raised it
// (empty: it didn't); a size the user chose since then stays.
inline uint64_t app_windows_memory_mib(uint64_t current_mib, std::string_view saved, uint64_t host_mib) {
    uint64_t before = 0;
    for (char c : saved) { if (c < '0' || c > '9') break; before = before * 10 + static_cast<uint64_t>(c - '0'); if (before > 1048576) return current_mib; }
    return before && desktop_memory_mib(host_mib, before) == current_mib ? before : current_mib;
}

// App windows on the GPU: reims-vgpu draws the Mac screen into a window nobody sees, and Windows 11
// hands its pictures over as textures. The guest takes that window's size, and Windows makes no
// window larger than the monitor; then, and on Windows 10 (a yellow frame around the source), the
// pictures come through VNC as before.
inline bool gpu_app_windows(bool reims_graphics, unsigned windows_build, std::string_view resolution, int monitor_w, int monitor_h) {
    const auto x = resolution.find('x');
    if (!reims_graphics || windows_build < 22000 || x == std::string_view::npos) return false;
    int w = 0, h = 0;
    for (char c : resolution.substr(0, x)) { if (c < '0' || c > '9' || w > 99999) return false; w = w * 10 + (c - '0'); }
    for (char c : resolution.substr(x + 1)) { if (c < '0' || c > '9' || h > 99999) return false; h = h * 10 + (c - '0'); }
    return w > 0 && h > 0 && w <= monitor_w && h + 48 <= monitor_h;       // 48: its title bar
}

// "<width>x<height>": width a multiple of 16 and height even, as reims-vgpu rounds them.
inline bool valid_display_resolution(std::string_view text) {
    const auto x = text.find('x');
    if (x == std::string_view::npos) return false;
    auto number = [](std::string_view s) {
        if (s.empty() || s.size() > 4) return 0;
        int v = 0;
        for (char c : s) { if (c < '0' || c > '9') return 0; v = v * 10 + (c - '0'); }
        return v;
    };
    const int w = number(text.substr(0, x)), h = number(text.substr(x + 1));
    return w >= 1024 && w <= 7680 && h >= 720 && h <= 4320 && w % 16 == 0 && h % 2 == 0;
}

} // namespace wsm::runtime
