// Devices given to macOS stay given: through unplugging, a second device of the same kind, a
// restart of macOS, and a QEMU that says yes before it opened the device.
#include "wsm/usb_bridge.hpp"
#include <cstdio>
#include <filesystem>
using namespace wsm::runtime;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

struct Fake {
    std::vector<UsbDevice> plugged;
    std::string pid = "1";
    int64_t now = 0;
    bool opens = true, usbdk = false;
    std::vector<std::string> added, deleted;
    UsbBridge::Host host(std::string file = {}) {
        UsbBridge::Host h;
        h.enumerate = [this](std::vector<UsbDevice>& out) { out = plugged; return true; };
        h.running = [this] { return pid; };
        h.now_ms = [this] { return now; };
        h.wait_ms = [this](int ms) { now += ms; };
        h.usbdk = [this] { return usbdk; };
        h.remembered_file = std::move(file);
        h.qmp = [this](const std::string& c, std::string& r) {
            r = "{\"return\": {}}";
            if (c.find("device_add") != std::string::npos) added.push_back(c);
            else if (c.find("device_del") != std::string::npos) deleted.push_back(c);
            else r = opens ? "{\"return\": true}" : "{\"return\": false}";
            return true;
        };
        return h;
    }
    std::string last() const { return added.empty() ? "" : added.back(); }
};
static bool has(const std::string& s, const char* t) { return s.find(t) != std::string::npos; }
static unsigned count(const std::string& s, const char* t) { unsigned n = 0; for (size_t p = 0; (p = s.find(t, p)) != std::string::npos; ++p) ++n; return n; }

