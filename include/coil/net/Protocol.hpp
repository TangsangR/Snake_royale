// made by Tangsang rai
#pragma once

#include "coil/core/Types.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace coil::net {

enum class PacketType : std::uint8_t {
    ClientJoin = 1,
    ClientInput = 2,
    ServerWelcome = 3,
    ServerSnapshot = 4,
    ServerElimination = 5,
    ServerRoster = 6,
    ClientLobby = 7,
    ServerRoomList = 8,
    ClientCreateRoom = 9,
    ClientJoinRoom = 10,
    ServerJoinResult = 11,
    ClientLeaveRoom = 12,
    ClientStartRoom = 13,
    ClientKick = 14,
    ServerRoomState = 15,
    ClientPing = 16,
    ServerPong = 17
};

enum class JoinResultCode : std::uint8_t { Ok = 0, NotFound = 1, BadPassword = 2, Full = 3 };

// Fixed-size wire limits keep every datagram inside a single MTU (no IP fragmentation).
inline constexpr std::size_t kMaxNameLen = 15;
inline constexpr std::size_t kMtuBytes = 1200;
inline constexpr std::uint16_t kDefaultPort = 7777;

#pragma pack(push, 1)

struct InputPacket {
    std::uint8_t type{static_cast<std::uint8_t>(PacketType::ClientInput)};
    std::uint32_t sequence{0};
    std::uint16_t quantizedAngle{0}; // Maps [0, 65535] -> [0, 2pi)
    std::uint8_t flags{0};           // bit 0 = boosting
};

struct JoinPacket {
    std::uint8_t type{static_cast<std::uint8_t>(PacketType::ClientJoin)};
    char name[16]{};
    std::uint8_t skinIndex{0};
};

struct WelcomePacket {
    std::uint8_t type{static_cast<std::uint8_t>(PacketType::ServerWelcome)};
    SnakeId yourId{kInvalidSnakeId};
    std::uint8_t mapId{0};
    std::uint16_t tickRate{60};
    std::uint16_t snapshotHz{20};
};

struct RosterEntry {
    SnakeId id{0};
    char name[16]{};
    std::uint8_t skinIndex{0};
    std::uint8_t flags{0}; // bit 0 = bot, bit 1 = alive
};

struct RosterPacket {
    std::uint8_t type{static_cast<std::uint8_t>(PacketType::ServerRoster)};
    std::uint16_t count{0};
};

// --- Lobby / rooms ---------------------------------------------------------------------
struct LobbyPacket {
    std::uint8_t type{static_cast<std::uint8_t>(PacketType::ClientLobby)};
    char name[16]{};
    std::uint8_t skinIndex{0};
};

struct RoomEntry {
    std::uint16_t roomId{0};
    char name[16]{};
    std::uint8_t players{0};
    std::uint8_t maxPlayers{8};
    std::uint8_t bots{0};
    std::uint8_t flags{0}; // bit 0 = locked (needs a passcode)
};

struct RoomListPacket {
    std::uint8_t type{static_cast<std::uint8_t>(PacketType::ServerRoomList)};
    std::uint16_t count{0};
};

struct CreateRoomPacket {
    std::uint8_t type{static_cast<std::uint8_t>(PacketType::ClientCreateRoom)};
    char name[16]{};
    char passcode[16]{};
    std::uint8_t maxPlayers{8};
    std::uint8_t bots{12};
    std::uint8_t mapId{0};
};

struct JoinRoomPacket {
    std::uint8_t type{static_cast<std::uint8_t>(PacketType::ClientJoinRoom)};
    std::uint16_t roomId{0};
    char passcode[16]{};
};

struct JoinResultPacket {
    std::uint8_t type{static_cast<std::uint8_t>(PacketType::ServerJoinResult)};
    std::uint16_t roomId{0};
    std::uint8_t result{0};
    SnakeId yourId{kInvalidSnakeId};
};

struct LeaveRoomPacket {
    std::uint8_t type{static_cast<std::uint8_t>(PacketType::ClientLeaveRoom)};
};

struct StartRoomPacket {
    std::uint8_t type{static_cast<std::uint8_t>(PacketType::ClientStartRoom)};
};

struct KickPacket {
    std::uint8_t type{static_cast<std::uint8_t>(PacketType::ClientKick)};
    SnakeId target{kInvalidSnakeId};
};

// Round-trip probe. The client sends a nonce, the server echoes it straight back without
// touching the simulation, so the client can time the real RTT instead of guessing it.
struct PingPacket {
    std::uint8_t type{static_cast<std::uint8_t>(PacketType::ClientPing)};
    std::uint32_t nonce{0};
};

struct PongPacket {
    std::uint8_t type{static_cast<std::uint8_t>(PacketType::ServerPong)};
    std::uint32_t nonce{0};
};

