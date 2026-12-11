// The download accelerator against a server that gives each connection little and drops some.
#include "wsm/download_accelerator.hpp"
#include "wsm/api_access.hpp"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>
using namespace wsm::runtime;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
using Clock = std::chrono::steady_clock;
static double since(Clock::time_point t) { return std::chrono::duration<double>(Clock::now() - t).count(); }
static char at(uint64_t i) { return static_cast<char>((i * 2654435761ull) >> 13); }

struct Server {
    uint64_t size = 24u << 20;
    std::atomic<int> connections{0}, requests{0}, peak{0}, open{0};
    std::atomic<bool> parts{true}, drops{false}, hang{false};
    SOCKET listener{};
    int port = 0;
    Server() {
        listener = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        int n = sizeof a;
        bind(listener, reinterpret_cast<sockaddr*>(&a), n); listen(listener, 64);
        getsockname(listener, reinterpret_cast<sockaddr*>(&a), &n); port = ntohs(a.sin_port);
        std::thread([this] { for (;;) { SOCKET s = accept(listener, nullptr, nullptr); if (s == INVALID_SOCKET) return; std::thread([this, s] { serve(s); closesocket(s); --open; }).detach(); } }).detach();
    }
    void serve(SOCKET s) {
        const int id = ++connections; const int now = ++open; if (now > peak) peak = now;
        std::string in; char b[4096];
        for (;;) {
            size_t end;
            while ((end = in.find("\r\n\r\n")) == std::string::npos) { int n = recv(s, b, sizeof b, 0); if (n <= 0) return; in.append(b, static_cast<size_t>(n)); }
            const std::string head = in.substr(0, end + 4); in.erase(0, end + 4);
            const int request = ++requests;
            if (hang) { Sleep(60000); return; }
            uint64_t first = 0, last = size - 1;
            const bool range = parts && parse_byte_range(http_header(head, "Range"), first, last);
            if (last >= size) last = size - 1;
            std::string out = range ? "HTTP/1.1 206 Partial Content\r\nContent-Range: bytes " + std::to_string(first) + "-" + std::to_string(last) + "/" + std::to_string(size) + "\r\n" : "HTTP/1.1 200 OK\r\n";
            out += "Content-Length: " + std::to_string(last - first + 1) + "\r\n\r\n";
            send(s, out.data(), static_cast<int>(out.size()), 0);
            // About 6 MB/s for each connection.
            std::vector<char> chunk(65536);
            for (uint64_t i = first; i <= last;) {
                const size_t n = static_cast<size_t>((std::min)(static_cast<uint64_t>(chunk.size()), last - i + 1));
                for (size_t k = 0; k < n; ++k) chunk[k] = at(i + k);
                if (send(s, chunk.data(), static_cast<int>(n), 0) <= 0) return;
                i += n; Sleep(10);
                if (drops && (request % 5 == 0 || id == 2) && i > first + 300000) return;
            }
            if (http_header(head, "Connection") == "close") return;
        }
    }
};

// As the tool does it: CONNECT, then requests one after the other on the same connection.
static SOCKET tunnel(const std::string& proxy, const std::string& target, std::string* answer = nullptr) {
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); a.sin_port = htons(static_cast<u_short>(atoi(proxy.substr(proxy.rfind(':') + 1).c_str())));
    if (connect(s, reinterpret_cast<sockaddr*>(&a), sizeof a) != 0) return INVALID_SOCKET;
    const std::string r = "CONNECT " + target + " HTTP/1.1\r\nHost: " + target + "\r\n\r\n";
    send(s, r.data(), 20, 0); Sleep(20); send(s, r.data() + 20, static_cast<int>(r.size() - 20), 0);   // in pieces, as ureq writes it
    std::string got; char c;
    while (got.find("\r\n\r\n") == std::string::npos && recv(s, &c, 1, 0) == 1) got += c;
    if (answer) *answer = got.substr(0, got.find("\r\n"));
    return s;
}
static bool get(SOCKET s, uint64_t first, uint64_t last, std::string& head, uint64_t& bytes, bool& right) {
    const std::string r = "GET /BaseSystem.dmg HTTP/1.1\r\nhost: x\r\ncookie: AssetToken=1\r\nrange: bytes=" + std::to_string(first) + "-" + std::to_string(last) + "\r\n\r\n";
    send(s, r.data(), static_cast<int>(r.size()), 0);
    head.clear(); bytes = 0; right = true;
    char c; while (head.find("\r\n\r\n") == std::string::npos) { if (recv(s, &c, 1, 0) != 1) return false; head += c; }
    const uint64_t want = strtoull(http_header(head, "Content-Length").c_str(), nullptr, 10);
    const uint64_t start = head.find(" 206 ") != std::string::npos ? first : 0;
    std::vector<char> b(65536);
    while (bytes < want) {
        const int n = recv(s, b.data(), static_cast<int>((std::min)(static_cast<uint64_t>(b.size()), want - bytes)), 0);
        if (n <= 0) return false;
        for (int k = 0; k < n; ++k) right = right && b[static_cast<size_t>(k)] == at(start + bytes + static_cast<uint64_t>(k));
        bytes += static_cast<uint64_t>(n);
    }
    return true;
}

