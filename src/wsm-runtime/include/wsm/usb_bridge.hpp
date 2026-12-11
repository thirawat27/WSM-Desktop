#pragma once
// Gives the devices of Windows to macOS through QEMU's usb-host, and keeps them there.
//
// A camera has a fixed place (bus 250, see wsm/host_cameras.hpp); QEMU finds it again by itself
// when it is unplugged and plugged in. Any other device that is alone of its kind is given by
// vendor and product id only: an iPhone resets and comes back at a new USB address while it pairs
// ("Trust This Computer") and after every unlock prompt, and QEMU then follows it. Two identical
// devices go by bus and address.
//
// iPhones and iPads connect by themselves while macOS runs, as they do on a Mac. A device the
// user connected comes back by itself the next time macOS starts or it is plugged in, until they
// disconnect it. Not so Bluetooth adapters and drives: Windows loses those while macOS has them.
#include "wsm/usb_passthrough.hpp"
#include "wsm/usb_system_drives.hpp"
#include "wsm/qmp_unix.hpp"

#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace wsm::runtime {

class UsbBridge {
public:
    // What the bridge needs from the PC; the tests give their own.
    struct Host {
        std::function<bool(std::vector<UsbDevice>&)> enumerate;
        std::function<bool(const std::string& command, std::string& reply)> qmp;
        std::function<std::string()> running;              // names the running QEMU; empty: none, or setup has it
        std::function<int64_t()> now_ms;
        std::function<void(int)> wait_ms;
        std::function<bool()> usbdk;
        std::function<bool(const UsbDevice&)> needed;      // a drive Windows or WSM runs from; may be empty
        std::string remembered_file;                       // empty: nothing is remembered
    };

    explicit UsbBridge(const std::string& root) : UsbBridge(host_for(root)) {}
    explicit UsbBridge(Host host) : host_(std::move(host)) { load_remembered(); }

    static bool is_ios_device(const UsbDevice& d) {
        // Apple's iPhone, iPod touch and iPad product ids are 0x1290-0x12af.
        return d.vendor == 0x05ac && d.product >= 0x1290 && d.product <= 0x12af;
    }
    static bool can_remember(const UsbDevice& d) { return !is_ios_device(d) && d.kind != "bluetooth" && d.kind != "storage"; }

    // Answers from what the last look found: QEMU or a slow driver never holds up the page.
    std::string list_json() {
        bool looked;
        { std::lock_guard<std::mutex> l(mu_); looked = looked_; }
        if (!looked) { std::lock_guard<std::mutex> op(op_mu_); look(); }
        std::lock_guard<std::mutex> l(mu_);
        if (!available_) return {};
        std::ostringstream out;
        out << "{\"ok\":true,\"running\":" << (pid_.empty() ? "false" : "true")
            << ",\"usbdk\":" << (usbdk_ ? "true" : "false") << ",\"devices\":[";
        bool first = true;
        for (const auto& d : devices_) {
            const Link* link = find(d);
            if (!first) out << ',';
            first = false;
            out << "{\"bus\":" << d.bus << ",\"address\":" << d.address << ",\"product\":" << d.product
                << ",\"vendor\":" << d.vendor << ",\"kind\":\"" << d.kind << "\",\"name\":\"" << escape(d.name) << "\""
                << ",\"auto\":" << (is_ios_device(d) ? "true" : "false")
                << ",\"remembered\":" << (remembered_.count(remember_key(d)) ? "true" : "false")
                << ",\"attached\":" << (link ? "true" : "false");
            auto f = failures_.find(place(d));
            if (!link && f != failures_.end()) out << ",\"error\":\"" << escape(f->second.error) << "\"";
            out << '}';
        }
        out << "]}";
        return out.str();
    }

