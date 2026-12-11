#pragma once
// Ports of macOS that Windows (and, if the user says so, other devices on the network) can reach.
// Kept in runtime\config\ports.txt, one "<windows port> <mac port> <pc|lan>" a line, and given to
// QEMU's user network each time macOS starts and whenever the list changes.
#include <algorithm>
#include <cstdio>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

namespace wsm::runtime {

struct PortForward {
    int host = 0, guest = 0;
    bool lan = false;            // other devices too; otherwise this PC only
    bool operator==(const PortForward&) const = default;
};

inline constexpr size_t kMaxPortForwards = 32;

// Why a port can't be added; empty: it can. `reserved`: WSM's own ports.
inline std::string port_forward_problem(const PortForward& p, const std::vector<PortForward>& have, const std::vector<int>& reserved) {
    if (p.host < 1024 || p.host > 65535) return "Choose a Windows port from 1024 to 65535.";
    if (p.guest < 1 || p.guest > 65535) return "Choose a Mac port from 1 to 65535.";
    if (std::find(reserved.begin(), reserved.end(), p.host) != reserved.end()) return "WSM itself uses Windows port " + std::to_string(p.host) + ". Choose another one.";
    for (const auto& h : have) if (h.host == p.host) return "Windows port " + std::to_string(p.host) + " is already in the list.";
    if (p.lan && p.guest == 22) return "macOS' remote login can't be opened to the network: its account has a password WSM made.";
    if (have.size() >= kMaxPortForwards) return "The list is full. Remove a port first.";
    return {};
}

inline std::vector<PortForward> parse_port_forwards(const std::string& text) {
    std::vector<PortForward> all;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        std::istringstream l(line);
        PortForward p;
        std::string who;
        if (!(l >> p.host >> p.guest >> who) || (who != "pc" && who != "lan")) continue;
        p.lan = who == "lan";
        if (port_forward_problem(p, all, {}).empty()) all.push_back(p);
    }
    return all;
}

inline std::string port_forwards_text(const std::vector<PortForward>& all) {
    std::string s;
    for (const auto& p : all) s += std::to_string(p.host) + " " + std::to_string(p.guest) + (p.lan ? " lan\n" : " pc\n");
    return s;
}

inline std::string port_forward_rule(const PortForward& p) {
    return std::string("tcp:") + (p.lan ? "0.0.0.0" : "127.0.0.1") + ":" + std::to_string(p.host);
}

// Makes QEMU's forwards match the list. `monitor` runs one command and returns what QEMU printed
// (it says nothing when all is well). Returns those that failed, usually because another program
// has the port.
class PortForwards {
public:
    using Monitor = std::function<bool(const std::string& command, std::string& printed)>;

    std::vector<int> apply(const std::vector<PortForward>& want, const Monitor& monitor) {
        std::string printed;
        // A macOS that ran before this did may have them already, from WSM's last run.
        if (unknown_) for (const auto& p : want) monitor("hostfwd_remove net0 " + port_forward_rule(p), printed);
        unknown_ = false;
        for (auto it = active_.begin(); it != active_.end();) {
            if (std::find(want.begin(), want.end(), *it) != want.end()) { ++it; continue; }
            if (!monitor("hostfwd_remove net0 " + port_forward_rule(*it), printed)) { ++it; continue; }
            it = active_.erase(it);
        }
        std::vector<int> failed;
        for (const auto& p : want) {
            if (std::find(active_.begin(), active_.end(), p) != active_.end()) continue;
            printed.clear();
            if (monitor("hostfwd_add net0 " + port_forward_rule(p) + "-:" + std::to_string(p.guest), printed) &&
                printed.find_first_not_of(" \r\n\t") == std::string::npos) active_.push_back(p);
            else failed.push_back(p.host);
        }
        return failed;
    }
    void macos_restarted() { active_.clear(); unknown_ = true; }

private:
    std::vector<PortForward> active_;        // what this QEMU has
    bool unknown_ = true;
};

}  // namespace wsm::runtime
