// The Windows drives share (WebDAV): what macOS does to a file must never lose it on Windows.
// Runs the real server on a loopback port against a temporary folder.
#include "wsm/remote_drives.hpp"
#include "wsm/webdav_server.hpp"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>

namespace fs = std::filesystem;
static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static constexpr uint16_t kPort = 17499;
static const std::string kToken = "0123456789abcdef0123456789abcdef";

// A mapped drive whose server is gone must not hold up anything else.
static void remote_drives() {
    using namespace std::chrono;
    using wsm::runtime::DriveSpace;
    std::atomic<int> asked{0};
    std::atomic<bool> back{false};
    wsm::runtime::RemoteDrives drives([&](char letter) -> std::optional<DriveSpace> {
        if (letter == 'N') return DriveSpace{10, 100};
        ++asked;
        for (int i = 0; i < 60 && !back; ++i) std::this_thread::sleep_for(milliseconds(10));
        if (back) return DriveSpace{1, 2};
        return {};
    }, milliseconds(100), milliseconds(50));
    const auto took = [](auto&& f) { const auto t = steady_clock::now(); f(); return duration_cast<milliseconds>(steady_clock::now() - t).count(); };
    CHECK(drives.reach('N') && drives.reach('N')->total == 100);
    CHECK(took([&] { CHECK(!drives.reach('Z')); }) < 400);           // not the 600 ms Windows takes here
    CHECK(took([&] { for (int i = 0; i < 20; ++i) CHECK(!drives.reach('Z')); }) < 200);      // and no second wait
    CHECK(asked == 1);                                               // one question, not twenty
    CHECK(drives.reach('N').has_value());
    back = true;                                                     // the server answers again
    bool seen = false;
    for (int i = 0; i < 100 && !seen; ++i) { seen = drives.reach('Z').has_value(); std::this_thread::sleep_for(milliseconds(20)); }
    CHECK(seen);
}

static SOCKET dial() {
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    DWORD to = 5000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&to), sizeof(to));
    sockaddr_in a{};
    a.sin_family = AF_INET; a.sin_port = htons(kPort); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(s, reinterpret_cast<sockaddr*>(&a), sizeof(a)) != 0) { closesocket(s); return INVALID_SOCKET; }
    return s;
}
static void put(SOCKET s, const std::string& d) { send(s, d.data(), static_cast<int>(d.size()), 0); }
// One response with its body, by Content-Length.
static std::string take(SOCKET s, bool body = true) {
    std::string r; char b[65536];
    size_t need = std::string::npos;
    while (need == std::string::npos || r.size() < need) {
        int n = recv(s, b, sizeof(b), 0);
        if (n <= 0) break;
        r.append(b, static_cast<size_t>(n));
        const auto h = r.find("\r\n\r\n");
        if (need == std::string::npos && h != std::string::npos) {
            const auto c = r.find("Content-Length: ");
            need = h + 4 + (body && c != std::string::npos ? std::strtoull(r.c_str() + c + 16, nullptr, 10) : 0);
        }
    }
    return r;
}
static int ask(const std::string& head, const std::string& data = {}) {
    SOCKET s = dial();
    if (s == INVALID_SOCKET) return 0;
    put(s, head + "Host: 10.0.2.2\r\nConnection: close\r\nContent-Length: " + std::to_string(data.size()) + "\r\n\r\n" + data);
    const std::string r = take(s);
    closesocket(s);
    return r.size() > 12 ? std::atoi(r.c_str() + 9) : 0;
}
static std::string slurp(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), {});
}
static void write(const fs::path& p, const std::string& d) { std::ofstream(p, std::ios::binary | std::ios::trunc) << d; }
static size_t entries(const fs::path& d) { size_t n = 0; for (auto& e : fs::directory_iterator(d)) { (void)e; ++n; } return n; }

