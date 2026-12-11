#pragma once
// A USB video camera (UVC 1.0) that exists only in memory: its descriptors, the answers to its
// control requests, and the packing of frames into bulk payloads. No Windows or libusb here, so
// the tests drive it directly. Callers hold their own lock.
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace wsm::usb {

struct FrameSize { uint16_t width, height; };
// YUY2, two bytes a pixel: what every macOS version takes from a UVC camera without a decoder.
inline constexpr FrameSize kFrameSizes[] = {{1280, 720}, {640, 480}, {1920, 1080}};
inline constexpr uint8_t kFrameSizeCount = sizeof kFrameSizes / sizeof *kFrameSizes;
inline constexpr uint32_t kFrameInterval = 333333;      // 100 ns units: 30 frames a second
inline constexpr uint8_t kStreamEndpoint = 0x81;
inline constexpr uint32_t kPayloadHeader = 2;
// A 1080p frame in three payloads. QEMU collects finished reads every 10 ms on Windows: in four (1 MB)
// macOS got 22 frames a second, in three it gets 29. macOS never starts reading when a payload
// is 2 MB or more: the picture stays black.
inline constexpr uint32_t kMaxPayload = 1920 * 1080 * 2 / 3 + kPayloadHeader;
inline constexpr size_t kProbeSize = 26;

inline uint32_t frame_bytes(FrameSize s) { return uint32_t(s.width) * s.height * 2; }

using Frame = std::shared_ptr<const std::vector<uint8_t>>;

class UvcDevice {
public:
    explicit UvcDevice(std::string name) : name_(std::move(name)) { set_frame_index(1); commit_ = probe_; build(); }

    const std::string& name() const { return name_; }
    const std::vector<uint8_t>& device_descriptor() const { return device_; }
    const std::vector<uint8_t>& config_descriptor() const { return config_; }
    FrameSize committed_size() const { return kFrameSizes[commit_[3] - 1]; }
    // Counts commits, so a capture knows when the size it opened with may be out of date.
    unsigned commits() const { return commits_; }
    unsigned frames_sent() const { return sent_; }

    // A control request on endpoint 0. IN fills `out` (the caller cuts it to wLength). False: STALL.
    bool control(uint8_t type, uint8_t request, uint16_t value, uint16_t index,
                 const uint8_t* data, size_t length, std::vector<uint8_t>& out) {
        out.clear();
        if (type == 0x80 && request == 6) return descriptor(uint8_t(value >> 8), uint8_t(value), out);
        if ((type & 0xE0) == 0x80 && request == 0) { out = {0, 0}; return true; }     // GET_STATUS
        if (type == 0x80 && request == 8) { out = {1}; return true; }                 // GET_CONFIGURATION
        if (type == 0x81 && request == 10) { out = {0}; return true; }                // GET_INTERFACE
        if ((type & 0xE0) == 0 && (request == 1 || request == 3)) return true;        // CLEAR/SET_FEATURE
        if ((type & 0x7F) != 0x21) return false;
        const uint8_t iface = uint8_t(index), entity = uint8_t(index >> 8), selector = uint8_t(value >> 8);
        if (iface == 1 && entity == 0 && (selector == 1 || selector == 2))
            return negotiate(selector == 2, request, data, length, out);
        if (iface == 0 && entity == 0 && selector == 2 && request == 0x81) { out = {0}; return true; } // no error
        return false;
    }

    // The newest frame wins: one not yet started is replaced, so a slow guest lags by at most one.
    void offer(Frame f) { if (f && !f->empty()) next_ = std::move(f); }
    void stop() { next_.reset(); frame_.reset(); offset_ = payload_left_ = payload_sent_ = 0; owe_empty_ = false; }
    bool has_data() const { return frame_ || next_ || owe_empty_; }

    // Fills one bulk IN transfer. 0: nothing to send yet, or `empty` is set and a transfer without
    // data is due: it ends a payload whose last read was full.
    size_t fill(uint8_t* out, size_t capacity, bool* empty = nullptr) {
        size_t done = 0;
        if (empty) *empty = false;
        if (owe_empty_) { owe_empty_ = false; if (empty) *empty = true; return 0; }
        if (!frame_) {
            if (!next_) return 0;
            frame_ = std::move(next_); next_.reset();
            offset_ = 0; payload_left_ = 0; fid_ ^= 1;
        }
        if (payload_left_ == 0) {                        // a payload starts at a transfer's start
            if (capacity <= kPayloadHeader) return 0;
            const size_t rest = frame_->size() - offset_;
            payload_left_ = std::min<size_t>(rest, kMaxPayload - kPayloadHeader);
            out[0] = uint8_t(kPayloadHeader);
            out[1] = uint8_t(0x80 | fid_ | (payload_left_ == rest ? 2 : 0));
            done = kPayloadHeader; payload_sent_ = 0;
        }
        const size_t n = std::min(payload_left_, capacity - done);
        memcpy(out + done, frame_->data() + offset_, n);
        offset_ += n; payload_left_ -= n; done += n; payload_sent_ += done;
        owe_empty_ = payload_left_ == 0 && done == capacity && payload_sent_ < kMaxPayload;
        if (offset_ == frame_->size()) { frame_.reset(); ++sent_; }
        return done;
    }

private:
    static void u16(std::vector<uint8_t>& v, uint32_t n) { v.push_back(uint8_t(n)); v.push_back(uint8_t(n >> 8)); }
    static void u32(std::vector<uint8_t>& v, uint32_t n) { u16(v, n); u16(v, n >> 16); }
    static void put(std::vector<uint8_t>& v, std::initializer_list<int> b) { for (int x : b) v.push_back(uint8_t(x)); }
    void put32(size_t at, uint32_t n) { for (int i = 0; i < 4; ++i) probe_[at + i] = uint8_t(n >> (8 * i)); }

    void set_frame_index(uint8_t index) {
        probe_.assign(kProbeSize, 0);
        probe_[0] = 1;                                   // dwFrameInterval is kept fixed
        probe_[2] = 1; probe_[3] = index;
        put32(4, kFrameInterval);
        put32(18, frame_bytes(kFrameSizes[index - 1]));
        put32(22, kMaxPayload);
    }

    bool negotiate(bool commit, uint8_t request, const uint8_t* data, size_t length, std::vector<uint8_t>& out) {
        switch (request) {
        case 0x01: {                                     // SET_CUR
            if (!data || length < 4) return false;
            const uint8_t index = data[3];
            if (index > kFrameSizeCount || data[2] > 1) return false;
            set_frame_index(index ? index : 1);
            if (commit) { commit_ = probe_; ++commits_; stop(); }
            return true;
        }
        case 0x81: out = commit ? commit_ : probe_; return true;                      // GET_CUR
        case 0x82: case 0x83: case 0x87: {                                            // GET_MIN, MAX, DEF
            if (commit) return false;
            const auto kept = probe_; set_frame_index(1); out = probe_; probe_ = kept;
            return true;
        }
        case 0x85: out = {uint8_t(kProbeSize), 0}; return true;                       // GET_LEN
        case 0x86: out = {3}; return true;                                            // GET_INFO: get and set
        default: return false;
        }
    }

    bool descriptor(uint8_t kind, uint8_t index, std::vector<uint8_t>& out) const {
        if (kind == 1 && index == 0) { out = device_; return true; }
        if (kind == 2 && index == 0) { out = config_; return true; }
        if (kind != 3) return false;                     // no BOS, no other speed
        if (index == 0) { out = {4, 3, 9, 4}; return true; }
        std::string s = index == 1 ? "WSM-Desktop" : index == 2 ? name_ : "";
        if (s.empty()) return false;
        const auto text = utf16(s);
        out = {uint8_t(2 + text.size() * 2), 3};
        for (uint16_t c : text) u16(out, c);
        return true;
    }

    // UTF-8 to UTF-16, at most the 126 units one string descriptor holds.
    static std::vector<uint16_t> utf16(const std::string& s) {
        std::vector<uint16_t> r;
        for (size_t i = 0; i < s.size() && r.size() < 125;) {
            const uint8_t c = uint8_t(s[i]);
            const int more = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
            if (more < 0 || i + more >= s.size()) { r.push_back('?'); ++i; continue; }
            uint32_t p = more == 0 ? c : c & (0x3F >> more);
            for (int k = 1; k <= more; ++k) p = p << 6 | (uint8_t(s[i + k]) & 0x3F);
            i += more + 1;
            if (p < 0x10000) r.push_back(uint16_t(p));
            else { p -= 0x10000; r.push_back(uint16_t(0xD800 | p >> 10)); r.push_back(uint16_t(0xDC00 | (p & 0x3FF))); }
        }
        return r;
    }

    void build() {
        // 1d6b:0102 is the Linux Foundation's "webcam gadget", the generic id for a software UVC camera.
        device_.clear();
        put(device_, {18, 1, 0x00, 0x02, 0xEF, 2, 1, 64, 0x6B, 0x1D, 0x02, 0x01, 0x00, 0x01, 1, 2, 0, 1});

        std::vector<uint8_t> vc;                         // class-specific VideoControl descriptors
        put(vc, {18, 0x24, 2, 1, 0x01, 0x02, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0});     // camera terminal 1
        put(vc, {9, 0x24, 3, 2, 0x01, 0x01, 0, 1, 0});                                // streaming terminal 2
        std::vector<uint8_t> header{13, 0x24, 1, 0x00, 0x01};
        u16(header, uint32_t(13 + vc.size())); u32(header, 48000000); put(header, {1, 1});

        std::vector<uint8_t> vs;                         // one format and its frame sizes
        put(vs, {27, 0x24, 4, 1, kFrameSizeCount, 'Y', 'U', 'Y', '2', 0, 0, 0x10, 0, 0x80, 0, 0, 0xAA, 0, 0x38,
                 0x9B, 0x71, 16, 1, 0, 0, 0, 0});
        for (uint8_t i = 0; i < kFrameSizeCount; ++i) {
            const FrameSize s = kFrameSizes[i];
            put(vs, {30, 0x24, 5, i + 1, 0}); u16(vs, s.width); u16(vs, s.height);
            u32(vs, frame_bytes(s) * 8 * 30); u32(vs, frame_bytes(s) * 8 * 30); u32(vs, frame_bytes(s));
            u32(vs, kFrameInterval); put(vs, {1}); u32(vs, kFrameInterval);
        }
        put(vs, {6, 0x24, 13, 1, 1, 4});
        std::vector<uint8_t> input{14, 0x24, 1, 1};
        u16(input, uint32_t(14 + vs.size())); put(input, {kStreamEndpoint, 0, 2, 0, 0, 0, 1, 0});

        std::vector<uint8_t> body;
        put(body, {8, 11, 0, 2, 0x0E, 3, 0, 2});
        put(body, {9, 4, 0, 0, 0, 0x0E, 1, 0, 2});
        body.insert(body.end(), header.begin(), header.end());
        body.insert(body.end(), vc.begin(), vc.end());
        put(body, {9, 4, 1, 0, 1, 0x0E, 2, 0, 0});
        body.insert(body.end(), input.begin(), input.end());
        body.insert(body.end(), vs.begin(), vs.end());
        put(body, {7, 5, kStreamEndpoint, 2, 0x00, 0x02, 0});

        config_ = {9, 2};
        u16(config_, uint32_t(9 + body.size())); put(config_, {2, 1, 0, 0x80, 50});
        config_.insert(config_.end(), body.begin(), body.end());
    }

    std::string name_;
    std::vector<uint8_t> device_, config_, probe_, commit_;
    unsigned commits_ = 0, sent_ = 0;
    Frame frame_, next_;
    size_t offset_ = 0, payload_left_ = 0, payload_sent_ = 0;
    bool owe_empty_ = false;
    uint8_t fid_ = 0;
};
}  // namespace wsm::usb
