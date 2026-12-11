#pragma once
// The USB drives this PC can't lose: the ones Windows, its page files, WSM or the macOS disk are on.
// Handing such a drive to macOS would take it from Windows while it runs from it.
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace wsm::runtime {

// "USB\VID_0781&PID_5581\..." -> {0x0781, 0x5581}; {0, 0}: not a USB device.
std::pair<unsigned, unsigned> usb_ids(const std::wstring& instance);

// The numbers of the disks a volume is on ('C').
std::set<unsigned long> disks_of_drive(wchar_t letter);

// Vendor and product of the USB devices behind these drives. `paths`: WSM's folders, links followed.
std::set<std::pair<unsigned, unsigned>> usb_drives_in_use(const std::vector<std::wstring>& paths);

}  // namespace wsm::runtime
