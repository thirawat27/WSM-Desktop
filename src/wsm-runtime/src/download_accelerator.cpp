#include "wsm/download_accelerator.hpp"
#include "wsm/api_access.hpp"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <map>
#include <mutex>
#include <sstream>
#include <thread>
#include <vector>

namespace wsm::runtime {
namespace {

bool send_all(SOCKET s, const char* data, size_t size) {
    while (size) {
        const int n = send(s, data, static_cast<int>(size < (1u << 20) ? size : (1u << 20)), 0);
        if (n <= 0) return false;
        data += n; size -= static_cast<size_t>(n);
    }
    return true;
}
bool send_all(SOCKET s, const std::string& data) { return send_all(s, data.data(), data.size()); }

// Reads to the end of an HTTP head; what came after it stays in `rest`.
bool read_head(SOCKET s, std::string& head, std::string& rest) {
    head.swap(rest); rest.clear();
    char b[8192];
    for (;;) {
        if (const size_t end = head.find("\r\n\r\n"); end != std::string::npos) {
            rest = head.substr(end + 4); head.resize(end + 4);
            return true;
        }
        if (head.size() > 65536) return false;
        const int n = recv(s, b, sizeof b, 0);
        if (n <= 0) return false;
        head.append(b, static_cast<size_t>(n));
    }
}

struct Upstream { std::string host, port; };

// `turn` spreads the connections over the server's addresses.
SOCKET dial(const Upstream& to, unsigned turn, DWORD receive_timeout_ms) {
    addrinfo want{}, *list = nullptr;
    want.ai_family = AF_UNSPEC; want.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(to.host.c_str(), to.port.c_str(), &want, &list) != 0) return INVALID_SOCKET;
    std::vector<addrinfo*> all;
    for (addrinfo* a = list; a; a = a->ai_next) all.push_back(a);
    SOCKET s = INVALID_SOCKET;
    for (size_t i = 0; i < all.size() && s == INVALID_SOCKET; ++i) {
        const addrinfo* a = all[(i + turn) % all.size()];
        s = WSASocketW(a->ai_family, SOCK_STREAM, IPPROTO_TCP, nullptr, 0, WSA_FLAG_OVERLAPPED | WSA_FLAG_NO_HANDLE_INHERIT);
        if (s == INVALID_SOCKET) continue;
        u_long nonblocking = 1, blocking = 0;
        ioctlsocket(s, FIONBIO, &nonblocking);
        connect(s, a->ai_addr, static_cast<int>(a->ai_addrlen));
        fd_set out, bad; FD_ZERO(&out); FD_ZERO(&bad); FD_SET(s, &out); FD_SET(s, &bad);
        timeval wait{8, 0};
        if (select(0, nullptr, &out, &bad, &wait) <= 0 || !FD_ISSET(s, &out)) { closesocket(s); s = INVALID_SOCKET; continue; }
        ioctlsocket(s, FIONBIO, &blocking);
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&receive_timeout_ms), sizeof receive_timeout_ms);
        const BOOL yes = TRUE;
        setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&yes), sizeof yes);
    }
    freeaddrinfo(list);
    return s;
}

// Sockets that must be closed to end a wait in recv. Closing happens once, under the lock.
class Open {
public:
    SOCKET add(SOCKET s) {
        if (s == INVALID_SOCKET) return s;
        std::lock_guard<std::mutex> l(m_);
        if (over_) { closesocket(s); return INVALID_SOCKET; }
        all_[s] = true;
        return s;
    }
    void close(SOCKET s) {
        if (s == INVALID_SOCKET) return;
        std::lock_guard<std::mutex> l(m_);
        if (all_.erase(s)) closesocket(s);
    }
    void end() {
        std::lock_guard<std::mutex> l(m_);
        over_ = true;
        // shutdown ends later calls, CancelIoEx the one that is waiting; their owners close them.
        for (auto& [s, _] : all_) { shutdown(s, SD_BOTH); CancelIoEx(reinterpret_cast<HANDLE>(s), nullptr); }
    }
private:
    std::mutex m_; std::map<SOCKET, bool> all_; bool over_ = false;
};

std::string without(const std::string& head, std::initializer_list<const char*> names) {
    std::istringstream in(head);
    std::string out, line;
    while (std::getline(in, line)) {
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        if (line.empty()) break;
        bool drop = false;
        for (const char* n : names) drop = drop || _strnicmp(line.c_str(), (std::string(n) + ":").c_str(), strlen(n) + 1) == 0;
        if (!drop) out += line + "\r\n";
    }
    return out;
}

