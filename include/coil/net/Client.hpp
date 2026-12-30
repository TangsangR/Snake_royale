// made by Tangsang rai
#pragma once

#include "coil/net/Protocol.hpp"
#include "coil/net/UdpSocket.hpp"
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace coil::net {

struct NetOrb {
    float x{0.0f};
    float y{0.0f};
    float mass{0.0f};
    float radius{0.0f};
    std::uint8_t colorIndex{0};
    bool deathOrb{false};
};

struct NetCore {
    float x{0.0f};
    float y{0.0f};
    float mass{0.0f};
    float radius{0.0f};
};

struct RosterPlayer {
    SnakeId id{0};
    std::string name;
    bool bot{false};
};

struct RoomInfo {
    std::uint16_t id{0};
    std::string name;
    std::uint8_t players{0};
    std::uint8_t maxPlayers{8};
    std::uint8_t bots{0};
    bool locked{false};
};

struct NetSnake {
    SnakeId id{0};
    float x{0.0f};
    float y{0.0f};
    float angle{0.0f};
    float mass{0.0f};
    std::uint8_t skinIndex{0};
    bool alive{true};
    bool boosting{false};
    bool slingshot{false};
    bool bot{false};
};

struct Snapshot {
    double recvTime{0.0};
    Tick serverTick{0};
    float zoneX{0.0f};
    float zoneY{0.0f};
    float zoneRadius{kWorldInitialRadius};
    float zoneTimer{0.0f};
    std::uint8_t zonePhase{0};
    bool zoneShrinking{false};
    SnakeId yourId{kInvalidSnakeId};
    bool yourAlive{false};
    bool matchOver{false};
    std::uint16_t aliveCount{0};
    std::vector<NetSnake> snakes;
    std::vector<NetOrb> orbs;
    std::vector<NetCore> cores;
};

// Interpolated view of the world at a given render time.
struct SampledView {
    Tick serverTick{0};
    float zoneX{0.0f};
    float zoneY{0.0f};
    float zoneRadius{kWorldInitialRadius};
    float zoneTimer{0.0f};
    std::uint8_t zonePhase{0};
    bool zoneShrinking{false};
    SnakeId yourId{kInvalidSnakeId};
    bool yourAlive{false};
    bool matchOver{false};
    std::uint16_t aliveCount{0};
    std::vector<NetSnake> snakes;
    std::vector<NetOrb> orbs;
    std::vector<NetCore> cores;
};

// Non-blocking UDP game client: join handshake, input streaming, snapshot decoding + interpolation.
class Client {
public:
    // Quick join: connects and drops straight into the server's Main Room.
    bool connect(const std::string& host, std::uint16_t port, const std::string& playerName,
                 std::uint8_t skinIndex);
    // Room browser: connects and waits in the lobby (no snake spawned yet).
    bool connectLobby(const std::string& host, std::uint16_t port, const std::string& playerName,
                      std::uint8_t skinIndex);
    void disconnect() noexcept;
    bool connected() const noexcept { return socket_.isOpen(); }
    bool welcomed() const noexcept { return welcomed_; }
    SnakeId yourId() const noexcept { return yourId_; }
    std::uint8_t mapId() const noexcept { return mapId_; } // map of the match we are in

    // --- Lobby / rooms ---
    void requestRoomList();
    void createRoom(const std::string& roomName, const std::string& passcode, std::uint8_t maxPlayers,
                    std::uint8_t bots, std::uint8_t mapId = 0);
    void joinRoom(std::uint16_t roomId, const std::string& passcode);
    void leaveRoom();
    void startRoom();                 // host only: begin the match
    void kickPlayer(SnakeId target);  // host only (pre-start)
    bool inRoom() const noexcept { return welcomed_ && currentRoom_ != 0; }
    std::uint16_t currentRoom() const noexcept { return currentRoom_; }
    std::uint8_t lastJoinError() const noexcept { return lastJoinError_; }
    const std::vector<RoomInfo>& rooms() const noexcept { return rooms_; }
    SnakeId roomOwnerId() const noexcept { return roomOwnerId_; }
    bool roomStarted() const noexcept { return roomStarted_; }
    const std::vector<RosterPlayer>& roster() const noexcept { return roster_; }

    // Sends a ClientJoin. Call repeatedly until welcomed() turns true (rate-limited internally).
    void sendJoin();
    void sendInput(float angleRadians, bool boost);
    void poll();

    // --- Latency -----------------------------------------------------------------------
    // poll() fires a ClientPing every kPingIntervalSeconds once we are welcomed, so the
    // round-trip time is measured continuously without the caller having to drive it.
    // Both getters return 0 until the first pong lands.
    double rttMs() const noexcept { return rttMs_; }

    // How far behind "now" the interpolated view sits. Two snapshot intervals plus the
    // measured jitter keeps one packet of slack, so a single late or dropped snapshot makes
    // the view coast instead of freezing. Measured, not hard-coded: a 20 Hz server and a
    // 60 Hz server get different delays. Clamped to a sane band.
    double interpolationDelay() const noexcept;

    // How far the local snake is marched forward so it looks like it answers instantly:
    // the interpolation delay plus the one-way latency the newest snapshot is already behind.
    double predictionHorizon() const noexcept;

    // True when the server has gone quiet for longer than `timeoutSeconds` (after having answered).
    bool timedOut(double timeoutSeconds = 5.0) const noexcept;

    // True when the join handshake got no answer within `timeoutSeconds`.
    bool joinTimedOut(double timeoutSeconds = 3.0) const noexcept;
    double lastPacketTime() const noexcept { return lastPacketTime_; }
    std::size_t snapshotCount() const noexcept { return snapshots_.size(); }

    // Interpolates between the two snapshots bracketing (now - delay) and writes the result.
    // Falls back to the newest snapshot when the history is too short (e.g. right after joining).
    void sample(double delaySeconds, SampledView& out) const;

    std::string nameOf(SnakeId id) const;

private:
    void handleDatagram(const std::byte* data, std::size_t size, double now);

    void sendLobbyHello();

    UdpSocket socket_{};
    Endpoint server_{};
    std::string playerName_{"Viper"};
    std::uint8_t skinIndex_{0};
    bool welcomed_{false};
    bool lobbyMode_{false};
    SnakeId yourId_{kInvalidSnakeId};
    std::uint16_t currentRoom_{0};
    std::uint8_t lastJoinError_{0};
    std::uint16_t snapshotHz_{20};
    std::uint8_t mapId_{0};
    double lastLobbyRequest_{-1.0};
    double roomsUpdated_{0.0};
    std::vector<RoomInfo> rooms_{};
    SnakeId roomOwnerId_{kInvalidSnakeId};
    bool roomStarted_{false};
    double lastJoinSent_{-1.0};
    double lastPacketTime_{0.0};
    std::uint32_t inputSequence_{0};
    std::size_t droppedPackets_{0};

    // --- latency tracking ---
    struct PingSample {
        std::uint32_t nonce{0};
        double sentAt{0.0};
    };
    std::deque<PingSample> pingOut_{};
    std::uint32_t pingNonce_{0};
    double lastPingSent_{-1.0};
    double rttMs_{0.0};
    double jitterMs_{0.0};
    double lastRttMs_{-1.0};
    double snapshotInterval_{0.05}; // EMA of the gap between arriving snapshots
    double lastSnapshotRecv_{0.0};

    void resetLatencyState() noexcept;
    void sendPing();
    void notePong(std::uint32_t nonce, double now);
    std::deque<Snapshot> snapshots_{};
    std::vector<RosterPlayer> roster_{};
};

} // namespace coil::net
