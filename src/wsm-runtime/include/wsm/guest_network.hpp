#pragma once
// macOS's network as macOS sees it: what Settings > Network shows, and what it can put right.
#include <cstdint>
#include <cstdlib>
#include <sstream>
#include <string>

namespace wsm::runtime {

struct GuestNetwork {
    bool answered = false;             // macOS ran the check
    std::string address, gateway;
    bool internet = false;
    int dns_ms = -1, connect_ms = -1;
    int64_t clock_behind_s = 0;        // how far macOS's clock is behind Windows'
    std::string share;                 // mounted, broken, off
};

// Whether ~/Windows answers. macOS refuses an SSH session the files of a network drive ("Operation
// not permitted") while Finder and apps read them, so that answer means the drive is there.
inline constexpr const char* kShareAnswers =
    "share_answers() { e=$(perl -e 'alarm 6; exec @ARGV' ls ~/Windows 2>&1 >/dev/null) && return 0; "
    "case \"$e\" in *'not permitted'*) return 0;; esac; return 1; }; ";

// One line for each thing. Every step has its own limit, so a dead network answers too.
inline std::string guest_network_command(const std::string& share_url) {
    return std::string(kShareAnswers) + "printf 'TIME %s\\n' $(date +%s); "
           "printf 'ADDRESS %s\\n' $(ipconfig getifaddr en0); "
           "printf 'GATEWAY %s\\n' $(route -n get default 2>/dev/null | awk '/gateway/{print $2}'); "
           "curl -s -o /dev/null -m 8 -w 'WEB %{http_code} %{time_namelookup} %{time_connect}\\n' http://captive.apple.com/hotspot-detect.html; "
           "if mount | grep -q \" on $HOME/Windows \"; then "
           "share_answers" + (share_url.empty() ? "" : " && curl -s -o /dev/null -m 6 -X OPTIONS '" + share_url + "'") +
           " && echo SHARE mounted || echo SHARE broken; else echo SHARE off; fi";
}

inline GuestNetwork parse_guest_network(const std::string& output, int64_t windows_time_s) {
    GuestNetwork n;
    std::istringstream in(output);
    for (std::string line; std::getline(in, line);) {
        std::istringstream words(line);
        std::string what, value;
        words >> what >> value;
        if (what == "TIME" && !value.empty()) { n.answered = true; n.clock_behind_s = windows_time_s - std::atoll(value.c_str()); }
        else if (what == "ADDRESS") n.address = value;
        else if (what == "GATEWAY") n.gateway = value;
        else if (what == "SHARE") n.share = value;
        else if (what == "WEB") {
            double dns = 0, connect = 0;
            words >> dns >> connect;
            n.internet = value == "200";
            if (dns > 0) n.dns_ms = static_cast<int>(dns * 1000 + 0.5);
            if (connect > 0) n.connect_ms = static_cast<int>((connect - dns) * 1000 + 0.5);
        }
    }
    return n;
}

// macOS's clock stands still while WSM pauses macOS or the PC sleeps, and macOS itself corrects it
// only now and then; web sites and Xcode refuse a wrong date meanwhile. Only a clock that is behind
// is touched, and Apple's time server comes first: the clock of Windows can be wrong as well.
inline std::string guest_clock_command(int64_t windows_time_s) {
    const std::string now = std::to_string(windows_time_s);
    return "if [ $((" + now + " - $(date +%s))) -gt 2 ]; then "
           "perl -e 'alarm 8; exec @ARGV' sudo -n sntp -sS time.apple.com >/dev/null 2>&1; "
           "[ $((" + now + " - $(date +%s))) -gt 2 ] && sudo -n date -u -f %s " + now + " >/dev/null; fi; true";
}

// A new address, a fresh DNS cache, and a Windows folder that answers nothing is let go, so that it
// can be connected again.
inline std::string guest_network_repair_command() {
    return std::string(kShareAnswers) + "sudo -n ipconfig set en0 DHCP; sudo -n dscacheutil -flushcache; sudo -n killall -HUP mDNSResponder; "
           "if mount | grep -q \" on $HOME/Windows \" && ! share_answers; "
           "then sudo -n umount -f ~/Windows; fi; sleep 2; true";
}
}  // namespace wsm::runtime
