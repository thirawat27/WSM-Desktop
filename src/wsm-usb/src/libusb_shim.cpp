// libusb-1.0.dll as QEMU sees it. Every call goes on to the real libusb (wsm-libusb.dll in the
// same folder), except those about one of our own devices: the cameras of Windows, each shown as
// a USB video camera on bus 250. Windows keeps the camera's driver, so no UsbDk is needed and the
// camera is busy only while an app in macOS uses it.
#include <winsock2.h>
#include <windows.h>
#include <initguid.h>
#include <cfgmgr32.h>
#include <ks.h>
#include <ksmedia.h>
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <deque>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include "camera_capture.hpp"
#include "wsm/host_cameras.hpp"
#include "wsm/libusb_abi.hpp"

using namespace wsm::usb;
using Clock = std::chrono::steady_clock;
#define API extern "C" __declspec(dllexport)

namespace wsm::usb {
void log_line(const char* format, ...) {
    static const std::string path = [] { char p[MAX_PATH]{}; GetEnvironmentVariableA("WSM_USB_LOG", p, MAX_PATH); return std::string(p); }();
    if (path.empty()) return;
    static std::mutex mu; std::lock_guard<std::mutex> l(mu);
    FILE* f = fopen(path.c_str(), "a"); if (!f) return;
    SYSTEMTIME t; GetLocalTime(&t);
    fprintf(f, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list a; va_start(a, format); vfprintf(f, format, a); va_end(a);
    fputc('\n', f); fclose(f);
}
}

namespace {
HMODULE g_self = nullptr;

FARPROC real(const char* name) {
    static HMODULE lib = [] {
        wchar_t path[MAX_PATH * 2]{};
        GetModuleFileNameW(g_self, path, MAX_PATH * 2);
        if (wchar_t* slash = wcsrchr(path, L'\\')) wcscpy_s(slash + 1, path + MAX_PATH * 2 - slash - 1, L"wsm-libusb.dll");
        HMODULE m = LoadLibraryW(path);
        if (!m) log_line("wsm-libusb.dll not loaded: %lu", GetLastError());
        return m;
    }();
    return lib ? GetProcAddress(lib, name) : nullptr;
}
#define REAL(name) ([] { static auto f = reinterpret_cast<decltype(&name)>(real(#name)); return f; }())
// The real function, or `fallback` when wsm-libusb.dll is missing: our cameras still work then.
#define FORWARD(fallback, name, ...) (REAL(name) ? REAL(name)(__VA_ARGS__) : (fallback))

struct Device {
    Device(HostCamera c) : camera(std::move(c)), uvc(camera.name) {}
    HostCamera camera;
    UvcDevice uvc;
    bool present = true;
    std::deque<libusb_transfer*> waiting;                // bulk reads with no picture yet
    std::shared_ptr<CameraCapture> capture;
    unsigned capture_commit = 0;
    Clock::time_point last_read{}, counted_at{};
    unsigned counted = 0;
};
struct libusb_device_handle_ { Device* device; };

std::mutex g_mu;                                         // all below, and every Device
std::map<std::wstring, std::unique_ptr<Device>> g_devices; // by link; kept for ever, libusb's users hold pointers
std::set<const void*> g_device_ptrs, g_handle_ptrs, g_config_ptrs;
std::deque<libusb_transfer*> g_done;                     // finished, callback still to run

Device* ours(libusb_device* d) { std::lock_guard<std::mutex> l(g_mu); return g_device_ptrs.count(d) ? reinterpret_cast<Device*>(d) : nullptr; }
Device* ours(libusb_device_handle* h) {
    std::lock_guard<std::mutex> l(g_mu);
    return g_handle_ptrs.count(h) ? reinterpret_cast<libusb_device_handle_*>(h)->device : nullptr;
}

// ---- which cameras there are ------------------------------------------------------------------
std::condition_variable g_listed_cv;
bool g_listed = false;
HANDLE g_changed = nullptr;

DWORD CALLBACK on_device_change(HCMNOTIFICATION, PVOID, CM_NOTIFY_ACTION, PCM_NOTIFY_EVENT_DATA, DWORD) {
    SetEvent(g_changed);
    return ERROR_SUCCESS;
}

void watch_cameras() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    CM_NOTIFY_FILTER filter{};
    filter.cbSize = sizeof filter;
    filter.FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE;
    filter.u.DeviceInterface.ClassGuid = KSCATEGORY_VIDEO_CAMERA;
    HCMNOTIFICATION notification = nullptr;
    const bool told = CM_Register_Notification(&filter, nullptr, on_device_change, &notification) == CR_SUCCESS;
    for (;;) {
        std::vector<HostCamera> list;
        const bool ok = list_host_cameras(list);
        if (GetEnvironmentVariableA("WSM_USB_TEST_CAMERA", nullptr, 0)) list.push_back({"WSM Test Camera", L"", kTestCameraAddress});
        {
            std::lock_guard<std::mutex> l(g_mu);
            if (ok || !list.empty()) {
                for (auto& [link, d] : g_devices) d->present = false;
                for (auto& c : list) {
                    auto& d = g_devices[c.link];
                    if (!d) { d = std::make_unique<Device>(c); g_device_ptrs.insert(d.get()); }
                    d->present = true; d->camera.address = c.address;
                    log_line("camera '%s' at %u.%u", c.name.c_str(), kCameraBus, c.address);
                }
            }
            g_listed = true;
        }
        g_listed_cv.notify_all();
        WaitForSingleObject(g_changed, told ? INFINITE : 10000);
        Sleep(300);                                      // a camera's interfaces arrive one by one
        ResetEvent(g_changed);
    }
}

void start_watching() {
    static std::once_flag once;
    std::call_once(once, [] {
        HMODULE pin; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                                        reinterpret_cast<LPCWSTR>(&start_watching), &pin);
        g_changed = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        std::thread(watch_cameras).detach();
    });
}