int main() {
    WSADATA w; WSAStartup(MAKEWORD(2, 2), &w);
    uint64_t a = 0, b = 0;
    CHECK(parse_byte_range("bytes=0-67108863", a, b) && a == 0 && b == 67108863);
    CHECK(!parse_byte_range("bytes=5-", a, b) && !parse_byte_range("bytes=-5", a, b) && !parse_byte_range("bytes=1-2,4-5", a, b) && !parse_byte_range("bytes=9-3", a, b));

    DownloadAccelerator::Options o;
    o.allowed = [](const std::string& host) { return host == "127.0.0.1"; };
    Server server;
    const std::string target = "127.0.0.1:" + std::to_string(server.port);
    std::string head; uint64_t bytes = 0; bool right = false;
    const uint64_t half = server.size / 2;
    double one = 0;
    {   // without it
        o.lanes = 1;
        DownloadAccelerator plain(o);
        const SOCKET s = tunnel(plain.address(), target);
        const auto t = Clock::now();
        CHECK(get(s, 0, server.size - 1, head, bytes, right) && right && bytes == server.size);
        one = since(t); closesocket(s);
    }
    o.lanes = 8;
    {
        DownloadAccelerator fast(o);
        const SOCKET s = tunnel(fast.address(), target);
        server.peak = 0;
        const auto t = Clock::now();
        // Two ranges in a row, as the tool asks; the second is already on its way.
        CHECK(get(s, 0, half - 1, head, bytes, right) && right && bytes == half && head.find(" 206 ") != std::string::npos);
        CHECK(get(s, half, server.size + 99, head, bytes, right) && right && bytes == half);
        const double eight = since(t);
        printf("24 MB: one connection %.1f s, eight %.1f s\n", one, eight);
        CHECK(eight * 3 < one && server.peak == 8);
        // Where an interrupted download goes on, in the middle of a block.
        CHECK(get(s, 5000001, 15000000, head, bytes, right) && right && bytes == 10000000);
        closesocket(s);
    }
    {
        server.drops = true;
        DownloadAccelerator fast(o);
        const SOCKET s = tunnel(fast.address(), target);
        CHECK(get(s, 0, server.size - 1, head, bytes, right) && right && bytes == server.size);
        closesocket(s); server.drops = false;
    }
    {   // A server that doesn't serve parts: its own answer goes through.
        server.parts = false;
        DownloadAccelerator fast(o);
        const SOCKET s = tunnel(fast.address(), target);
        CHECK(get(s, 0, half, head, bytes, right) && right && bytes == server.size && head.find(" 200 ") != std::string::npos);
        closesocket(s); server.parts = true;
    }
    {   // No open door for other programs.
        DownloadAccelerator fast;
        std::string answer;
        closesocket(tunnel(fast.address(), "example.com:443", &answer)); CHECK(answer.find(" 403 ") != std::string::npos);
        closesocket(tunnel(fast.address(), "apple.com.example.com:80", &answer)); CHECK(answer.find(" 403 ") != std::string::npos);
        closesocket(tunnel(fast.address(), "oscdn.apple.com:22", &answer)); CHECK(answer.find(" 403 ") != std::string::npos);
    }
    {   // Cancelled while the server says nothing: over at once.
        server.hang = true;
        auto fast = std::make_unique<DownloadAccelerator>(o);
        const SOCKET s = tunnel(fast->address(), target);
        std::thread waiting([&] { std::string h; uint64_t n; bool r; get(s, 0, half, h, n, r); });
        Sleep(400);
        const auto t = Clock::now();
        fast.reset();
        CHECK(since(t) < 2);
        waiting.join(); closesocket(s);
    }
    printf(failures ? "%d failures\n" : "all passed\n", failures);
    fflush(stdout);
    ExitProcess(static_cast<UINT>(failures != 0));
}