// One file, fetched in blocks by several connections, a limited way ahead of the reader.
class Fetch {
public:
    Fetch(Upstream to, const std::string& request_head, uint64_t from, const DownloadAccelerator::Options& o)
        : to_(std::move(to)), head_(without(request_head, {"range", "connection", "proxy-connection", "accept-encoding"})), o_(o), next_(from / o.block), read_(from / o.block) {
        for (int i = 0; i < o_.lanes; ++i) lanes_.emplace_back([this, i] { lane(static_cast<unsigned>(i)); });
    }
    void cancel() {
        { std::lock_guard<std::mutex> l(m_); over_ = true; }
        open_.end();
        change_.notify_all();
    }
    ~Fetch() {
        cancel();
        for (auto& t : lanes_) t.join();
    }
    // The size of the whole file; 0 when the server doesn't serve parts of it.
    uint64_t size() {
        std::unique_lock<std::mutex> l(m_);
        change_.wait(l, [&] { return size_ || failed_ || over_; });
        return failed_ || over_ ? 0 : size_;
    }
    // Whether reading on from here needs no new start.
    bool holds(uint64_t from) {
        std::lock_guard<std::mutex> l(m_);
        return !failed_ && from / o_.block >= read_ && from / o_.block < read_ + o_.ahead;
    }
    bool send(SOCKET client, uint64_t from, uint64_t last) {
        while (from <= last) {
            const uint64_t index = from / o_.block;
            std::shared_ptr<std::string> block;
            {
                std::unique_lock<std::mutex> l(m_);
                read_ = index;
                blocks_.erase(blocks_.begin(), blocks_.lower_bound(index));
                change_.notify_all();
                change_.wait(l, [&] { return blocks_.count(index) || failed_ || over_; });
                if (failed_ || over_) return false;
                block = blocks_[index];
            }
            const uint64_t at = from - index * o_.block;
            if (at >= block->size()) return false;
            const uint64_t n = (std::min)(static_cast<uint64_t>(block->size()) - at, last - from + 1);
            if (!send_all(client, block->data() + at, static_cast<size_t>(n))) return false;
            from += n;
        }
        return true;
    }

private:
    void lane(unsigned number) {
        SOCKET s = INVALID_SOCKET;
        for (;;) {
            uint64_t index = 0;
            {
                std::unique_lock<std::mutex> l(m_);
                // The first block tells the size; the others wait for it.
                change_.wait(l, [&] { return over_ || failed_ || (size_ ? next_ * o_.block >= size_ || next_ < read_ + o_.ahead : !asked_); });
                if (over_ || failed_ || (size_ && next_ * o_.block >= size_)) break;
                index = next_++; asked_ = true;
            }
            auto data = std::make_shared<std::string>();
            bool ok = false, refused = false;
            for (int attempt = 0; attempt < 6 && !ok && !refused && !over_; ++attempt) {
                if (attempt) { open_.close(s); s = INVALID_SOCKET; pause(attempt); }
                if (s == INVALID_SOCKET) s = open_.add(dial(to_, number + static_cast<unsigned>(attempt), 15000));
                if (s == INVALID_SOCKET) continue;
                ok = get(s, index, *data, refused);
            }
            std::lock_guard<std::mutex> l(m_);
            if (ok) blocks_[index] = std::move(data);
            else failed_ = true;
            change_.notify_all();
        }
        open_.close(s);
    }
    void pause(int attempt) {
        std::unique_lock<std::mutex> l(m_);
        change_.wait_for(l, std::chrono::milliseconds(300 * attempt * attempt), [&] { return over_.load(); });
    }
    bool get(SOCKET s, uint64_t index, std::string& data, bool& refused) {
        const uint64_t first = index * o_.block;
        uint64_t last = first + o_.block - 1;
        { std::lock_guard<std::mutex> l(m_); if (size_ && last >= size_) last = size_ - 1; }
        std::string head, rest;
        if (!send_all(s, head_ + "Range: bytes=" + std::to_string(first) + "-" + std::to_string(last) + "\r\nAccept-Encoding: identity\r\nConnection: keep-alive\r\n\r\n") ||
            !read_head(s, head, rest)) return false;
        if (head.compare(0, 7, "HTTP/1.") != 0 || head.size() < 12) return false;
        if (head.compare(9, 3, "206") != 0) { refused = head[9] != '5' && head.compare(9, 3, "429") != 0; return false; }
        uint64_t a = 0, b = 0, total = 0;
        if (sscanf_s(http_header(head, "Content-Range").c_str(), "bytes %llu-%llu/%llu", &a, &b, &total) != 3 || a != first || b > last || b < a || !total) { refused = true; return false; }
        if (b != last && b + 1 != total) return false;
        const size_t want = static_cast<size_t>(b - a + 1);
        {
            std::lock_guard<std::mutex> l(m_);
            if (!size_) { size_ = total; change_.notify_all(); }      // the other lanes may begin
            else if (size_ != total) { refused = true; return false; } // another file by now
        }
        data = std::move(rest);
        if (data.size() > want) return false;
        size_t have = data.size();
        data.resize(want);
        while (have < want) {
            const int n = recv(s, data.data() + have, static_cast<int>(want - have), 0);
            if (n <= 0) return false;
            have += static_cast<size_t>(n);
        }
        return true;
    }