// ---- transfers --------------------------------------------------------------------------------
void finish(libusb_transfer* t, libusb_transfer_status status, int length) {   // g_mu held
    t->status = status; t->actual_length = length;
    g_done.push_back(t);
}

void stop_stream(Device& d) {                             // g_mu held
    if (d.capture) { d.capture->stop(); d.capture.reset(); }
    d.uvc.stop();
}

void start_stream(Device& d) {                            // g_mu held
    if (d.capture && d.capture_commit == d.uvc.commits()) return;
    stop_stream(d);
    d.capture_commit = d.uvc.commits();
    d.counted = d.uvc.frames_sent(); d.counted_at = Clock::now();
    Device* device = &d;                                  // never freed
    auto self = std::make_shared<std::weak_ptr<CameraCapture>>();
    d.capture = CameraCapture::start(d.camera.link, d.uvc.committed_size(), [device, self](Frame f) {
        std::lock_guard<std::mutex> l(g_mu);
        auto me = self->lock();                           // a capture already replaced is not heard
        if (me && device->capture == me) device->uvc.offer(std::move(f));
    });
    *self = d.capture;
}

void control(Device& d, libusb_transfer* t) {              // g_mu held
    const uint8_t* s = t->buffer;
    const uint16_t value = uint16_t(s[2] | s[3] << 8), index = uint16_t(s[4] | s[5] << 8), length = uint16_t(s[6] | s[7] << 8);
    std::vector<uint8_t> out;
    const bool ok = d.uvc.control(s[0], s[1], value, index, s + 8, length, out);
    log_line("control %02x %02x value %04x index %04x length %u -> %s %zu", s[0], s[1], value, index, length, ok ? "ok" : "stall", out.size());
    if (!ok) return finish(t, LIBUSB_TRANSFER_STALL, 0);
    if (s[0] & 0x80) {
        const size_t n = std::min<size_t>(out.size(), length);
        if (n) memcpy(t->buffer + 8, out.data(), n);
        return finish(t, LIBUSB_TRANSFER_COMPLETED, int(n));
    }
    finish(t, LIBUSB_TRANSFER_COMPLETED, length);
}

void pump(Device& d) {                                     // g_mu held
    if (!d.present && (d.capture || !d.waiting.empty())) {
        for (auto* t : d.waiting) finish(t, LIBUSB_TRANSFER_NO_DEVICE, 0);
        d.waiting.clear(); stop_stream(d);
        return;
    }
    while (!d.waiting.empty() && d.uvc.has_data()) {
        libusb_transfer* t = d.waiting.front();
        bool empty = false;
        const size_t n = d.uvc.fill(t->buffer, size_t(t->length), &empty);
        if (!n && !empty) break;
        d.waiting.pop_front();
        finish(t, LIBUSB_TRANSFER_COMPLETED, int(n));
    }
    if (d.capture && Clock::now() - d.counted_at > std::chrono::seconds(5)) {
        log_line("macOS took %.1f fps, %zu reads wait", (d.uvc.frames_sent() - d.counted) /
                 std::chrono::duration<double>(Clock::now() - d.counted_at).count(), d.waiting.size());
        d.counted = d.uvc.frames_sent(); d.counted_at = Clock::now();
    }
    // A bulk camera is not told that the app is finished: the reads just end.
    if (d.capture && d.waiting.empty() && Clock::now() - d.last_read > std::chrono::milliseconds(1500)) {
        log_line("no reads: camera off");
        stop_stream(d);
    }
}

