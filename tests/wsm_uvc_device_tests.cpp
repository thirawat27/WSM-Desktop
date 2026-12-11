// The in-memory camera: well-formed descriptors, format negotiation, and frames that come out of
// the bulk payloads as they went in, whatever size the reads are.
#include "wsm/uvc_device.hpp"
#include <cstdio>
#include <string>
using namespace wsm::usb;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static unsigned u16(const std::vector<uint8_t>& v, size_t i) { return v[i] | v[i + 1] << 8; }
static unsigned u32(const std::vector<uint8_t>& v, size_t i) { return u16(v, i) | u16(v, i + 2) << 16; }

// Reads one frame as a host does: payloads end at a short read or at the size agreed.
static std::vector<uint8_t> read_frame(UvcDevice& d, size_t read_size, int& fid) {
    std::vector<uint8_t> frame, buffer(read_size);
    size_t payload = 0; bool eof = false;
    for (int guard = 0; guard < 1000000; ++guard) {
        const size_t n = d.fill(buffer.data(), buffer.size());
        if (!n) break;
        size_t skip = 0;
        if (payload == 0) { skip = buffer[0]; CHECK(skip == 2); CHECK(buffer[1] & 0x80); fid = buffer[1] & 1; eof = buffer[1] & 2; }
        frame.insert(frame.end(), buffer.begin() + skip, buffer.begin() + n);
        payload += n;
        if (n < read_size || payload == kMaxPayload) { payload = 0; if (eof) break; }
    }
    return frame;
}

// macOS does not read payloads of 2 MB (measured with macOS 26.7).
static_assert(wsm::usb::kMaxPayload < (2u << 20) && (wsm::usb::kMaxPayload - wsm::usb::kPayloadHeader) * 3 == 1920 * 1080 * 2);

int main() {
    UvcDevice d("กล้องหน้า");
    CHECK(d.device_descriptor().size() == 18);
    const auto& c = d.config_descriptor();
    CHECK(u16(c, 2) == c.size());
    size_t at = 0; int interfaces = 0, frames = 0;
    for (; at < c.size() && c[at]; at += c[at]) {
        if (c[at + 1] == 4) { ++interfaces;
            if (c[at + 6] == 1) CHECK(u16(c, at + 9 + 5) == 13 + 18 + 9);
            if (c[at + 6] == 2) CHECK(u16(c, at + 9 + 4) == c.size() - at - 9 - 7); }
        if (c[at + 1] == 0x24 && c[at + 2] == 5 && c[at] == 30) ++frames;
    }
    CHECK(at == c.size()); CHECK(interfaces == 2); CHECK(frames == kFrameSizeCount);

    std::vector<uint8_t> out;
    CHECK(d.control(0x80, 6, 0x0302, 0x409, nullptr, 255, out)); CHECK(out[0] == out.size()); CHECK(out.size() == 2 + 9 * 2);
    CHECK(out[2] == 0x01 && out[3] == 0x0E);                       // U+0E01
    CHECK(!d.control(0x80, 6, 0x0600, 0, nullptr, 10, out));       // no device qualifier
    CHECK(d.control(0x80, 6, 0x0200, 0, nullptr, 9, out) && out == c);

    // Ask for 640x480, commit it, and get its size back.
    CHECK(d.control(0xA1, 0x81, 0x0100, 1, nullptr, 26, out) && out.size() == kProbeSize);
    auto probe = out; probe[3] = 2;
    CHECK(d.control(0x21, 1, 0x0100, 1, probe.data(), probe.size(), out));
    CHECK(d.control(0xA1, 0x81, 0x0100, 1, nullptr, 26, out));
    CHECK(out[3] == 2 && u32(out, 18) == 640 * 480 * 2 && u32(out, 22) == kMaxPayload && u32(out, 4) == kFrameInterval);
    CHECK(d.committed_size().width == 1280);
    CHECK(d.control(0x21, 1, 0x0200, 1, out.data(), out.size(), out));
    CHECK(d.committed_size().width == 640 && d.commits() == 1);
    probe[3] = 9; CHECK(!d.control(0x21, 1, 0x0100, 1, probe.data(), probe.size(), out));
    CHECK(!d.control(0x21, 1, 0x0100, 1, probe.data(), 2, out));

    for (size_t read_size : {size_t(512), size_t(16384), size_t(kMaxPayload), size_t(kMaxPayload) * 2}) {
        for (size_t bytes : {size_t(614400), size_t(1280 * 720 * 2), size_t(kMaxPayload - 2), size_t(510)}) {
            auto f = std::make_shared<std::vector<uint8_t>>(bytes);
            for (size_t i = 0; i < bytes; ++i) (*f)[i] = uint8_t(i * 31 + i / 251);
            int a = -1, b = -1;
            if (bytes == 510 && read_size == 512) continue;        // ends on a full read: see below
            d.offer(f); CHECK(read_frame(d, read_size, a) == *f);
            d.offer(f); CHECK(read_frame(d, read_size, b) == *f);
            CHECK(a != b); CHECK(!d.has_data());
        }
    }
    // A payload that fills its last read exactly is followed by an empty one, or the host waits on.
    {
        auto f = std::make_shared<std::vector<uint8_t>>(510, uint8_t(7));
        std::vector<uint8_t> b(512); bool empty = false;
        d.offer(f);
        CHECK(d.fill(b.data(), 512, &empty) == 512); CHECK(d.has_data());
        CHECK(d.fill(b.data(), 512, &empty) == 0 && empty); CHECK(!d.has_data());
    }
    d.offer(std::make_shared<std::vector<uint8_t>>(1000)); d.stop(); CHECK(!d.has_data());
    printf(failures ? "%d failures\n" : "all passed\n", failures);
    return failures != 0;
}