    const Upstream to_; const std::string head_; const DownloadAccelerator::Options o_;
    std::mutex m_; std::condition_variable change_;
    std::map<uint64_t, std::shared_ptr<std::string>> blocks_;
    uint64_t next_, read_, size_ = 0;
    bool asked_ = false, failed_ = false;
    std::atomic<bool> over_{false};
    Open open_;
    std::vector<std::thread> lanes_;
};

bool apple_or_github(const std::string& host) {
    for (const char* end : {".apple.com", ".cdn-apple.com", ".github.com", ".githubusercontent.com"}) {
        const std::string e = end, h = "." + host;
        if (h.size() >= e.size() && h.compare(h.size() - e.size(), e.size(), e) == 0) return true;
    }
    return false;
}
}  // namespace

bool parse_byte_range(const std::string& value, uint64_t& first, uint64_t& last) {
    if (value.rfind("bytes=", 0) != 0) return false;
    const size_t dash = value.find('-', 6);
    if (dash == std::string::npos || dash == 6 || dash + 1 == value.size() || value.size() > 48) return false;
    for (size_t i = 6; i < value.size(); ++i) if (i != dash && (value[i] < '0' || value[i] > '9')) return false;
    first = strtoull(value.c_str() + 6, nullptr, 10);
    last = strtoull(value.c_str() + dash + 1, nullptr, 10);
    return last >= first;
}

struct DownloadAccelerator::Impl {
    Options o;
    SOCKET listener = INVALID_SOCKET;
    std::string address;
    Open open;
    std::atomic<bool> over{false};
    std::thread accepting;
    std::mutex m; std::condition_variable idle; int serving = 0;
    std::mutex fetch_mu; std::string fetch_key; std::shared_ptr<Fetch> fetch;   // the file being downloaded