int main() {
    const UsbDevice camera{250, 50, 0x0102, 0x1d6b, "camera", "ACER \"HD\""};
    const UsbDevice pad{1, 4, 0x028e, 0x045e, "controller", "Xbox"}, pad2{1, 5, 0x028e, 0x045e, "controller", "Xbox"};
    const UsbDevice phone{1, 7, 0x12a8, 0x05ac, "apple", "iPhone"};
    const UsbDevice disk{2, 3, 0x5581, 0x0781, "storage", "Drive"};
    std::string e;

    // What is offered at all.
    CHECK(usb_kind(0x0408, {0xEF, 2, 1}, {{0x0E, 1, 0}, {0x0E, 2, 0}}) == "");   // a camera comes from Windows' list
    CHECK(usb_kind(0x046d, {0, 0, 0}, {{3, 1, 1}, {3, 0, 0}}) == "");            // keyboard
    CHECK(usb_kind(0x0781, {0, 0, 0}, {{8, 6, 0x50}}) == "storage");
    CHECK(usb_kind(0x0489, {0xE0, 1, 1}, {}) == "bluetooth");
    CHECK(usb_kind(0x1234, {9, 0, 0}, {}) == "");
    CHECK(usb_kind(0x05ac, {0, 0, 0}, {{6, 1, 1}}) == "apple");
    CHECK(usb_kind(0x2341, {2, 0, 0}, {{2, 2, 1}, {0x0A, 0, 0}}) == "serial");
    CHECK(usb_kind(0x046d, {0, 0, 0}, {{1, 1, 0}, {1, 2, 0}, {3, 0, 0}}) == "audio");

    { // A drive that Windows or WSM runs from stays with Windows; any other may go.
        Fake f; f.plugged = {disk}; auto h = f.host(); bool needed = true;
        h.needed = [&](const UsbDevice& d) { return needed && d.product == disk.product; };
        UsbBridge b(std::move(h));
        CHECK(!b.change(true, 2, 3, 0x5581, 0x0781, e) && has(e, "runs from this drive") && f.added.empty());
        needed = false;
        CHECK(b.change(true, 2, 3, 0x5581, 0x0781, e) && f.added.size() == 1);
    }
    CHECK(usb_ids(L"USB\\VID_0781&PID_5581\\4C53") == std::make_pair(0x0781u, 0x5581u));
    CHECK(usb_ids(L"USBSTOR\\DISK&VEN_X\\1").first == 0 && usb_ids(L"PCI\\VEN_8086").first == 0);
    CHECK(!disks_of_drive(L'C').empty());                       // asks this PC, changes nothing
    { // A camera goes by its place, needs no UsbDk, and its name is escaped.
        Fake f; f.plugged = {camera}; UsbBridge b(f.host());
        CHECK(has(b.list_json(), "ACER \\\"HD\\\""));
        CHECK(b.change(true, 250, 50, 0x0102, 0x1d6b, e));
        CHECK(has(f.last(), "\"hostbus\":250,\"hostaddr\":50") && !has(f.last(), "vendorid"));
        CHECK(has(b.list_json(), "\"attached\":true"));
        f.plugged.clear(); b.tick(); CHECK(f.deleted.empty());                   // QEMU finds it again by itself
        f.plugged = {camera}; b.tick(); CHECK(f.added.size() == 1 && has(b.list_json(), "\"attached\":true"));
    }
    { // A second device of the same kind neither makes the first look free nor is taken from Windows.
        Fake f; f.plugged = {pad}; UsbBridge b(f.host());
        CHECK(b.change(true, 1, 4, 0x028e, 0x045e, e) && has(f.last(), "vendorid") && !has(f.last(), "hostaddr"));
        f.plugged = {pad, pad2}; b.tick();
        const auto list = b.list_json();
        CHECK(f.added.size() == 1 && count(list, "\"attached\":true") == 1);
        CHECK(has(list, "\"address\":4,\"product\":654,\"vendor\":1118,\"kind\":\"controller\",\"name\":\"Xbox\",\"auto\":false,\"remembered\":true,\"attached\":true"));
        CHECK(b.change(true, 1, 4, 0x028e, 0x045e, e) && f.added.size() == 1);
        CHECK(b.change(true, 1, 5, 0x028e, 0x045e, e) && f.added.size() == 2 && has(f.last(), "\"hostaddr\":5"));
    }
    { // One given by its address is taken back when it is unplugged, or the next one there is taken for it.
        Fake f; f.plugged = {pad, pad2}; UsbBridge b(f.host());
        CHECK(b.change(true, 1, 4, 0x028e, 0x045e, e) && has(f.last(), "\"hostaddr\":4"));
        f.plugged = {pad2}; b.tick(); CHECK(f.deleted.size() == 1);
    }
    { // A phone connects by itself, is followed to a new address, and stays off when the user says so.
        Fake f; f.plugged = {phone}; UsbBridge b(f.host()); b.tick(); CHECK(f.added.size() == 1);
        auto moved = phone; moved.address = 9; f.plugged = {moved}; b.tick();
        CHECK(f.added.size() == 1 && has(b.list_json(), "\"attached\":true"));
        CHECK(b.change(false, 1, 9, 0x12a8, 0x05ac, e)); b.tick(); b.tick();
        CHECK(f.added.size() == 1 && f.deleted.size() == 1);
        f.plugged.clear(); b.tick(); f.plugged = {phone}; b.tick(); CHECK(f.added.size() == 2);
    }
    { // QEMU said yes but never opened it: a failure, with a reason, tried again later, and at once when replugged.
        Fake f; f.plugged = {phone}; f.opens = false; UsbBridge b(f.host()); b.tick();
        CHECK(f.added.size() == 1 && f.deleted.size() == 1);
        CHECK(has(b.list_json(), "\"attached\":false") && has(b.list_json(), "UsbDk"));
        b.tick(); CHECK(f.added.size() == 1);
        f.now += 6000; b.tick(); f.now += 6000; b.tick(); CHECK(f.added.size() == 3);
        f.now += 6000; b.tick(); CHECK(f.added.size() == 3);
        f.now += 60000; b.tick(); CHECK(f.added.size() == 4);                    // never given up for good
        f.plugged.clear(); b.tick(); f.plugged = {phone}; f.opens = true; b.tick();
        CHECK(has(b.list_json(), "\"attached\":true"));
    }
    { // What the user connected comes back after a restart of macOS and of WSM; a drive does not.
        const auto file = (std::filesystem::temp_directory_path() / ("wsm-usb-" + std::to_string(GetCurrentProcessId()))).string();
        Fake f; f.plugged = {camera, disk};
        {
            UsbBridge b(f.host(file));
            CHECK(b.change(true, 250, 50, 0x0102, 0x1d6b, e)); CHECK(b.change(true, 2, 3, 0x5581, 0x0781, e)); CHECK(f.added.size() == 2);
            f.pid = "2"; b.tick(); CHECK(f.added.size() == 3 && has(f.last(), "\"hostbus\":250"));
        }
        {
            f.pid = "3"; UsbBridge b(f.host(file)); b.tick(); CHECK(f.added.size() == 4 && has(f.last(), "\"hostbus\":250"));
            CHECK(b.change(false, 250, 50, 0x0102, 0x1d6b, e)); f.pid = "4"; b.tick(); CHECK(f.added.size() == 4);
        }
        std::filesystem::remove(file);
    }
    { // Nothing is sent to a macOS that is not running.
        Fake f; f.pid = ""; f.plugged = {phone, camera}; UsbBridge b(f.host()); b.tick();
        CHECK(!b.change(true, 250, 50, 0x0102, 0x1d6b, e) && has(e, "Start macOS") && f.added.empty());
    }
    { // The layer goes in once, again after an update of either file, and keeps the real libusb.
        namespace fs = std::filesystem;
        const fs::path root = fs::temp_directory_path() / ("wsm-layer-" + std::to_string(GetCurrentProcessId()));
        const fs::path bin = root / "runtime/reims-ctl/qemu/current/bin", ours = root / "wsm-usb.dll";
        fs::create_directories(bin);
        auto put = [](const fs::path& p, const char* s) { std::ofstream(p, std::ios::binary) << s; };
        auto get = [](const fs::path& p) { std::ifstream f(p, std::ios::binary); return std::string((std::istreambuf_iterator<char>(f)), {}); };
        auto is = [&](const char* real, const char* used) { return get(bin / "wsm-libusb.dll") == real && get(bin / "libusb-1.0.dll") == used; };
        put(bin / "libusb-1.0.dll", "real 1"); put(ours, "wsm_usb_version 1");
        CHECK(install_usb_layer(root.string(), ours.string(), e) && is("real 1", "wsm_usb_version 1"));
        put(ours, "wsm_usb_version 2");
        CHECK(install_usb_layer(root.string(), ours.string(), e) && is("real 1", "wsm_usb_version 2"));
        put(bin / "libusb-1.0.dll", "real 2");
        CHECK(install_usb_layer(root.string(), ours.string(), e) && is("real 2", "wsm_usb_version 2"));
        fs::remove(bin / "wsm-libusb.dll");
        CHECK(!install_usb_layer(root.string(), ours.string(), e));
        fs::remove_all(root);
    }
    printf(failures ? "%d failures\n" : "all passed\n", failures);
    return failures != 0;
}
