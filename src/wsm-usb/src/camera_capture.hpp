#pragma once
#include "wsm/uvc_device.hpp"
#include <atomic>
#include <functional>
#include <memory>
#include <string>

namespace wsm::usb {
void log_line(const char* format, ...);

// One run of a Windows camera at one size. The thread owns itself: stop() only tells it to end,
// because a camera driver can take seconds to give up and QEMU's main loop must not wait.
class CameraCapture {
public:
    using Sink = std::function<void(Frame)>;
    // An empty link makes a moving test pattern.
    static std::shared_ptr<CameraCapture> start(std::wstring link, FrameSize size, Sink sink);
    void stop() { stopped_ = true; }
    bool stopped() const { return stopped_; }
    FrameSize size() const { return size_; }
private:
    void run();
    bool read_camera();
    void pattern(unsigned tick, bool unavailable);
    std::wstring link_;
    FrameSize size_{};
    Sink sink_;
    std::atomic<bool> stopped_{false};
};
}  // namespace wsm::usb