int main() {
    remote_drives();
    WSADATA w{}; WSAStartup(MAKEWORD(2, 2), &w);
    const fs::path dir = fs::temp_directory_path() / ("wsm-share-" + std::to_string(GetCurrentProcessId()));
    fs::create_directories(dir);
    wsm::runtime::WebDavServer server(kPort, kToken);
    std::string err;
    CHECK(server.start(err));
    const std::string base = "/" + kToken + "/" + wsm::runtime::share_url_path(dir.wstring());
    const std::string host = "http://10.0.2.2:" + std::to_string(kPort);
    auto move = [&](const std::string& verb, const std::string& from, const std::string& to, const std::string& extra = {}) {
        return ask(verb + " " + base + "/" + from + " HTTP/1.1\r\nDestination: " + host + base + "/" + to + "\r\n" + extra);
    };

    // A rename that only changes letter case: the same file on Windows, so it must survive.
    write(dir / "report.txt", "keep me");
    const int renamed = move("MOVE", "report.txt", "Report.txt");
    CHECK(renamed == 201 || renamed == 204);
    CHECK(slurp(dir / "Report.txt") == "keep me");
    bool cased = false;
    for (auto& e : fs::directory_iterator(dir)) cased |= e.path().filename() == "Report.txt";
    CHECK(cased);
    // Copying a file onto itself is refused and changes nothing.
    CHECK(move("COPY", "Report.txt", "report.txt") == 403);
    CHECK(slurp(dir / "Report.txt") == "keep me");

    // A save that can't finish (macOS paused, shut down or lost its connection) leaves the old file.
    write(dir / "thesis.txt", "the old version");
    {
        SOCKET s = dial();
        put(s, "PUT " + base + "/thesis.txt HTTP/1.1\r\nHost: x\r\nContent-Length: 100000\r\n\r\n" + std::string(5000, 'x'));
        Sleep(200);
        closesocket(s);
        Sleep(300);
    }
    CHECK(slurp(dir / "thesis.txt") == "the old version");
    CHECK(entries(dir) == 2);   // and no half-written copy next to it
    CHECK(ask("PUT " + base + "/thesis.txt HTTP/1.1\r\n", "the new version") == 204);
    CHECK(slurp(dir / "thesis.txt") == "the new version");
    CHECK(ask("PUT " + base + "/fresh.txt HTTP/1.1\r\n", "") == 201);
    CHECK(fs::exists(dir / "fresh.txt") && fs::file_size(dir / "fresh.txt") == 0);

    // Replacing a file a Windows program has open fails, and that file stays.
    write(dir / "new.txt", "new");
    write(dir / "open.txt", "open in Windows");
    {
        HANDLE h = CreateFileW((dir / "open.txt").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        CHECK(move("MOVE", "new.txt", "open.txt") >= 400);
        CloseHandle(h);
    }
    CHECK(slurp(dir / "open.txt") == "open in Windows");
    CHECK(slurp(dir / "new.txt") == "new");
    CHECK(move("MOVE", "new.txt", "open.txt", "Overwrite: F\r\n") == 412);
    CHECK(move("MOVE", "new.txt", "open.txt") == 204);
    CHECK(slurp(dir / "open.txt") == "new" && !fs::exists(dir / "new.txt"));
    // A folder over a folder: the new contents, nothing of the old.
    fs::create_directories(dir / "a"); write(dir / "a" / "1", "1");
    fs::create_directories(dir / "b"); write(dir / "b" / "2", "2");
    CHECK(move("MOVE", "a", "b") == 204);
    CHECK(fs::exists(dir / "b" / "1") && !fs::exists(dir / "b" / "2") && !fs::exists(dir / "a"));

    // curl and some apps wait for "100 Continue" before sending a large body.
    {
        SOCKET s = dial();
        put(s, "PUT " + base + "/big.bin HTTP/1.1\r\nHost: x\r\nExpect: 100-continue\r\nConnection: close\r\nContent-Length: 4\r\n\r\n");
        DWORD to = 1500; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&to), sizeof(to));
        char b[256]; int n = recv(s, b, sizeof(b), 0);
        CHECK(n > 12 && std::string(b, 12) == "HTTP/1.1 100");
        put(s, "data");
        CHECK(take(s).find("201") != std::string::npos);
        closesocket(s);
        CHECK(slurp(dir / "big.bin") == "data");
    }
    // A range past the end of a file is an error, not the whole file.
    CHECK(ask("GET " + base + "/open.txt HTTP/1.1\r\nRange: bytes=500-\r\n") == 416);

    // Many small reads on one connection, as Finder does: no pauses between them.
    {
        write(dir / "small.bin", std::string(3000, 's'));
        SOCKET s = dial();
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 200; ++i) {
            put(s, "GET " + base + "/small.bin HTTP/1.1\r\nHost: x\r\n\r\n");
            if (take(s).size() < 3000) { CHECK(!"short answer"); break; }
        }
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
        std::printf("200 small reads: %lld ms\n", static_cast<long long>(ms));
        CHECK(ms < 2000);
        closesocket(s);
    }

    server.stop();
    std::error_code ec; fs::remove_all(dir, ec);
    if (!failures) std::puts("share server tests passed");
    return failures ? 1 : 0;
}