    // false: the device isn't there or QEMU refused it; error says which.
    bool change(bool attach, unsigned bus, unsigned address, unsigned product, unsigned vendor, std::string& error) {
        std::lock_guard<std::mutex> op(op_mu_);
        look();
        UsbDevice d;
        bool found = false;
        std::string qid;
        {
            std::lock_guard<std::mutex> l(mu_);
            for (const auto& x : devices_)
                if (x.bus == bus && x.address == address && x.product == product && x.vendor == vendor) { d = x; found = true; }
            if (found) if (const Link* link = find(d)) qid = link->qid;
            if (found && attach) { manual_off_.erase(place(d)); failures_.erase(place(d)); }
            if (found && !attach) {
                manual_off_.insert(place(d));
                if (remembered_.erase(remember_key(d))) save_remembered();
            }
        }
        if (!available_) { error = "USB support is unavailable in this runtime."; return false; }
        if (!found) { error = "The device is no longer there. Plug it in again."; return false; }
        if (attach) {
            if (pid_.empty()) { error = "Start macOS first."; return false; }
            if (d.kind == "storage" && host_.needed && host_.needed(d)) {
                error = "Windows or WSM runs from this drive, so macOS can't have it.";
                return false;
            }
            if (qid.empty() && !give(d, error)) return false;
            std::lock_guard<std::mutex> l(mu_);
            if (can_remember(d) && remembered_.insert(remember_key(d)).second) save_remembered();
            return true;
        }
        if (qid.empty() || take_back(qid)) return true;
        error = "Could not disconnect the device.";
        return false;
    }

    // Looks at what is plugged in and puts right what changed. Called when Windows reports a
    // change of devices, when macOS starts, and now and then.
    void tick() {
        std::lock_guard<std::mutex> op(op_mu_);
        look();
        if (pid_.empty() || !available_) return;
        std::vector<UsbDevice> want;
        std::vector<std::string> gone;
        {
            std::lock_guard<std::mutex> l(mu_);
            std::set<std::string> present, covered;
            for (const auto& d : devices_) present.insert(place(d));
            std::erase_if(manual_off_, [&](const std::string& p) { return !present.count(p); });
            std::erase_if(failures_, [&](const auto& f) { return !present.count(f.first); });
            for (const auto& link : links_) {
                // QEMU keeps looking for a device given by its address, which the next one plugged in gets.
                if (link.pinned && link.device.kind != "camera" && !present.count(place(link.device))) gone.push_back(link.qid);
                else covered.insert(remember_key(link.device));
            }
            for (const auto& d : devices_) {
                if (find(d) || manual_off_.count(place(d))) continue;
                // One of each remembered kind: its twin may be in use on Windows.
                if (!is_ios_device(d) && (!remembered_.count(remember_key(d)) || !covered.insert(remember_key(d)).second)) continue;
                auto f = failures_.find(place(d));
                if (f != failures_.end() && host_.now_ms() < f->second.again_at) continue;
                want.push_back(d);
            }
        }
        for (const auto& qid : gone) take_back(qid);
        for (const auto& d : want) { std::string error; give(d, error); }
    }

    // The daemon's thread for devices: ends when `running` says so.
    template <class Running> void watch(Running running) {
        HANDLE changed = CreateEventW(nullptr, FALSE, TRUE, nullptr);
        auto notify = [](HCMNOTIFICATION, PVOID event, CM_NOTIFY_ACTION, PCM_NOTIFY_EVENT_DATA, DWORD) -> DWORD {
            SetEvent(event);
            return ERROR_SUCCESS;
        };
        // Every USB device has this interface; a camera that is not USB shows up in the slow look below.
        const GUID usb{0xA5DCBF10, 0x6530, 0x11D2, {0x90, 0x1F, 0x00, 0xC0, 0x4F, 0xB9, 0x51, 0xED}};
        CM_NOTIFY_FILTER filter{};
        filter.cbSize = sizeof filter;
        filter.FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE;
        filter.u.DeviceInterface.ClassGuid = usb;
        HCMNOTIFICATION registration = nullptr;
        const bool told = CM_Register_Notification(&filter, changed, notify, &registration) == CR_SUCCESS;
        std::string seen;
        int64_t looked = 0;
        while (running()) {
            const bool event = WaitForSingleObject(changed, 2000) == WAIT_OBJECT_0;
            if (event) host_.wait_ms(400);                 // a device's parts arrive one by one
            const std::string pid = host_.running();
            const int64_t now = host_.now_ms();
            const bool retry = !pid.empty() && retry_due(now);
            if (event || retry || pid != seen || now - looked >= (told ? 30000 : 3000)) { tick(); seen = pid; looked = now; }
        }
        if (registration) CM_Unregister_Notification(registration);
        CloseHandle(changed);
    }

private:
    struct Link { std::string qid; UsbDevice device; bool pinned; };
    struct Failure { int count = 0; int64_t again_at = 0; std::string error; };