// Broadcast to every client in a room whenever ownership or the started flag changes.
struct RoomStatePacket {
    std::uint8_t type{static_cast<std::uint8_t>(PacketType::ServerRoomState)};
    std::uint16_t roomId{0};
    SnakeId ownerId{kInvalidSnakeId};
    std::uint8_t flags{0}; // bit 0 = match started
};

struct SnapshotHeader {
    std::uint8_t type{static_cast<std::uint8_t>(PacketType::ServerSnapshot)};
    Tick serverTick{0};
    float zoneX{0.0f};
    float zoneY{0.0f};
    float zoneRadius{kWorldInitialRadius};
    float zoneTimer{0.0f};
    std::uint8_t zonePhase{0};
    std::uint8_t zoneShrinking{0};
    SnakeId yourId{kInvalidSnakeId};
    std::uint8_t yourFlags{0}; // bit 0 = you are alive, bit 1 = match over
    std::uint16_t snakeCount{0};
    std::uint16_t orbCount{0};
    std::uint16_t coreCount{0};
    std::uint16_t aliveCount{0};
};

struct SnakeNetState {
    SnakeId id{0};
    float x{0.0f};
    float y{0.0f};
    std::uint16_t quantizedAngle{0};
    std::uint16_t mass{0};
    std::uint8_t flags{0}; // bit 0 = alive, bit 1 = boosting, bit 2 = slingshot, bit 3 = bot
    std::uint8_t skinIndex{0};
};

// Compact quantized orb / core-drop record (9 bytes).
struct OrbNetState {
    std::uint16_t x{0};
    std::uint16_t y{0};
    std::uint16_t mass{0};  // in 0.25 units
    std::uint8_t radius{0}; // in 0.25 units
    std::uint8_t colorIndex{0};
    std::uint8_t flags{0};  // bit 0 = death orb, bit 1 = core drop
};

#pragma pack(pop)

inline constexpr std::uint16_t quantizeAngle(float radians) noexcept {
    constexpr float kTwoPi = 6.283185307179586f;
    float norm = radians;
    while (norm < 0.0f) norm += kTwoPi;
    while (norm >= kTwoPi) norm -= kTwoPi;
    return static_cast<std::uint16_t>((norm / kTwoPi) * 65535.0f);
}

inline constexpr float dequantizeAngle(std::uint16_t q) noexcept {
    constexpr float kTwoPi = 6.283185307179586f;
    return (static_cast<float>(q) / 65535.0f) * kTwoPi;
}

// World coordinates live in [-3000, 3000] (arena radius 2600 + margin).
inline constexpr float kNetCoordMin = -3000.0f;
inline constexpr float kNetCoordSpan = 6000.0f;

inline std::uint16_t quantizeCoord(float v) noexcept {
    float t = (v - kNetCoordMin) / kNetCoordSpan;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return static_cast<std::uint16_t>(t * 65535.0f);
}

inline float dequantizeCoord(std::uint16_t q) noexcept {
    return kNetCoordMin + (static_cast<float>(q) / 65535.0f) * kNetCoordSpan;
}

inline std::uint16_t quantizeQuarter(float v) noexcept {
    if (v <= 0.0f) return 0;
    if (v >= 16383.0f) return 65535;
    return static_cast<std::uint16_t>(v * 4.0f);
}

inline float dequantizeQuarter(std::uint16_t q) noexcept {
    return static_cast<float>(q) * 0.25f;
}

inline std::uint8_t quantizeByte(float v) noexcept {
    if (v <= 0.0f) return 0;
    if (v >= 63.5f) return 255;
    return static_cast<std::uint8_t>(v * 4.0f);
}

inline float dequantizeByte(std::uint8_t q) noexcept {
    return static_cast<float>(q) * 0.25f;
}

template <typename T>
inline void appendPod(std::vector<std::byte>& buf, const T& value) {
    const std::size_t oldSize = buf.size();
    buf.resize(oldSize + sizeof(T));
    std::memcpy(buf.data() + oldSize, &value, sizeof(T));
}

template <typename T>
inline bool readPod(const std::byte* data, std::size_t size, std::size_t& offset, T& out) {
    if (offset + sizeof(T) > size) return false;
    std::memcpy(&out, data + offset, sizeof(T));
    offset += sizeof(T);
    return true;
}

// Copies a caller-supplied name into a fixed 16-byte field, always NUL-terminated.
inline void copyName(char (&dst)[16], const std::string& src) noexcept {
    const std::size_t n = std::min<std::size_t>(src.size(), kMaxNameLen);
    std::memcpy(dst, src.data(), n);
    dst[n] = '\0';
}

} // namespace coil::net
