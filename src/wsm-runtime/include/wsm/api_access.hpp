#pragma once
// Who may call the daemon's HTTP API, and which requests have to wait for each other.
#include <cctype>
#include <string>

namespace wsm::runtime {

inline constexpr int kApiPort = 17421;

// The value of a request header ("" when it has none).
inline std::string http_header(const std::string& request, const std::string& name) {
    const size_t end = request.find("\r\n\r\n");
    size_t at = request.find("\r\n");
    while (at != std::string::npos && at < end) {
        at += 2;
        const size_t stop = request.find("\r\n", at);
        bool same = at + name.size() < request.size() && request[at + name.size()] == ':';
        for (size_t i = 0; same && i < name.size(); ++i)
            same = std::tolower(static_cast<unsigned char>(request[at + i])) == std::tolower(static_cast<unsigned char>(name[i]));
        if (same) {
            size_t from = at + name.size() + 1, to = stop == std::string::npos ? request.size() : stop;
            while (from < to && (request[from] == ' ' || request[from] == '\t')) ++from;
            while (to > from && (request[to - 1] == ' ' || request[to - 1] == '\t')) --to;
            return request.substr(from, to - from);
        }
        at = stop;
    }
    return {};
}

// A browser lets any web site send requests to 127.0.0.1, and one could shut macOS down, delete it
// or hand over a camera. It always says which site asks (Origin, Sec-Fetch-Site), and a site that
// points its own name at 127.0.0.1 shows in Host. WSM's own page, its programs and scripts pass.
inline bool api_request_allowed(const std::string& request) {
    auto ours = [](const std::string& host) {
        const std::string port = ":" + std::to_string(kApiPort);
        for (const char* name : {"127.0.0.1", "localhost"})
            if (host == name || host == name + port) return true;
        return false;
    };
    const std::string host = http_header(request, "Host"), origin = http_header(request, "Origin");
    if (!host.empty() && !ours(host)) return false;
    if (!origin.empty() && (origin.rfind("http://", 0) != 0 || !ours(origin.substr(7)))) return false;
    const std::string site = http_header(request, "Sec-Fetch-Site");
    if (site != "cross-site" && site != "same-site") return true;
    // Opening WSM's page from a link is fine; it only shows itself.
    return request.rfind("GET / ", 0) == 0 || request.rfind("GET /setup ", 0) == 0;
}

// Shutting macOS down takes up to 90 seconds and a file dialog as long as the user likes. What the
// page asks for all the time must not wait for them: these answer from parts of WSM with locks of
// their own.
inline bool api_request_independent(const std::string& method, const std::string& path) {
    if (method == "OPTIONS" || path.rfind("/api/usb/", 0) == 0 || path.rfind("/api/network", 0) == 0) return true;
    if (method != "GET") return false;
    if (path.rfind("/api/", 0) != 0) return true;          // the page itself
    for (const char* p : {"/api/health", "/api/vm/status", "/api/share", "/api/desktop", "/api/setup/progress", "/api/setup/telemetry",
                          "/api/update/status", "/api/macos27/status", "/api/macos27/build", "/api/apps/install/status",
                          "/api/stream/status", "/api/stream/latency", "/api/stream/windows"})
        if (path == p) return true;
    return false;
}

// Requests that read or change the list of apps. The installer changes it too.
inline bool api_request_uses_apps(const std::string& path) {
    return path.rfind("/api/apps", 0) == 0 && path != "/api/apps/install/status";
}

inline std::string url_decode(const std::string& s) {
    auto hex = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size() && hex(s[i + 1]) >= 0 && hex(s[i + 2]) >= 0) {
            out.push_back(static_cast<char>(hex(s[i + 1]) * 16 + hex(s[i + 2])));
            i += 2;
        } else out.push_back(s[i] == '+' ? ' ' : s[i]);
    }
    return out;
}
}  // namespace wsm::runtime