    void relay(SOCKET a, SOCKET b) {
        std::vector<char> buf(65536);
        for (;;) {
            const int n = recv(a, buf.data(), static_cast<int>(buf.size()), 0);
            if (n <= 0 || !send_all(b, buf.data(), static_cast<size_t>(n))) break;
        }
        shutdown(a, SD_BOTH); shutdown(b, SD_BOTH);
    }
    void tunnel(SOCKET client, const Upstream& to, const std::string& first) {
        const SOCKET up = open.add(dial(to, 0, 0));
        if (up == INVALID_SOCKET) return;
        if (send_all(up, first)) {
            std::thread back([&] { relay(up, client); });
            relay(client, up);
            back.join();
        }
        open.close(up);
    }
    // False when the server won't serve parts: the request then goes through as it came.
    bool accelerate(SOCKET client, const Upstream& to, const std::string& head, bool& sent) {
        uint64_t first = 0, last = 0;
        if (head.rfind("GET ", 0) != 0 || !parse_byte_range(http_header(head, "Range"), first, last) || last - first + 1 < o.least) return false;
        if (!http_header(head, "If-Range").empty()) return false;
        const std::string key = to.host + ":" + to.port + " " + head.substr(0, head.find("\r\n")) + http_header(head, "Cookie");
        std::shared_ptr<Fetch> f;
        {
            std::lock_guard<std::mutex> l(fetch_mu);
            if (!fetch || key != fetch_key || !fetch->holds(first)) { fetch.reset(); fetch = std::make_shared<Fetch>(to, head, first, o); fetch_key = key; }
            f = fetch;
        }
        const uint64_t size = f->size();
        if (!size || first >= size) {
            std::lock_guard<std::mutex> l(fetch_mu);
            if (fetch == f) fetch.reset();
            return false;
        }
        if (last >= size) last = size - 1;
        sent = send_all(client, "HTTP/1.1 206 Partial Content\r\nContent-Type: application/octet-stream\r\nAccept-Ranges: bytes\r\nContent-Length: " + std::to_string(last - first + 1) +
                                "\r\nContent-Range: bytes " + std::to_string(first) + "-" + std::to_string(last) + "/" + std::to_string(size) + "\r\n\r\n") &&
               f->send(client, first, last);
        return true;
    }
    void serve(SOCKET client) {
        std::string head, rest;
        if (!read_head(client, head, rest)) return;
        Upstream to{};
        const bool connect = head.rfind("CONNECT ", 0) == 0;
        if (connect) {
            const std::string target = head.substr(8, head.find(' ', 8) - 8);
            const size_t colon = target.rfind(':');
            if (colon != std::string::npos) to = {target.substr(0, colon), target.substr(colon + 1)};
        }
        // Only for the downloads it was made for: not a way out for other programs on this PC.
        if (to.host.empty() || (to.port != "443" && to.port != "80" && !o.allowed) || !(o.allowed ? o.allowed(to.host) : apple_or_github(to.host))) {
            send_all(client, std::string("HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"));
            return;
        }
        if (!send_all(client, std::string("HTTP/1.1 200 OK\r\n\r\n"))) return;
        if (to.port == "443") { tunnel(client, to, rest); return; }
        while (!over && read_head(client, head, rest)) {
            bool sent = false;
            if (accelerate(client, to, head, sent)) { if (!sent) return; continue; }
            // Anything else as it is, on a connection that ends with its answer.
            if (over) return;
            const size_t line = head.find("\r\n");
            tunnel(client, to, head.substr(0, line + 2) + without(head.substr(line + 2), {"connection"}) + "Connection: close\r\n\r\n" + rest);
            return;
        }
    }
};

DownloadAccelerator::DownloadAccelerator() : DownloadAccelerator(Options{}) {}

DownloadAccelerator::DownloadAccelerator(Options options) : impl_(std::make_shared<Impl>()) {
    impl_->o = std::move(options);
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return;
    impl_->listener = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP, nullptr, 0, WSA_FLAG_OVERLAPPED | WSA_FLAG_NO_HANDLE_INHERIT);
    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int len = sizeof a;
    if (impl_->listener == INVALID_SOCKET || bind(impl_->listener, reinterpret_cast<sockaddr*>(&a), sizeof a) != 0 || listen(impl_->listener, 16) != 0 ||
        getsockname(impl_->listener, reinterpret_cast<sockaddr*>(&a), &len) != 0) return;
    impl_->address = "http://127.0.0.1:" + std::to_string(ntohs(a.sin_port));
    impl_->accepting = std::thread([impl = impl_.get()] {
        for (;;) {
            const SOCKET accepted = accept(impl->listener, nullptr, nullptr);
            if (accepted == INVALID_SOCKET) { if (impl->over) return; Sleep(50); continue; }
            const SOCKET client = impl->open.add(accepted);
            if (client == INVALID_SOCKET) return;
            { std::lock_guard<std::mutex> l(impl->m); ++impl->serving; }
            std::thread([impl, client] {
                impl->serve(client);
                impl->open.close(client);
                std::lock_guard<std::mutex> l(impl->m);
                --impl->serving;
                impl->idle.notify_all();
            }).detach();
        }
    });
}

DownloadAccelerator::~DownloadAccelerator() {
    impl_->over = true;
    if (impl_->listener != INVALID_SOCKET) closesocket(impl_->listener);
    if (impl_->accepting.joinable()) impl_->accepting.join();
    impl_->open.end();
    {
        std::lock_guard<std::mutex> l(impl_->fetch_mu);
        if (impl_->fetch) impl_->fetch->cancel();
    }
    std::unique_lock<std::mutex> l(impl_->m);
    impl_->idle.wait(l, [&] { return impl_->serving == 0; });
    l.unlock();
    impl_->fetch.reset();
    WSACleanup();
}

const std::string& DownloadAccelerator::address() const { return impl_->address; }
}  // namespace wsm::runtime
