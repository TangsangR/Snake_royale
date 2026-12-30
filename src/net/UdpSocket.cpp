// made by Tangsang rai
#include "coil/net/UdpSocket.hpp"

#include <cstring>
#include <utility>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#endif

namespace coil::net {

namespace {

#ifdef _WIN32
using NativeSocket = SOCKET;
using NativeLen = int;
constexpr NativeSocket kInvalidSocket = INVALID_SOCKET;

bool ensureRuntime() {
    static const bool ready = [] {
        WSADATA wsa{};
        return WSAStartup(MAKEWORD(2, 2), &wsa) == 0;
    }();
    return ready;
}
#else
using NativeSocket = int;
using NativeLen = socklen_t;
constexpr NativeSocket kInvalidSocket = -1;
bool ensureRuntime() { return true; }
#endif

} // namespace

struct UdpSocket::Impl {
    NativeSocket handle{kInvalidSocket};
    std::uint16_t localPort{0};
};

UdpSocket::UdpSocket() : impl_(std::make_unique<Impl>()) {}
UdpSocket::~UdpSocket() { close(); }
UdpSocket::UdpSocket(UdpSocket&& other) noexcept = default;
UdpSocket& UdpSocket::operator=(UdpSocket&& other) noexcept = default;

bool UdpSocket::open(std::uint16_t bindPort) {
    close();
    if (!impl_) impl_ = std::make_unique<Impl>();
    if (!ensureRuntime()) return false;

    const NativeSocket s = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == kInvalidSocket) return false;
    impl_->handle = s;

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(bindPort);

    if (::bind(impl_->handle, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        close();
        return false;
    }

    sockaddr_in bound{};
    NativeLen len = sizeof(bound);
    if (::getsockname(impl_->handle, reinterpret_cast<sockaddr*>(&bound), &len) == 0) {
        impl_->localPort = ntohs(bound.sin_port);
    }

    setNonBlocking(true);
    return true;
}

void UdpSocket::close() noexcept {
    if (!impl_ || impl_->handle == kInvalidSocket) return;
#ifdef _WIN32
    ::closesocket(impl_->handle);
#else
    ::close(impl_->handle);
#endif
    impl_->handle = kInvalidSocket;
    impl_->localPort = 0;
}

bool UdpSocket::isOpen() const noexcept { return impl_ && impl_->handle != kInvalidSocket; }
std::uint16_t UdpSocket::localPort() const noexcept { return impl_ ? impl_->localPort : 0; }

bool UdpSocket::setNonBlocking(bool on) noexcept {
    if (!isOpen()) return false;
#ifdef _WIN32
    u_long mode = on ? 1ul : 0ul;
    return ::ioctlsocket(impl_->handle, FIONBIO, &mode) == 0;
#else
    const int flags = ::fcntl(impl_->handle, F_GETFL, 0);
    if (flags < 0) return false;
    return ::fcntl(impl_->handle, F_SETFL, on ? (flags | O_NONBLOCK) : (flags & ~O_NONBLOCK)) == 0;
#endif
}

bool UdpSocket::setAllowBroadcast(bool on) noexcept {
    if (!isOpen()) return false;
    const int value = on ? 1 : 0;
    return ::setsockopt(impl_->handle, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&value),
                        sizeof(value)) == 0;
}

bool UdpSocket::sendTo(const void* data, std::size_t length, const Endpoint& to) noexcept {
    if (!isOpen() || !to.valid()) return false;
    sockaddr_in dst{};
    dst.sin_family = AF_INET;
    dst.sin_port = htons(to.port);
    dst.sin_addr.s_addr = htonl(to.ipv4);
    const auto sent = ::sendto(impl_->handle, static_cast<const char*>(data), static_cast<int>(length), 0,
                               reinterpret_cast<const sockaddr*>(&dst), sizeof(dst));
    return sent >= 0 && static_cast<std::size_t>(sent) == length;
}

int UdpSocket::recvFrom(void* buffer, std::size_t capacity, Endpoint& from) noexcept {
    if (!isOpen()) return -1;
    sockaddr_in src{};
    NativeLen len = sizeof(src);
    const auto got = ::recvfrom(impl_->handle, static_cast<char*>(buffer), static_cast<int>(capacity), 0,
                               reinterpret_cast<sockaddr*>(&src), &len);
    if (got <= 0) return -1;
    from.ipv4 = ntohl(src.sin_addr.s_addr);
    from.port = ntohs(src.sin_port);
    return static_cast<int>(got);
}

std::uint32_t UdpSocket::resolveIPv4(const std::string& host) {
    if (host.empty() || host == "localhost") return 0x7F000001u; // 127.0.0.1

#ifdef _WIN32
    // inet_pton/getaddrinfo only get declared by ws2tcpip.h when the target is Vista or
    // newer, which depends on the compiler's default _WIN32_WINNT. gethostbyname() is old
    // enough to be unconditional in winsock2.h, and it parses dotted quads as well.
    if (!ensureRuntime()) return 0;
    const hostent* entry = ::gethostbyname(host.c_str());
    if (entry == nullptr || entry->h_addr_list == nullptr || entry->h_addr_list[0] == nullptr) return 0;
    std::uint32_t raw = 0;
    std::memcpy(&raw, entry->h_addr_list[0], sizeof(raw));
    return ntohl(raw);
#else
    in_addr parsed{};
    if (::inet_pton(AF_INET, host.c_str(), &parsed) == 1) return ntohl(parsed.s_addr);

    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    addrinfo* result = nullptr;
    if (::getaddrinfo(host.c_str(), nullptr, &hints, &result) != 0 || result == nullptr) return 0;
    const auto* sin = reinterpret_cast<const sockaddr_in*>(result->ai_addr);
    const std::uint32_t ip = ntohl(sin->sin_addr.s_addr);
    ::freeaddrinfo(result);
    return ip;
#endif
}

Endpoint UdpSocket::makeEndpoint(const std::string& host, std::uint16_t port) {
    return Endpoint{resolveIPv4(host), port};
}

} // namespace coil::net
