#pragma once
// The devices of Windows that macOS can be given: every camera (shown to macOS by src/wsm-usb, so
// Windows keeps its driver) and the USB devices QEMU can pass through whole.
#include <winsock2.h>
#include <windows.h>
#include <initguid.h>
#include <devpkey.h>
#include <cfgmgr32.h>
#include <cstdint>
#include <cstdio>
#include <cwchar>
#include <string>
#include <type_traits>
#include <vector>
#include "wsm/host_cameras.hpp"
#include "wsm/libusb_abi.hpp"

namespace wsm::runtime {
struct UsbDevice {
    unsigned bus = 0, address = 0, product = 0, vendor = 0;
    std::string kind;      // camera, apple, bluetooth, audio, storage, controller, serial, network, printer, smartcard, other
    std::string name;
};

// What a device is, from its own class or else its interfaces' (class, subclass, protocol).
// Empty: never offered. Hubs, and the keyboard or mouse in use on this PC.
struct UsbClass { uint8_t cls, sub, protocol; };
inline std::string usb_kind(unsigned vendor, UsbClass device, const std::vector<UsbClass>& interfaces) {
    if (device.cls == 9) return {};
    if (vendor == 0x05ac) {
        bool input = !interfaces.empty();
        for (const auto& i : interfaces) input = input && i.cls == 3;
        return input ? "" : "apple";
    }
    auto has = [&](int cls, int sub = -1, int protocol = -1) {
        auto is = [&](UsbClass c) { return c.cls == cls && (sub < 0 || c.sub == sub) && (protocol < 0 || c.protocol == protocol); };
        if (is(device)) return true;
        for (const auto& i : interfaces) if (is(i)) return true;
        return false;
    };
    if (has(3, 1, 1) || has(3, 1, 2)) return {};       // boot keyboard or mouse
    if (has(0xE0, 1, 1)) return "bluetooth";
    if (has(0x0E)) return {};                         // a camera: listed by Windows' camera list
    if (has(8)) return "storage";
    if (has(1)) return "audio";
    if (has(0x0B)) return "smartcard";
    if (has(7)) return "printer";
    if (has(2, 6) || has(2, 0x0D) || has(0xE0, 1, 3)) return "network";
    if (has(2)) return "serial";
    if (has(0xFF, 0x5D) || has(0xFF, 0x47)) return "controller";   // Xbox 360, Xbox One
    if (has(3)) return "controller";                   // any other HID: gamepads, security keys, dials
    return "other";
}

// The name a device gave Windows, else Windows' own for it.
inline std::string usb_device_name(unsigned vendor, unsigned product) {
    wchar_t want[32]; swprintf_s(want, L"USB\\VID_%04X&PID_%04X\\", vendor, product);
    ULONG size = 0;
    const ULONG flags = CM_GETIDLIST_FILTER_ENUMERATOR | CM_GETIDLIST_FILTER_PRESENT;
    if (CM_Get_Device_ID_List_SizeW(&size, L"USB", flags) != CR_SUCCESS || !size) return {};
    std::vector<wchar_t> ids(size);
    if (CM_Get_Device_ID_ListW(L"USB", ids.data(), size, flags) != CR_SUCCESS) return {};
    for (const wchar_t* id = ids.data(); *id; id += wcslen(id) + 1) {
        if (_wcsnicmp(id, want, wcslen(want)) != 0) continue;
        DEVINST node = 0;
        if (CM_Locate_DevNodeW(&node, const_cast<wchar_t*>(id), CM_LOCATE_DEVNODE_NORMAL) != CR_SUCCESS) continue;
        for (const DEVPROPKEY* key : {&DEVPKEY_Device_BusReportedDeviceDesc, &DEVPKEY_Device_FriendlyName, &DEVPKEY_Device_DeviceDesc}) {
            wchar_t text[256]{}; ULONG bytes = sizeof text - 2; DEVPROPTYPE type = 0;
            if (CM_Get_DevNode_PropertyW(node, key, &type, reinterpret_cast<PBYTE>(text), &bytes, 0) != CR_SUCCESS || !*text) continue;
            char utf8[768]{};
            WideCharToMultiByte(CP_UTF8, 0, text, -1, utf8, sizeof utf8 - 1, nullptr, nullptr);
            if (*utf8) return utf8;
        }
    }
    return {};
}

// UsbDk lets QEMU open a device that a driver of Windows holds. Cameras do not need it.
inline bool usbdk_installed() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\UsbDk", 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return false;
    RegCloseKey(key);
    return true;
}

