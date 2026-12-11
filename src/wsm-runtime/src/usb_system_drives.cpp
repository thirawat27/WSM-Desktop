#include "wsm/usb_system_drives.hpp"

#include <windows.h>
#include <initguid.h>
#include <winioctl.h>
#include <cfgmgr32.h>
#include <cwchar>

namespace wsm::runtime {

// "USB\VID_0781&PID_5581\..." -> {0x0781, 0x5581}; {0, 0}: not a USB device.
std::pair<unsigned, unsigned> usb_ids(const std::wstring& instance) {
    unsigned vendor = 0, product = 0;
    if (_wcsnicmp(instance.c_str(), L"USB\\VID_", 8) != 0 || swscanf_s(instance.c_str() + 8, L"%4x", &vendor) != 1) return {};
    const auto at = instance.find(L"PID_", 8);
    if (at == std::wstring::npos || swscanf_s(instance.c_str() + at + 4, L"%4x", &product) != 1) return {};
    return {vendor, product};
}

// The numbers of the disks a volume is on ("C:").
std::set<DWORD> disks_of_drive(wchar_t letter) {
    std::set<DWORD> all;
    const std::wstring volume = std::wstring(L"\\\\.\\") + letter + L":";
    HANDLE h = CreateFileW(volume.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return all;
    alignas(8) unsigned char buf[1024]{};
    DWORD got = 0;
    if (DeviceIoControl(h, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, nullptr, 0, buf, sizeof buf, &got, nullptr)) {
        const auto* e = reinterpret_cast<const VOLUME_DISK_EXTENTS*>(buf);
        for (DWORD i = 0; i < e->NumberOfDiskExtents; ++i) all.insert(e->Extents[i].DiskNumber);
    }
    CloseHandle(h);
    return all;
}

// Vendor and product of the USB devices behind these drives. `paths`: WSM's folders, links followed.
std::set<std::pair<unsigned, unsigned>> usb_drives_in_use(const std::vector<std::wstring>& paths) {
    std::set<wchar_t> letters;
    auto add = [&](const std::wstring& p) { if (p.size() > 1 && p[1] == L':') letters.insert(static_cast<wchar_t>(towupper(p[0]))); };
    wchar_t windows[MAX_PATH]{};
    if (GetWindowsDirectoryW(windows, MAX_PATH)) add(windows);
    for (const auto& p : paths) {
        add(p);
        HANDLE h = CreateFileW(p.c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
        if (h == INVALID_HANDLE_VALUE) continue;
        wchar_t real[1024]{};
        const DWORD n = GetFinalPathNameByHandleW(h, real, 1024, VOLUME_NAME_DOS);
        CloseHandle(h);
        if (n > 4 && n < 1024) add(real + 4);                  // after \\?\ 
    }
    for (DWORD drives = GetLogicalDrives(), i = 0; i < 26; ++i)
        if ((drives & (1u << i)) && GetFileAttributesW((std::wstring(1, static_cast<wchar_t>(L'A' + i)) + L":\\pagefile.sys").c_str()) != INVALID_FILE_ATTRIBUTES)
            letters.insert(static_cast<wchar_t>(L'A' + i));
    std::set<DWORD> disks;
    for (wchar_t l : letters) disks.merge(disks_of_drive(l));

    std::set<std::pair<unsigned, unsigned>> all;
    GUID disk_interface = GUID_DEVINTERFACE_DISK;
    ULONG size = 0;
    if (CM_Get_Device_Interface_List_SizeW(&size, &disk_interface, nullptr, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS || size < 2) return all;
    std::vector<wchar_t> list(size);
    if (CM_Get_Device_Interface_ListW(&disk_interface, nullptr, list.data(), size, CM_GET_DEVICE_INTERFACE_LIST_PRESENT) != CR_SUCCESS) return all;
    for (const wchar_t* path = list.data(); *path; path += wcslen(path) + 1) {
        HANDLE h = CreateFileW(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) continue;
        STORAGE_DEVICE_NUMBER number{};
        DWORD got = 0;
        const bool ok = DeviceIoControl(h, IOCTL_STORAGE_GET_DEVICE_NUMBER, nullptr, 0, &number, sizeof number, &got, nullptr);
        CloseHandle(h);
        if (!ok || !disks.count(number.DeviceNumber)) continue;
        // \\?\usbstor#disk&ven...#serial#{...} -> USBSTOR\DISK&VEN...\SERIAL, then up to the USB device.
        std::wstring id(path + 4);
        if (const auto end = id.rfind(L"#{"); end != std::wstring::npos) id.resize(end);
        for (auto& c : id) if (c == L'#') c = L'\\';
        DEVINST node = 0;
        if (CM_Locate_DevNodeW(&node, id.data(), CM_LOCATE_DEVNODE_NORMAL) != CR_SUCCESS) continue;
        for (int up = 0; up < 6; ++up) {
            wchar_t name[MAX_DEVICE_ID_LEN]{};
            if (CM_Get_Device_IDW(node, name, MAX_DEVICE_ID_LEN, 0) != CR_SUCCESS) break;
            if (const auto ids = usb_ids(name); ids.first) { all.insert(ids); break; }
            if (CM_Get_Parent(&node, node, 0) != CR_SUCCESS) break;
        }
    }
    return all;
}

}  // namespace wsm::runtime