void run_ours() {
    std::deque<libusb_transfer*> done;
    { std::lock_guard<std::mutex> l(g_mu); for (auto& [link, d] : g_devices) pump(*d); done.swap(g_done); }
    for (auto* t : done) t->callback(t);                   // may submit, cancel or free
}

// ---- descriptors, in libusb's form ------------------------------------------------------------
struct Config {
    libusb_config_descriptor config{};                     // first: its address is the caller's
    std::vector<libusb_interface> interfaces;
    std::vector<libusb_interface_descriptor> settings;
    std::vector<libusb_endpoint_descriptor> endpoints;
};

libusb_config_descriptor* make_config(const std::vector<uint8_t>& raw) {
    auto c = std::make_unique<Config>();
    memcpy(&c->config, raw.data(), 9);
    for (size_t i = 9; i + 1 < raw.size() && raw[i]; i += raw[i]) {
        if (raw[i + 1] == 4) { libusb_interface_descriptor d{}; memcpy(&d, &raw[i], 9); c->settings.push_back(d); }
        if (raw[i + 1] == 5) { libusb_endpoint_descriptor d{}; memcpy(&d, &raw[i], 7); c->endpoints.push_back(d); }
    }
    size_t e = 0;
    for (auto& s : c->settings) {
        if (s.bNumEndpoints) { s.endpoint = &c->endpoints[e]; e += s.bNumEndpoints; }
        c->interfaces.push_back({&s, 1});
    }
    c->config.interface_ = c->interfaces.data();
    auto* r = &c.release()->config;
    std::lock_guard<std::mutex> l(g_mu);
    g_config_ptrs.insert(r);
    return r;
}
}  // namespace

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) { g_self = self; DisableThreadLibraryCalls(self); }
    return TRUE;
}

API void libusb_free_device_list(libusb_device** list, int unref);

API int wsm_usb_version(void) { return 1; }              // tells this DLL from the real libusb

API int libusb_init(libusb_context** ctx) { start_watching(); if (!REAL(libusb_init) && ctx) *ctx = nullptr; return FORWARD(0, libusb_init, ctx); }
API void libusb_exit(libusb_context* ctx) { if (REAL(libusb_exit)) REAL(libusb_exit)(ctx); }
API int libusb_set_option(libusb_context* ctx, int option, uintptr_t value) { return FORWARD(LIBUSB_ERROR_NOT_SUPPORTED, libusb_set_option, ctx, option, value); }

API intptr_t libusb_get_device_list(libusb_context* ctx, libusb_device*** list) {
    start_watching();
    libusb_device** theirs = nullptr;
    intptr_t n = FORWARD(0, libusb_get_device_list, ctx, &theirs);
    if (n < 0) { log_line("real device list: %d", int(n)); n = 0; theirs = nullptr; }
    std::unique_lock<std::mutex> l(g_mu);
    g_listed_cv.wait_for(l, std::chrono::seconds(3), [] { return g_listed; });   // only the first time
    std::vector<libusb_device*> all(theirs, theirs + n);
    for (auto& [link, d] : g_devices) if (d->present) all.push_back(reinterpret_cast<libusb_device*>(d.get()));
    l.unlock();
    if (theirs) REAL(libusb_free_device_list)(theirs, 0);
    *list = new libusb_device*[all.size() + 1];
    std::copy(all.begin(), all.end(), *list);
    (*list)[all.size()] = nullptr;
    return intptr_t(all.size());
}
API void libusb_unref_device(libusb_device* d) { if (d && !ours(d) && REAL(libusb_unref_device)) REAL(libusb_unref_device)(d); }
API void libusb_free_device_list(libusb_device** list, int unref) {
    if (!list) return;
    if (unref) for (auto** d = list; *d; ++d) libusb_unref_device(*d);
    delete[] list;
}
API libusb_device* libusb_ref_device(libusb_device* d) { return ours(d) ? d : FORWARD(d, libusb_ref_device, d); }

