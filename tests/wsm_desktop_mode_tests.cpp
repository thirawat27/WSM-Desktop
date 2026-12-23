// Full desktop mode: settings parsing, memory for a whole desktop and the Mac screen sizes allowed.
#include "wsm/desktop_mode.hpp"
#include "wsm/runtime_idle.hpp"

#include <cstdio>

using namespace wsm::runtime;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

int main() {
    // The marker file; anything unknown (or no file) is WSM's normal app-window mode.
    CHECK(parse_desktop_mode("window\n") == DesktopMode::Window);
    CHECK(parse_desktop_mode("fullscreen\r\n") == DesktopMode::Fullscreen);
    CHECK(parse_desktop_mode("on\n") == DesktopMode::Window);   // Mac mode of WSM 0.2.9
    CHECK(parse_desktop_mode("off") == DesktopMode::Off);
    CHECK(parse_desktop_mode("") == DesktopMode::Off);
    CHECK(parse_desktop_mode("nonsense") == DesktopMode::Off);
    CHECK(parse_desktop_mode(desktop_mode_name(DesktopMode::Fullscreen)) == DesktopMode::Fullscreen);
    CHECK(valid_desktop_mode("off") && valid_desktop_mode("window") && valid_desktop_mode("fullscreen"));
    CHECK(!valid_desktop_mode("") && !valid_desktop_mode("window --env X=1"));

    // A whole desktop gets 8 GB where the PC has room; a size the user chose is never changed.
    CHECK(desktop_memory_mib(32060, 5120) == 8192);
    CHECK(desktop_memory_mib(16 * 1024, 5120) == 5120);
    CHECK(desktop_memory_mib(8 * 1024, 4096) == 4096);
    CHECK(desktop_memory_mib(32060, 12288) == 12288);
    CHECK(desktop_memory_mib(32060, 6144) == 6144);

    // Back to the original app windows: the size from before the desktop, unless the user has
    // chosen another one since.
    CHECK(app_windows_memory_mib(8192, "5120\n", 32060) == 5120);
    CHECK(app_windows_memory_mib(12288, "5120\n", 32060) == 12288);
    CHECK(app_windows_memory_mib(8192, "", 32060) == 8192);
    CHECK(app_windows_memory_mib(8192, "junk", 32060) == 8192);

    // Any sensible screen size, and nothing that could reach reims-ctl's command line.
    CHECK(valid_display_resolution("1920x1080"));
    CHECK(valid_display_resolution("1920x1200"));
    CHECK(valid_display_resolution("3440x1440"));
    CHECK(valid_display_resolution("7680x4320"));
    CHECK(!valid_display_resolution("640x480"));
    CHECK(!valid_display_resolution("9999x9999"));
    CHECK(!valid_display_resolution("1921x1080"));   // reims-vgpu rounds widths to 16
    CHECK(!valid_display_resolution("1920x1081"));
    CHECK(!valid_display_resolution("1920x1080 --force"));
    CHECK(!valid_display_resolution("1920"));
    CHECK(!valid_display_resolution("x1080"));
    CHECK(!valid_display_resolution("99999999999x1080"));

    // App windows through the GPU: Windows 11, GPU acceleration, and a Mac screen the monitor has room for.
    CHECK(gpu_app_windows(true, 26300, "1920x1080", 1920, 1200));
    CHECK(!gpu_app_windows(true, 26300, "1920x1200", 1920, 1200));
    CHECK(!gpu_app_windows(true, 26300, "3840x2160", 1920, 1200));
    CHECK(!gpu_app_windows(true, 19045, "1920x1080", 1920, 1200));
    CHECK(!gpu_app_windows(false, 26300, "1920x1080", 1920, 1200));
    CHECK(!gpu_app_windows(true, 26300, "", 1920, 1200) && !gpu_app_windows(true, 26300, "x", 1920, 1200));

    // The desktop is never paused for having no streamed app windows.
    CHECK(runtime_idle_ready(true, true, 0, false, 200000));
    CHECK(!runtime_idle_ready(true, true, 0, false, 200000, true));

    if (!failures) std::puts("desktop mode tests passed");
    return failures ? 1 : 0;
}