    static std::string kind_key(const UsbDevice& d) { return std::to_string(d.vendor) + ":" + std::to_string(d.product); }
    static std::string place(const UsbDevice& d) { return kind_key(d) + "@" + std::to_string(d.bus) + "-" + std::to_string(d.address); }
    // All cameras have the same ids; their address says which it is.
    static std::string remember_key(const UsbDevice& d) { return d.kind == "camera" ? "camera:" + std::to_string(d.address) : kind_key(d); }

    bool retry_due(int64_t now) {
        std::lock_guard<std::mutex> l(mu_);
        for (const auto& d : devices_) {
            auto f = failures_.find(place(d));
            if (f != failures_.end() && now >= f->second.again_at && !manual_off_.count(place(d)) &&
                (is_ios_device(d) || remembered_.count(remember_key(d)))) return true;
        }
        return false;
    }

    unsigned like(const UsbDevice& d) const {              // mu_ held
        unsigned n = 0;
        for (const auto& o : devices_) if (o.vendor == d.vendor && o.product == d.product) ++n;
        return n;
    }

    // The link of this device: the one made at its place, or one that follows its kind and whose
    // own place is empty now, because the device came back at a new address.
    const Link* find(const UsbDevice& d) const {           // mu_ held
        for (const auto& link : links_) if (place(link.device) == place(d)) return &link;
        for (const auto& link : links_) {
            if (link.pinned || kind_key(link.device) != kind_key(d)) continue;
            bool there = false;
            for (const auto& o : devices_) there = there || place(o) == place(link.device);
            if (!there) return &link;
        }
        return nullptr;
    }

    void look() {                                          // op_mu_ held, mu_ not
        std::vector<UsbDevice> devices;
        const bool ok = host_.enumerate(devices);
        const std::string pid = host_.running();
        const bool usbdk = host_.usbdk();
        std::lock_guard<std::mutex> l(mu_);
        // QMP devices last only for one QEMU process.
        if (pid != pid_) { links_.clear(); failures_.clear(); manual_off_.clear(); pid_ = pid; }
        looked_ = true; available_ = ok; usbdk_ = usbdk;
        if (!ok) return;
        devices_ = std::move(devices);
        // A link that followed its device is now at the device's new place.
        for (const auto& d : devices_)
            if (const Link* link = find(d)) const_cast<Link*>(link)->device = d;
    }

    bool give(const UsbDevice& d, std::string& error) {    // op_mu_ held, mu_ not: QEMU may take seconds
        const bool camera = d.kind == "camera";
        bool pinned;
        { std::lock_guard<std::mutex> l(mu_); pinned = camera || like(d) > 1; }
        const std::string qid = "wsmusb_" + std::to_string(d.vendor) + "_" + std::to_string(d.product) + "_" +
                                std::to_string(d.bus) + "_" + std::to_string(d.address) + "_" + std::to_string(++serial_);
        std::string args = "\"driver\":\"usb-host\",\"bus\":\"xhci.0\",\"id\":\"" + qid + "\"";
        // isobufs: QEMU collects finished transfers every 10 ms on Windows, and its ring for sound
        // and video holds 16 ms by default.
        if (!camera) args += ",\"vendorid\":" + std::to_string(d.vendor) + ",\"productid\":" + std::to_string(d.product) + ",\"isobufs\":8";
        if (pinned) args += ",\"hostbus\":" + std::to_string(d.bus) + ",\"hostaddr\":" + std::to_string(d.address);
        std::string reply;
        bool ok = host_.qmp("{\"execute\":\"device_add\",\"arguments\":{" + args + "}}", reply);
        if (ok) {
            // QEMU accepts a device given by its ids before it has opened it: ask whether it did.
            ok = false;
            for (int i = 0; i < 6 && !ok; ++i) {
                if (i) host_.wait_ms(500);
                if (!host_.qmp("{\"execute\":\"qom-get\",\"arguments\":{\"path\":\"/machine/peripheral/" + qid +
                               "\",\"property\":\"attached\"}}", reply)) break;
                ok = reply.find("true") != std::string::npos;
            }
            if (!ok) remove(qid);
        }
        std::lock_guard<std::mutex> l(mu_);
        if (ok) { links_.push_back({qid, d, pinned}); failures_.erase(place(d)); return true; }
        if (reply.empty()) error = "macOS did not answer. Try again in a moment.";
        else if (camera) error = "macOS could not take the camera. Restart macOS and try again.";
        else if (!usbdk_) error = "Windows is using this device. Install UsbDk, restart the PC, and connect it again.";
        else error = "Windows is using this device. Close the apps that use it, or plug it in again.";
        auto& f = failures_[place(d)];
        f.error = error;
        f.again_at = host_.now_ms() + (++f.count < 3 ? 5000 : 60000);
        return false;
    }

