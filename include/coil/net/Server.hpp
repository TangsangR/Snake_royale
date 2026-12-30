// made by Tangsang rai
#pragma once

#include "coil/net/Protocol.hpp"
#include "coil/net/UdpSocket.hpp"
#include "coil/sim/World.hpp"
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace coil::net {

struct ServerConfig {
    std::uint16_t port{kDefaultPort};
    std::size_t botCount{19};
    MapId mapId{MapId::SunlitMeadow};
    std::uint32_t seed{1337u};
    float snapshotHz{20.0f};
    float clientTimeoutSeconds{10.0f};
    float viewRadius{1500.0f}; // Area-of-interest radius around each client's head
    std::size_t maxClients{32}; // per-room human cap
    std::size_t maxRooms{16};
};

// Authoritative 60 Hz game server with a simple lobby:
//  - room 1 is the always-open "Main Room" (quick join, bots from --bots)
//  - players can list rooms, create their own (optional passcode, player cap, bots) and join by id
class Server {
public:
    Server() = default;
    ~Server();

    bool start(const ServerConfig& config);
    void stop() noexcept;
    bool running() const noexcept { return running_; }
    std::uint16_t port() const noexcept { return socket_.localPort(); }

    // Public so tools and tests can drive the server deterministically.
    void pollNetwork();
    void tick(float dt);

    void run(); // blocking 60 Hz loop until stop() or requestStop()
    static void requestStop() noexcept;

    std::size_t clientCount() const noexcept { return clients_.size(); }
    const World& world() const noexcept; // the main room (logging / tests)
    const ServerConfig& config() const noexcept { return config_; }

private:
    static constexpr std::uint16_t kLobby = 0; // client is browsing rooms

    struct Client {
        Endpoint endpoint{};
        SnakeId snakeId{kInvalidSnakeId};
        std::uint16_t roomId{kLobby};
        std::string name{"Snake"};
        std::uint8_t skinIndex{0};
        double lastHeard{0.0};
        double lastRosterSent{0.0};
    };

    struct Room {
        std::uint16_t id{0};
        std::string name;
        std::string passcode; // empty = public
        std::size_t maxPlayers{8};
        std::size_t botCount{0};
        MapId mapId{MapId::SunlitMeadow};
        World world{1337u};
        double lastSnapshot{0.0};
        bool started{true};                      // false = waiting room (host must press start)
        SnakeId ownerId{kInvalidSnakeId};        // the player allowed to start / kick
    };

    static double nowSeconds() noexcept;
    Client* findClient(const Endpoint& ep) noexcept;
    Client& ensureClient(const Endpoint& ep);
    Room* findRoom(std::uint16_t id) noexcept;
    Room& mainRoom() noexcept { return *rooms_.front(); }
    std::size_t playersIn(std::uint16_t roomId) const noexcept;

    void handlePacket(const Endpoint& from, const std::byte* data, std::size_t size);
    void handleJoin(const Endpoint& from, const JoinPacket& join);      // quick join main room
    void handleLobby(const Endpoint& from, const LobbyPacket& lobby);
    void handleCreateRoom(const Endpoint& from, const CreateRoomPacket& pkt);
    void handleJoinRoom(const Endpoint& from, const JoinRoomPacket& pkt);
    void handleLeaveRoom(const Endpoint& from);
    void handleStartRoom(const Endpoint& from);
    void handleKick(const Endpoint& from, const KickPacket& pkt);
    void handleInput(const Endpoint& from, const InputPacket& input);
    void handlePing(const Endpoint& from, const PingPacket& ping);

    void admit(Client& client, Room& room);
    void sendWelcome(const Client& client, const Room& room);
    void sendRoster(const Room& room, const Client& client, double now);
    void sendSnapshot(const Room& room, const Client& client);
    void sendRoomList(const Endpoint& to);
    void broadcastRoomState(const Room& room);
    void reassignOwner(Room& room);
    void sendJoinResult(const Endpoint& to, std::uint16_t roomId, JoinResultCode code, SnakeId id);
    void broadcastRoster(Room& room, double now);
    void pruneClients(double now);
    void reapEmptyRooms();

    ServerConfig config_{};
    UdpSocket socket_{};
    std::vector<Client> clients_{};
    std::vector<std::unique_ptr<Room>> rooms_{};
    std::vector<std::byte> outBuf_{};
    // Reused across every sendSnapshot() call: allocating it per client per snapshot (32
    // clients x 20 Hz) was the one heap allocation left in the tick loop.
    struct OrbCandidate {
        float dist2;
        std::size_t index;
    };
    std::vector<OrbCandidate> orbCandidates_{};
    std::mt19937 rng_{1337u};
    std::uint16_t nextRoomId_{2};
    bool running_{false};
};

} // namespace coil::net