inline std::string qemu_bin(const std::string& root) { return root + "\\runtime\\reims-ctl\\qemu\\current\\bin\\"; }
inline bool file_exists(const std::string& path) {
    const DWORD a = GetFileAttributesA(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

// Lists without opening or rebinding anything. False: this runtime has no USB support.
inline bool enumerate_usb(const std::string& root, std::vector<UsbDevice>& result) {
    result.clear();
    const std::string real = qemu_bin(root) + "wsm-libusb.dll";
    const bool layer = file_exists(real);              // src/wsm-usb is in place
    if (layer) {
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        std::vector<wsm::usb::HostCamera> cameras;
        wsm::usb::list_host_cameras(cameras);
        if (SUCCEEDED(com)) CoUninitialize();
        for (auto& c : cameras) result.push_back({wsm::usb::kCameraBus, c.address, 0x0102, 0x1d6b, "camera", std::move(c.name)});
    }
    HMODULE lib = LoadLibraryA(layer ? real.c_str() : (qemu_bin(root) + "libusb-1.0.dll").c_str());
    if (!lib) return layer;
    auto get = [&](auto& f, const char* name) { f = reinterpret_cast<std::decay_t<decltype(f)>>(GetProcAddress(lib, name)); return f != nullptr; };
    int (*init)(void**) = nullptr; void (*finish)(void*) = nullptr;
    intptr_t (*list)(void*, libusb_device***) = nullptr; void (*free_list)(libusb_device**, int) = nullptr;
    int (*describe)(libusb_device*, libusb_device_descriptor*) = nullptr;
    uint8_t (*bus)(libusb_device*) = nullptr; uint8_t (*address)(libusb_device*) = nullptr;
    int (*config_of)(libusb_device*, uint8_t, libusb_config_descriptor**) = nullptr; void (*free_config)(libusb_config_descriptor*) = nullptr;
    int (*set_option)(void*, int, ...) = nullptr;
    bool ok = get(init, "libusb_init") && get(finish, "libusb_exit") && get(list, "libusb_get_device_list") &&
              get(free_list, "libusb_free_device_list") && get(describe, "libusb_get_device_descriptor") &&
              get(bus, "libusb_get_bus_number") && get(address, "libusb_get_device_address") &&
              get(config_of, "libusb_get_config_descriptor") && get(free_config, "libusb_free_config_descriptor");
    void* context = nullptr; libusb_device** devices = nullptr;
    if (ok) ok = init(&context) == 0;
    // QEMU's usb-host turns on libusb's UsbDk backend when UsbDk is installed, and that backend
    // numbers buses and addresses differently from the default one (a Bluetooth adapter: bus 1
    // addr 7 here, bus 2 addr 15 for QEMU). The list must use the same or device_add looks for
    // the wrong device.
    if (ok && get(set_option, "libusb_set_option")) set_option(context, 1 /*LIBUSB_OPTION_USE_USBDK*/);
    if (ok) {
        const intptr_t count = list(context, &devices);
        ok = count >= 0;
        for (intptr_t i = 0; i < count; ++i) {
            libusb_device_descriptor d{};
            if (describe(devices[i], &d) != 0) continue;
            std::vector<UsbClass> interfaces;
            libusb_config_descriptor* config = nullptr;
            if (d.bDeviceClass != 9 && config_of(devices[i], 0, &config) == 0) {
                for (int n = 0; n < config->bNumInterfaces; ++n) {
                    if (config->interface_[n].num_altsetting < 1) continue;
                    const auto& a = config->interface_[n].altsetting[0];
                    interfaces.push_back({a.bInterfaceClass, a.bInterfaceSubClass, a.bInterfaceProtocol});
                }
                free_config(config);
            }
            std::string kind = usb_kind(d.idVendor, {d.bDeviceClass, d.bDeviceSubClass, d.bDeviceProtocol}, interfaces);
            if (kind.empty()) continue;
            result.push_back({bus(devices[i]), address(devices[i]), d.idProduct, d.idVendor, std::move(kind), usb_device_name(d.idVendor, d.idProduct)});
        }
        if (devices) free_list(devices, 1);
    }
    if (context) finish(context);
    FreeLibrary(lib);
    return ok || layer;
}

// Puts src/wsm-usb between QEMU and libusb: QEMU's libusb-1.0.dll becomes wsm-libusb.dll and ours
// takes its name. Done again after an update of either. QEMU must not be running.
inline bool install_usb_layer(const std::string& root, const std::string& ours, std::string& error) {
    auto read = [](const std::string& path) {
        std::string s; FILE* f = fopen(path.c_str(), "rb"); if (!f) return s;
        std::vector<char> b(65536);
        for (size_t n; (n = fread(b.data(), 1, b.size(), f)) > 0;) s.append(b.data(), n);
        fclose(f); return s;
    };
    const std::string used = qemu_bin(root) + "libusb-1.0.dll", real = qemu_bin(root) + "wsm-libusb.dll";
    const std::string want = read(ours), now = read(used);
    if (want.empty() || now.empty()) { error = "file missing"; return false; }
    if (want == now && file_exists(real)) return true;
    if (now.find("wsm_usb_version") == std::string::npos && !CopyFileA(used.c_str(), real.c_str(), FALSE)) {
        error = "could not keep libusb-1.0.dll: " + std::to_string(GetLastError());
        return false;
    }
    if (!file_exists(real)) { error = "wsm-libusb.dll is missing"; return false; }
    const std::string part = used + ".new";            // whole or not at all: QEMU cannot start without it
    if (!CopyFileA(ours.c_str(), part.c_str(), FALSE) ||
        !MoveFileExA(part.c_str(), used.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        error = "could not replace libusb-1.0.dll: " + std::to_string(GetLastError());
        DeleteFileA(part.c_str());
        return false;
    }
    return true;
}
}  // namespace wsm::runtime
