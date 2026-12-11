#pragma once
#include <winsock2.h>
#include <ws2tcpip.h>

namespace wsm::runtime {
// True when an SSH server greets on this port of 127.0.0.1 within the time. QEMU accepts the
// connection even while macOS is paused or still starting, so the greeting is what counts.
inline bool ssh_answers(int port, DWORD timeout_ms) {
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return false;
    bool greeted = false;
    SOCKET s = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP, nullptr, 0, WSA_FLAG_OVERLAPPED | WSA_FLAG_NO_HANDLE_INHERIT);
    if (s != INVALID_SOCKET) {
        u_long nonblocking = 1;
        ioctlsocket(s, FIONBIO, &nonblocking);
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_port = htons(static_cast<u_short>(port));
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        connect(s, reinterpret_cast<sockaddr*>(&a), sizeof a);
        fd_set in, bad;
        FD_ZERO(&in); FD_ZERO(&bad); FD_SET(s, &in); FD_SET(s, &bad);
        timeval wait{static_cast<long>(timeout_ms / 1000), static_cast<long>(timeout_ms % 1000 * 1000)};
        char b[4]{};
        greeted = select(0, &in, nullptr, &bad, &wait) > 0 && FD_ISSET(s, &in) &&
                  recv(s, b, 4, 0) == 4 && b[0] == 'S' && b[1] == 'S' && b[2] == 'H' && b[3] == '-';
        closesocket(s);
    }
    WSACleanup();
    return greeted;
}
}  // namespace wsm::runtime