    bool remove(const std::string& qid) {
        std::string reply;
        return host_.qmp("{\"execute\":\"device_del\",\"arguments\":{\"id\":\"" + qid + "\"}}", reply) ||
               reply.find("DeviceNotFound") != std::string::npos;
    }
    bool take_back(const std::string& qid) {               // op_mu_ held, mu_ not
        if (!remove(qid)) return false;
        std::lock_guard<std::mutex> l(mu_);
        std::erase_if(links_, [&](const Link& link) { return link.qid == qid; });
        return true;
    }

    void load_remembered() {
        if (host_.remembered_file.empty()) return;
        std::ifstream f(host_.remembered_file);
        for (std::string line; std::getline(f, line);) if (!line.empty()) remembered_.insert(line);
    }
    void save_remembered() const {                         // mu_ held
        if (host_.remembered_file.empty()) return;
        std::ofstream f(host_.remembered_file, std::ios::trunc);
        for (const auto& k : remembered_) f << k << '\n';
    }

    static std::string escape(const std::string& s) {
        std::string r;
        for (char c : s) {
            if (c == '"' || c == '\\') { r += '\\'; r += c; }
            else r += static_cast<unsigned char>(c) < 0x20 ? ' ' : c;
        }
        return r;
    }

    static Host host_for(const std::string& root) {
        Host h;
        const std::string vm = root + "\\runtime\\reims-ctl\\vms\\wsm-default\\";
        h.enumerate = [root](std::vector<UsbDevice>& out) { return enumerate_usb(root, out); };
        h.qmp = [vm](const std::string& command, std::string& reply) { return wsm::core::QmpUnixClient(vm + "qmp.sock").execute(command, reply, 10000); };
        h.running = [root, vm]() -> std::string {
            if (std::ifstream(root + "\\runtime\\config\\setup-running").good()) return {};
            std::ifstream f(vm + "qemu.pid", std::ios::binary);
            return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        };
        h.now_ms = [] { return static_cast<int64_t>(GetTickCount64()); };
        h.wait_ms = [](int ms) { Sleep(static_cast<DWORD>(ms)); };
        h.usbdk = [] { return usbdk_installed(); };
        h.needed = [root, vm](const UsbDevice& d) {
            auto wide = [](const std::string& s) {
                std::wstring w(static_cast<size_t>(MultiByteToWideChar(CP_ACP, 0, s.data(), static_cast<int>(s.size()), nullptr, 0)), L'\0');
                if (!w.empty()) MultiByteToWideChar(CP_ACP, 0, s.data(), static_cast<int>(s.size()), w.data(), static_cast<int>(w.size()));
                return w;
            };
            return usb_drives_in_use({wide(root), wide(root + "\\runtime"), wide(vm), wide(vm + "disk.qcow2")}).count({d.vendor, d.product}) != 0;
        };
        h.remembered_file = root + "\\runtime\\config\\usb-devices.txt";
        return h;
    }

    Host host_;
    std::mutex op_mu_;                                     // one change at a time; held while QEMU works
    std::mutex mu_;                                        // the state below; never held while waiting
    bool looked_ = false, available_ = false, usbdk_ = false;
    std::string pid_;
    std::vector<UsbDevice> devices_;
    std::vector<Link> links_;
    std::set<std::string> manual_off_, remembered_;        // by place; by remember_key
    std::map<std::string, Failure> failures_;              // by place
    unsigned serial_ = 0;
};

}  // namespace wsm::runtime
