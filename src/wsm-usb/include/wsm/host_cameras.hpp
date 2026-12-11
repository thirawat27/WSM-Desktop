#pragma once
// The cameras Windows has, and the USB address each gets in macOS. Both QEMU's libusb
// (src/wsm-usb) and wsmd read this list; the address comes from the camera's own id, so the two
// processes agree without talking and a camera keeps its address when it is plugged in again.
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace wsm::usb {
inline constexpr unsigned kCameraBus = 250;              // no real host controller gets this number
inline constexpr unsigned kTestCameraAddress = 127;
struct HostCamera { std::string name; std::wstring link; unsigned address = 0; };

// FNV-1a of the link picks 1..126; a taken address moves on to the next free one.
inline void assign_camera_addresses(std::vector<HostCamera>& cameras) {
    std::sort(cameras.begin(), cameras.end(), [](const HostCamera& a, const HostCamera& b) { return a.link < b.link; });
    bool taken[127]{};
    for (auto& c : cameras) {
        uint32_t h = 2166136261u;
        for (wchar_t ch : c.link) { h ^= towlower(ch); h *= 16777619u; }
        unsigned a = h % 126;
        for (int i = 0; i < 126 && taken[a]; ++i) a = (a + 1) % 126;
        taken[a] = true;
        c.address = a + 1;
    }
}

// Listing opens no camera, so its light stays off. The caller has COM initialised.
inline bool list_host_cameras(std::vector<HostCamera>& out) {
    out.clear();
    if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_LITE))) return false;
    IMFAttributes* want = nullptr;
    IMFActivate** found = nullptr;
    UINT32 count = 0;
    bool ok = SUCCEEDED(MFCreateAttributes(&want, 1)) &&
        SUCCEEDED(want->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE, MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID)) &&
        SUCCEEDED(MFEnumDeviceSources(want, &found, &count));
    for (UINT32 i = 0; i < count; ++i) {
        wchar_t *name = nullptr, *link = nullptr; UINT32 n = 0;
        found[i]->GetAllocatedString(MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME, &name, &n);
        found[i]->GetAllocatedString(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_SYMBOLIC_LINK, &link, &n);
        if (link) {
            HostCamera c; c.link = link;
            char text[512]{};
            if (name) WideCharToMultiByte(CP_UTF8, 0, name, -1, text, sizeof text - 1, nullptr, nullptr);
            c.name = *text ? text : "Camera";
            out.push_back(std::move(c));
        }
        CoTaskMemFree(name); CoTaskMemFree(link);
        found[i]->Release();
    }
    CoTaskMemFree(found);
    if (want) want->Release();
    MFShutdown();
    assign_camera_addresses(out);
    return ok;
}
}  // namespace wsm::usb