API int libusb_get_device_descriptor(libusb_device* dev, libusb_device_descriptor* out) {
    if (Device* d = ours(dev)) { memcpy(out, d->uvc.device_descriptor().data(), 18); return 0; }
    return FORWARD(LIBUSB_ERROR_OTHER, libusb_get_device_descriptor, dev, out);
}
API int libusb_get_active_config_descriptor(libusb_device* dev, libusb_config_descriptor** out) {
    if (Device* d = ours(dev)) { *out = make_config(d->uvc.config_descriptor()); return 0; }
    return FORWARD(LIBUSB_ERROR_OTHER, libusb_get_active_config_descriptor, dev, out);
}
API int libusb_get_config_descriptor(libusb_device* dev, uint8_t index, libusb_config_descriptor** out) {
    if (Device* d = ours(dev)) { if (index) return LIBUSB_ERROR_NOT_FOUND; *out = make_config(d->uvc.config_descriptor()); return 0; }
    return FORWARD(LIBUSB_ERROR_OTHER, libusb_get_config_descriptor, dev, index, out);
}
API void libusb_free_config_descriptor(libusb_config_descriptor* c) {
    bool mine;
    { std::lock_guard<std::mutex> l(g_mu); mine = g_config_ptrs.erase(c) != 0; }
    if (mine) delete reinterpret_cast<Config*>(c);
    else if (REAL(libusb_free_config_descriptor)) REAL(libusb_free_config_descriptor)(c);
}
API int libusb_get_ss_endpoint_companion_descriptor(libusb_context* ctx, const libusb_endpoint_descriptor* ep, void** out) {
    if (!ep->extra_length) return LIBUSB_ERROR_NOT_FOUND;
    return FORWARD(LIBUSB_ERROR_NOT_FOUND, libusb_get_ss_endpoint_companion_descriptor, ctx, ep, out);
}
API void libusb_free_ss_endpoint_companion_descriptor(void* d) { if (REAL(libusb_free_ss_endpoint_companion_descriptor)) REAL(libusb_free_ss_endpoint_companion_descriptor)(d); }

API uint8_t libusb_get_bus_number(libusb_device* d) { return ours(d) ? uint8_t(kCameraBus) : FORWARD(uint8_t(0), libusb_get_bus_number, d); }
API uint8_t libusb_get_device_address(libusb_device* dev) { Device* d = ours(dev); return d ? uint8_t(d->camera.address) : FORWARD(uint8_t(0), libusb_get_device_address, dev); }
API int libusb_get_device_speed(libusb_device* d) { return ours(d) ? 3 /* high */ : FORWARD(0, libusb_get_device_speed, d); }
API int libusb_get_port_numbers(libusb_device* dev, uint8_t* ports, int length) {
    if (Device* d = ours(dev)) { if (length < 1) return LIBUSB_ERROR_OVERFLOW; ports[0] = uint8_t(d->camera.address); return 1; }
    return FORWARD(LIBUSB_ERROR_OTHER, libusb_get_port_numbers, dev, ports, length);
}

