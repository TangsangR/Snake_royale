// made by Tangsang rai
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace coil::net {

struct Endpoint {
    std::uint32_t ipv4{0}; // host byte order
    std::uint16_t port{0};

    bool valid() const noexcept { return port != 0; }
    bool operator==(const Endpoint& other) const noexcept { return ipv4 == other.ipv4 && port == other.port; }
    bool operator!=(const Endpoint& other) const noexcept { return !(*this == other); }
};

// Thin, non-blocking UDP socket with zero external dependencies.
// The platform headers (winsock2.h on Windows, BSD sockets elsewhere) live entirely in
// UdpSocket.cpp — including them here would collide with raylib's Rectangle/CloseWindow
// when a graphical client includes both.
class UdpSocket {
public:
    UdpSocket();
    ~UdpSocket();
    UdpSocket(UdpSocket&& other) noexcept;
    UdpSocket& operator=(UdpSocket&& other) noexcept;
    UdpSocket(const UdpSocket&) = delete;
    UdpSocket& operator=(const UdpSocket&) = delete;

    // Binds to `bindPort` (0 = pick an ephemeral port); the socket is non-blocking afterwards.
    bool open(std::uint16_t bindPort);
    void close() noexcept;

    bool isOpen() const noexcept;
    std::uint16_t localPort() const noexcept;

    bool setNonBlocking(bool on) noexcept;
    bool setAllowBroadcast(bool on) noexcept;

    bool sendTo(const void* data, std::size_t length, const Endpoint& to) noexcept;

    // Returns bytes read, or -1 when nothing is pending / on error.
    int recvFrom(void* buffer, std::size_t capacity, Endpoint& from) noexcept;

    // "127.0.0.1" | "localhost" | any dotted-quad IPv4 literal. Returns 0 when unresolvable.
    static std::uint32_t resolveIPv4(const std::string& host);
    static Endpoint makeEndpoint(const std::string& host, std::uint16_t port);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace coil::net
