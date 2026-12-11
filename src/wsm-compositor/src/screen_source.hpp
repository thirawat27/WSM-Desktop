#pragma once
// The Mac screen as a texture on the GPU. reims-vgpu draws it into a window of its own; Windows hands
// us that window's pictures (Windows.Graphics.Capture) without a detour through main memory.
#include <windows.h>
#include <d3d11.h>
#include <functional>
#include <memory>
#include <string>
#include <cstdint>

namespace wsm::compositor {

class ScreenSource {
public:
    ScreenSource();
    ~ScreenSource();
    // `on_picture` is called from another thread when a new picture is ready.
    bool start(ID3D11Device* device, HWND window, std::function<void()> on_picture, std::string& err);
    void stop();
    HWND window() const;            // null: not running, or the window is gone
    // Runs `use` with the newest picture (its client area only) while nothing writes to it.
    // `until`: the newest one that had arrived by then (ms of the steady clock), from the last moments.
    struct Which { uint64_t number = 0; bool newest = false; };
    bool with_picture(const std::function<void(ID3D11Texture2D*, UINT width, UINT height, const Which&)>& use,
                      int64_t until = INT64_MAX) const;
    int64_t next_picture_ms(int64_t after) const;       // when the first one later than this arrived; INT64_MAX: none

private:
    struct Impl;
    std::shared_ptr<Impl> impl_;
};

}  // namespace wsm::compositor