API int libusb_open(libusb_device* dev, libusb_device_handle** out) {
    if (Device* d = ours(dev)) {
        auto* h = new libusb_device_handle_{d};
        std::lock_guard<std::mutex> l(g_mu);
        if (!d->present) { delete h; return LIBUSB_ERROR_NO_DEVICE; }
        g_handle_ptrs.insert(h);
        *out = reinterpret_cast<libusb_device_handle*>(h);
        log_line("open '%s'", d->camera.name.c_str());
        return 0;
    }
    return FORWARD(LIBUSB_ERROR_OTHER, libusb_open, dev, out);
}
API void libusb_close(libusb_device_handle* h) {
    if (Device* d = ours(h)) {
        std::lock_guard<std::mutex> l(g_mu);
        stop_stream(*d);
        g_handle_ptrs.erase(h);
        delete reinterpret_cast<libusb_device_handle_*>(h);
        log_line("close '%s'", d->camera.name.c_str());
        return;
    }
    if (REAL(libusb_close)) REAL(libusb_close)(h);
}
API int libusb_set_configuration(libusb_device_handle* h, int n) { return ours(h) ? 0 : FORWARD(LIBUSB_ERROR_OTHER, libusb_set_configuration, h, n); }
API int libusb_claim_interface(libusb_device_handle* h, int i) { return ours(h) ? (i < 2 ? 0 : LIBUSB_ERROR_NOT_FOUND) : FORWARD(LIBUSB_ERROR_OTHER, libusb_claim_interface, h, i); }
API int libusb_release_interface(libusb_device_handle* h, int i) { return ours(h) ? 0 : FORWARD(LIBUSB_ERROR_OTHER, libusb_release_interface, h, i); }
API int libusb_set_interface_alt_setting(libusb_device_handle* h, int i, int alt) { return ours(h) ? (alt ? LIBUSB_ERROR_NOT_FOUND : 0) : FORWARD(LIBUSB_ERROR_OTHER, libusb_set_interface_alt_setting, h, i, alt); }
API int libusb_kernel_driver_active(libusb_device_handle* h, int i) { return ours(h) ? 0 : FORWARD(LIBUSB_ERROR_NOT_SUPPORTED, libusb_kernel_driver_active, h, i); }
API int libusb_detach_kernel_driver(libusb_device_handle* h, int i) { return ours(h) ? 0 : FORWARD(LIBUSB_ERROR_NOT_SUPPORTED, libusb_detach_kernel_driver, h, i); }
API int libusb_attach_kernel_driver(libusb_device_handle* h, int i) { return ours(h) ? 0 : FORWARD(LIBUSB_ERROR_NOT_SUPPORTED, libusb_attach_kernel_driver, h, i); }
API int libusb_clear_halt(libusb_device_handle* h, unsigned char ep) {
    if (Device* d = ours(h)) { std::lock_guard<std::mutex> l(g_mu); log_line("clear halt %02x", ep); d->uvc.stop(); return 0; }
    return FORWARD(LIBUSB_ERROR_OTHER, libusb_clear_halt, h, ep);
}
API int libusb_reset_device(libusb_device_handle* h) {
    if (Device* d = ours(h)) { std::lock_guard<std::mutex> l(g_mu); stop_stream(*d); return 0; }
    return FORWARD(LIBUSB_ERROR_OTHER, libusb_reset_device, h);
}
API int libusb_alloc_streams(libusb_device_handle* h, uint32_t n, unsigned char* eps, int count) { return ours(h) ? LIBUSB_ERROR_NOT_SUPPORTED : FORWARD(LIBUSB_ERROR_NOT_SUPPORTED, libusb_alloc_streams, h, n, eps, count); }
API int libusb_free_streams(libusb_device_handle* h, unsigned char* eps, int count) { return ours(h) ? 0 : FORWARD(LIBUSB_ERROR_NOT_SUPPORTED, libusb_free_streams, h, eps, count); }
API int libusb_get_string_descriptor_ascii(libusb_device_handle* h, uint8_t index, unsigned char* out, int length) {
    if (Device* d = ours(h)) {
        if (length < 1 || !out) return LIBUSB_ERROR_INVALID_PARAM;
        const int n = snprintf(reinterpret_cast<char*>(out), size_t(length), "%s", index == 2 ? d->camera.name.c_str() : "WSM-Desktop");
        return std::min(n, length - 1);
    }
    return FORWARD(LIBUSB_ERROR_OTHER, libusb_get_string_descriptor_ascii, h, index, out, length);
}

API libusb_transfer* libusb_alloc_transfer(int packets) { return FORWARD(nullptr, libusb_alloc_transfer, packets); }
API void libusb_free_transfer(libusb_transfer* t) { if (REAL(libusb_free_transfer)) REAL(libusb_free_transfer)(t); }
API void libusb_transfer_set_stream_id(libusb_transfer* t, uint32_t id) { if (REAL(libusb_transfer_set_stream_id)) REAL(libusb_transfer_set_stream_id)(t, id); }
API int libusb_submit_transfer(libusb_transfer* t) {
    if (Device* d = ours(t->dev_handle)) {
        std::lock_guard<std::mutex> l(g_mu);
        if (!d->present) return LIBUSB_ERROR_NO_DEVICE;
        if (t->type == LIBUSB_TRANSFER_TYPE_CONTROL) { control(*d, t); return 0; }
        if (t->type != LIBUSB_TRANSFER_TYPE_BULK || t->endpoint != kStreamEndpoint) return LIBUSB_ERROR_NOT_SUPPORTED;
        if (!d->capture) log_line("stream %ux%u, reads of %d", d->uvc.committed_size().width, d->uvc.committed_size().height, t->length);
        d->last_read = Clock::now();
        d->waiting.push_back(t);
        start_stream(*d);
        return 0;
    }
    return FORWARD(LIBUSB_ERROR_OTHER, libusb_submit_transfer, t);
}
API int libusb_cancel_transfer(libusb_transfer* t) {
    if (Device* d = ours(t->dev_handle)) {
        std::lock_guard<std::mutex> l(g_mu);
        auto it = std::find(d->waiting.begin(), d->waiting.end(), t);
        if (it == d->waiting.end()) return LIBUSB_ERROR_NOT_FOUND;
        d->waiting.erase(it);
        finish(t, LIBUSB_TRANSFER_CANCELLED, 0);
        return 0;
    }
    return FORWARD(LIBUSB_ERROR_NOT_FOUND, libusb_cancel_transfer, t);
}
API int libusb_handle_events_timeout(libusb_context* ctx, timeval* tv) {
    run_ours();
    return FORWARD(0, libusb_handle_events_timeout, ctx, tv);
}
