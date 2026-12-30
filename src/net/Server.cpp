// made by Tangsang rai
#include "coil/net/Server.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <string>
#include <thread>
#include <utility>

namespace coil::net {

namespace {

std::atomic<bool> g_stopRequested{false};

double steadySeconds() noexcept {
    using Clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
}

// Reads a fixed 16-byte, always-NUL-terminated text field.
std::string fieldToString(const char (&field)[16]) {
    std::size_t len = 0;
    while (len < sizeof(field) && field[len] != '\0') ++len;
    return std::string(field, len);
}

} // namespace

Server::~Server() { stop(); }

void Server::requestStop() noexcept { g_stopRequested.store(true, std::memory_order_relaxed); }

bool Server::start(const ServerConfig& config) {
    config_ = config;
    g_stopRequested.store(false, std::memory_order_relaxed);
    rng_.seed(config.seed ^ 0x9E3779B9u);

    rooms_.clear();
    clients_.clear();
    nextRoomId_ = 2;

    if (!socket_.open(config.port)) {
        socket_.close();
        running_ = false;
        return false;
    }

    // Room 1 is the always-open quick-join room (populated with bots from the config).
    auto main = std::make_unique<Room>();
    main->id = 1;
    main->name = "Main Room";
    main->maxPlayers = config.maxClients;
    main->botCount = config.botCount;
    main->mapId = config.mapId;
    main->world = World(config.seed);
    main->world.startMatch(config.botCount, config.mapId);
    rooms_.push_back(std::move(main));

    outBuf_.reserve(kMtuBytes);
    running_ = true;
    return true;
}

void Server::stop() noexcept {
    if (!running_ && !socket_.isOpen()) return;
    running_ = false;
    socket_.close();
    clients_.clear();
    rooms_.clear();
}

const World& Server::world() const noexcept { return rooms_.front()->world; }

double Server::nowSeconds() noexcept { return steadySeconds(); }

Server::Client* Server::findClient(const Endpoint& ep) noexcept {
    for (auto& c : clients_) {
        if (c.endpoint == ep) return &c;
    }
    return nullptr;
}

Server::Client& Server::ensureClient(const Endpoint& ep) {
    if (Client* existing = findClient(ep)) return *existing;
    Client fresh{};
    fresh.endpoint = ep;
    fresh.lastHeard = nowSeconds();
    clients_.push_back(fresh);
    return clients_.back();
}

Server::Room* Server::findRoom(std::uint16_t id) noexcept {
    for (auto& rp : rooms_) {
        if (rp->id == id) return rp.get();
    }
    return nullptr;
}

std::size_t Server::playersIn(std::uint16_t roomId) const noexcept {
    std::size_t count = 0;
    for (const auto& c : clients_) {
        if (c.roomId == roomId) ++count;
    }
    return count;
}

void Server::pollNetwork() {
    if (!running_) return;

    std::byte buffer[kMtuBytes + 64];
    Endpoint from{};
    for (int guard = 0; guard < 4096; ++guard) {
        const int got = socket_.recvFrom(buffer, sizeof(buffer), from);
        if (got <= 0) break;
        handlePacket(from, buffer, static_cast<std::size_t>(got));
    }

    const double now = nowSeconds();
    pruneClients(now);
    reapEmptyRooms();
}

void Server::handlePacket(const Endpoint& from, const std::byte* data, std::size_t size) {
    if (size == 0) return;
    const auto type = static_cast<PacketType>(static_cast<std::uint8_t>(data[0]));
    std::size_t offset = 0;

    switch (type) {
        case PacketType::ClientJoin: {
            JoinPacket join{};
            if (!readPod(data, size, offset, join)) return;
            handleJoin(from, join);
            break;
        }
        case PacketType::ClientLobby: {
            LobbyPacket lobby{};
            if (!readPod(data, size, offset, lobby)) return;
            handleLobby(from, lobby);
            break;
        }
        case PacketType::ClientCreateRoom: {
            CreateRoomPacket pkt{};
            if (!readPod(data, size, offset, pkt)) return;
            handleCreateRoom(from, pkt);
            break;
        }
        case PacketType::ClientJoinRoom: {
            JoinRoomPacket pkt{};
            if (!readPod(data, size, offset, pkt)) return;
            handleJoinRoom(from, pkt);
            break;
        }
        case PacketType::ClientLeaveRoom: {
            handleLeaveRoom(from);
            break;
        }
        case PacketType::ClientStartRoom: {
            handleStartRoom(from);
            break;
        }
        case PacketType::ClientKick: {
            KickPacket pkt{};
            if (!readPod(data, size, offset, pkt)) return;
            handleKick(from, pkt);
            break;
        }
        case PacketType::ClientInput: {
            InputPacket input{};
            if (!readPod(data, size, offset, input)) return;
            handleInput(from, input);
            break;
        }
        case PacketType::ClientPing: {
            PingPacket ping{};
            if (!readPod(data, size, offset, ping)) return;
            handlePing(from, ping);
            break;
        }
        default:
            break;
    }
}

void Server::handleJoin(const Endpoint& from, const JoinPacket& join) {
    Client& client = ensureClient(from);
    client.name = fieldToString(join.name);
    if (client.name.empty()) client.name = "Snake";
    client.skinIndex = join.skinIndex;
    client.lastHeard = nowSeconds();

    if (client.roomId != kLobby) { // duplicate join: re-acknowledge
        if (Room* room = findRoom(client.roomId)) sendWelcome(client, *room);
        return;
    }

    Room& room = mainRoom();
    if (playersIn(room.id) >= room.maxPlayers) {
        sendJoinResult(from, room.id, JoinResultCode::Full, kInvalidSnakeId);
        return;
    }
    admit(client, room);
}

void Server::handleLobby(const Endpoint& from, const LobbyPacket& lobby) {
    Client& client = ensureClient(from);
    const std::string name = fieldToString(lobby.name);
    if (!name.empty()) client.name = name;
    client.skinIndex = lobby.skinIndex;
    client.lastHeard = nowSeconds();

    // Browsing the lobby takes you out of whatever room you were in.
    if (client.roomId != kLobby) {
        if (Room* old = findRoom(client.roomId)) {
            if (Snake* s = old->world.findSnake(client.snakeId)) s->alive = false;
        }
        client.roomId = kLobby;
        client.snakeId = kInvalidSnakeId;
    }
    sendRoomList(from);
}

void Server::handleCreateRoom(const Endpoint& from, const CreateRoomPacket& pkt) {
    Client& client = ensureClient(from);
    client.lastHeard = nowSeconds();

    if (rooms_.size() >= config_.maxRooms) {
        sendJoinResult(from, 0, JoinResultCode::Full, kInvalidSnakeId);
        return;
    }

    auto room = std::make_unique<Room>();
    room->id = nextRoomId_++;
    room->name = fieldToString(pkt.name);
    if (room->name.empty()) room->name = "Room " + std::to_string(room->id);
    room->passcode = fieldToString(pkt.passcode);
    room->maxPlayers = static_cast<std::size_t>(std::clamp<int>(pkt.maxPlayers, 2, 32));
    room->botCount = static_cast<std::size_t>(std::clamp<int>(pkt.bots, 0, 24));
    room->mapId = static_cast<MapId>(pkt.mapId % 5);
    room->world = World(config_.seed ^ (static_cast<std::uint32_t>(room->id) * 0x9E3779B9u));
    room->world.startMatch(room->botCount, room->mapId);
    room->started = false; // waiting room: the host presses START

    rooms_.push_back(std::move(room));
    admit(client, *rooms_.back());
    reassignOwner(*rooms_.back());
}

void Server::handleJoinRoom(const Endpoint& from, const JoinRoomPacket& pkt) {
    Client& client = ensureClient(from);
    client.lastHeard = nowSeconds();

    Room* room = findRoom(pkt.roomId);
    if (room == nullptr) {
        sendJoinResult(from, pkt.roomId, JoinResultCode::NotFound, kInvalidSnakeId);
        return;
    }

    const std::string supplied = fieldToString(pkt.passcode);
    if (!room->passcode.empty() && room->passcode != supplied) {
        sendJoinResult(from, pkt.roomId, JoinResultCode::BadPassword, kInvalidSnakeId);
        return;
    }

    if (playersIn(room->id) >= room->maxPlayers) {
        sendJoinResult(from, pkt.roomId, JoinResultCode::Full, kInvalidSnakeId);
        return;
    }

    // Switching rooms retires the old snake.
    if (client.roomId != kLobby && client.roomId != room->id) {
        if (Room* old = findRoom(client.roomId)) {
            if (Snake* s = old->world.findSnake(client.snakeId)) s->alive = false;
        }
    }
    admit(client, *room);
}

void Server::handleLeaveRoom(const Endpoint& from) {
    Client* client = findClient(from);
    if (client == nullptr) return;
    client->lastHeard = nowSeconds();
    if (client->roomId != kLobby) {
        if (Room* old = findRoom(client->roomId)) {
            if (Snake* s = old->world.findSnake(client->snakeId)) s->alive = false;
        }
    }
    const std::uint16_t leftRoom = client->roomId;
    client->roomId = kLobby;
    client->snakeId = kInvalidSnakeId;
    if (leftRoom != kLobby) {
        if (Room* room = findRoom(leftRoom)) reassignOwner(*room);
    }
    sendRoomList(from);
}

void Server::handleStartRoom(const Endpoint& from) {
    Client* client = findClient(from);
    if (client == nullptr || client->roomId == kLobby) return;
    Room* room = findRoom(client->roomId);
    if (room == nullptr || room->started) return;

    if (room->ownerId != client->snakeId) return; // only the host may start
    room->started = true;
    broadcastRoomState(*room);
    broadcastRoster(*room, nowSeconds());
}

void Server::handleKick(const Endpoint& from, const KickPacket& pkt) {
    Client* host = findClient(from);
    if (host == nullptr || host->roomId == kLobby) return;
    Room* room = findRoom(host->roomId);
    if (room == nullptr || room->started) return;
    if (room->ownerId != host->snakeId) return; // only the host may kick
    if (pkt.target == host->snakeId) return;    // cannot kick yourself

    for (auto& c : clients_) {
        if (c.roomId != room->id || c.snakeId != pkt.target) continue;
        if (Snake* s = room->world.findSnake(c.snakeId)) s->alive = false;
        c.roomId = kLobby;
        c.snakeId = kInvalidSnakeId;
        // Tell the kicked client it is no longer in the room.
        sendJoinResult(c.endpoint, 0, JoinResultCode::NotFound, kInvalidSnakeId);
        sendRoomList(c.endpoint);
        break;
    }
    broadcastRoster(*room, nowSeconds());
    broadcastRoomState(*room);
}

void Server::broadcastRoomState(const Room& room) {
    RoomStatePacket state{};
    state.roomId = room.id;
    state.ownerId = room.ownerId;
    state.flags = room.started ? 0x01u : 0x00u;

    outBuf_.clear();
    appendPod(outBuf_, state);
    for (const auto& c : clients_) {
        if (c.roomId == room.id) socket_.sendTo(outBuf_.data(), outBuf_.size(), c.endpoint);
    }
}

void Server::reassignOwner(Room& room) {
    if (room.id == 1) return; // the Main Room has no owner
    if (room.ownerId != kInvalidSnakeId) {
        for (const auto& c : clients_) {
            if (c.roomId == room.id && c.snakeId == room.ownerId) return; // owner still here
        }
    }
    room.ownerId = kInvalidSnakeId;
    for (const auto& c : clients_) {
        if (c.roomId == room.id) {
            room.ownerId = c.snakeId;
            break;
        }
    }
    broadcastRoomState(room);
}

void Server::handleInput(const Endpoint& from, const InputPacket& input) {
    Client* client = findClient(from);
    if (client == nullptr || client->roomId == kLobby) return;

    client->lastHeard = nowSeconds();
    Room* room = findRoom(client->roomId);
    if (room == nullptr) return;

    const float angle = dequantizeAngle(input.quantizedAngle);
    const bool boosting = (input.flags & 0x01u) != 0;
    room->world.setPlayerInput(client->snakeId, angle, boosting);
}

// Echoed straight back, before anything else in the tick can queue behind it: the client
// uses the round trip to size its interpolation buffer and its prediction horizon.
void Server::handlePing(const Endpoint& from, const PingPacket& ping) {
    Client* client = findClient(from);
    if (client != nullptr) client->lastHeard = nowSeconds();

    PongPacket pong{};
    pong.nonce = ping.nonce;
    outBuf_.clear();
    appendPod(outBuf_, pong);
    socket_.sendTo(outBuf_.data(), outBuf_.size(), from);
}

void Server::admit(Client& client, Room& room) {
    std::uniform_real_distribution<float> angDist(0.0f, 2.0f * 3.14159265358979323846f);
    std::uniform_real_distribution<float> radDist(0.10f, 0.55f);
    const auto& zone = room.world.zone();
    const float ang = angDist(rng_);
    const float dist = radDist(rng_) * zone.radius;
    const Vec2 pos{zone.center.x + std::cos(ang) * dist, zone.center.y + std::sin(ang) * dist};

    const SnakeId id = room.world.spawnHumanPlayer(client.name, client.skinIndex, pos, ang + 3.14159265f);
    client.snakeId = id;
    client.roomId = room.id;

    const double now = nowSeconds();
    client.lastHeard = now;

    sendJoinResult(client.endpoint, room.id, JoinResultCode::Ok, id);
    sendWelcome(client, room);
    broadcastRoster(room, now);
    broadcastRoomState(room);
}

void Server::sendWelcome(const Client& client, const Room& room) {
    WelcomePacket welcome{};
    welcome.yourId = client.snakeId;
    welcome.mapId = static_cast<std::uint8_t>(room.mapId);
    welcome.tickRate = 60;
    welcome.snapshotHz = static_cast<std::uint16_t>(std::max(1.0f, config_.snapshotHz));

    outBuf_.clear();
    appendPod(outBuf_, welcome);
    socket_.sendTo(outBuf_.data(), outBuf_.size(), client.endpoint);
}

void Server::sendJoinResult(const Endpoint& to, std::uint16_t roomId, JoinResultCode code, SnakeId id) {
    JoinResultPacket result{};
    result.roomId = roomId;
    result.result = static_cast<std::uint8_t>(code);
    result.yourId = id;

    outBuf_.clear();
    appendPod(outBuf_, result);
    socket_.sendTo(outBuf_.data(), outBuf_.size(), to);
}

void Server::sendRoomList(const Endpoint& to) {
    outBuf_.clear();
    RoomListPacket header{};
    appendPod(outBuf_, header);

    std::uint16_t written = 0;
    const std::size_t maxEntries = (kMtuBytes - sizeof(RoomListPacket)) / sizeof(RoomEntry);
    for (const auto& rp : rooms_) {
        if (written >= maxEntries) break;
        RoomEntry entry{};
        entry.roomId = rp->id;
        copyName(entry.name, rp->name);
        const std::size_t count = playersIn(rp->id);
        entry.players = static_cast<std::uint8_t>(std::min<std::size_t>(255, count));
        entry.maxPlayers = static_cast<std::uint8_t>(std::min<std::size_t>(255, rp->maxPlayers));
        entry.bots = static_cast<std::uint8_t>(std::min<std::size_t>(255, rp->botCount));
        entry.flags = rp->passcode.empty() ? 0x00u : 0x01u;
        appendPod(outBuf_, entry);
        ++written;
    }
    header.count = written;
    std::memcpy(outBuf_.data(), &header, sizeof(header));
    socket_.sendTo(outBuf_.data(), outBuf_.size(), to);
}

void Server::sendRoster(const Room& room, const Client& client, double now) {
    const auto& snakes = room.world.snakes();

    outBuf_.clear();
    RosterPacket header{};
    appendPod(outBuf_, header);

    std::uint16_t written = 0;
    constexpr std::uint16_t kMaxEntries =
        static_cast<std::uint16_t>((kMtuBytes - sizeof(RosterPacket)) / sizeof(RosterEntry));
    for (const auto& s : snakes) {
        if (written >= kMaxEntries) break;
        RosterEntry entry{};
        entry.id = s.id;
        copyName(entry.name, s.name);
        entry.skinIndex = s.skinIndex;
        entry.flags = static_cast<std::uint8_t>((s.isBot ? 0x01u : 0x00u) | (s.alive ? 0x02u : 0x00u));
        appendPod(outBuf_, entry);
        ++written;
    }
    header.count = written;
    std::memcpy(outBuf_.data(), &header, sizeof(header));

    if (socket_.sendTo(outBuf_.data(), outBuf_.size(), client.endpoint)) {
        for (auto& c : clients_) {
            if (c.endpoint == client.endpoint) {
                c.lastRosterSent = now;
                break;
            }
        }
    }
}

void Server::broadcastRoster(Room& room, double now) {
    for (const auto& c : clients_) {
        if (c.roomId == room.id) sendRoster(room, c, now);
    }
}

void Server::sendSnapshot(const Room& room, const Client& client) {
    const auto& snakes = room.world.snakes();
    const auto& orbs = room.world.orbs();
    const auto& cores = room.world.coreDrops();

    const Snake* me = room.world.findSnake(client.snakeId);
    const Vec2 focus = me ? me->head : Vec2{0.0f, 0.0f};
    const float aoI2 = config_.viewRadius * config_.viewRadius;

    outBuf_.clear();
    SnapshotHeader header{};
    appendPod(outBuf_, header); // placeholder, patched once counts are known

    std::uint16_t snakeCount = 0;
    std::uint16_t orbCount = 0;
    std::uint16_t coreCount = 0;
    const std::size_t aliveTotal = room.world.aliveCount();

    // --- Snakes (always include the client's own snake, even if it just died) ---
    for (const auto& s : snakes) {
        const bool self = s.id == client.snakeId;
        if (!s.alive && !self) continue;
        if (!self) {
            const float dx = s.head.x - focus.x;
            const float dy = s.head.y - focus.y;
            if (dx * dx + dy * dy > aoI2) continue;
        }
        if (outBuf_.size() + sizeof(SnakeNetState) > kMtuBytes) break;

        SnakeNetState state{};
        state.id = s.id;
        state.x = s.head.x;
        state.y = s.head.y;
        state.quantizedAngle = quantizeAngle(s.angle);
        state.mass = static_cast<std::uint16_t>(std::min(65535.0f, std::max(0.0f, s.mass)));
        state.flags = static_cast<std::uint8_t>((s.alive ? 0x01u : 0x00u) | (s.boosting ? 0x02u : 0x00u) |
                                               (s.slingshotTimer > 0.0f ? 0x04u : 0x00u) | (s.isBot ? 0x08u : 0x00u));
        state.skinIndex = s.skinIndex;
        appendPod(outBuf_, state);
        ++snakeCount;
    }

    // --- Orbs: nearest first so truncation drops far-away orbs ---
    {
        std::vector<OrbCandidate>& candidates = orbCandidates_;
        candidates.clear();
        if (candidates.capacity() < orbs.size()) candidates.reserve(orbs.size());
        for (std::size_t i = 0; i < orbs.size(); ++i) {
            const float dx = orbs[i].pos.x - focus.x;
            const float dy = orbs[i].pos.y - focus.y;
            const float d2 = dx * dx + dy * dy;
            if (d2 <= aoI2) candidates.push_back(OrbCandidate{d2, i});
        }

        const std::size_t budget =
            (kMtuBytes > outBuf_.size()) ? (kMtuBytes - outBuf_.size()) / sizeof(OrbNetState) : 0;
        const std::size_t limit = std::min(candidates.size(), budget);
        // Only the ones that will actually be sent are worth ordering.
        if (limit < candidates.size()) {
            std::partial_sort(candidates.begin(), candidates.begin() + static_cast<std::ptrdiff_t>(limit),
                              candidates.end(),
                              [](const OrbCandidate& a, const OrbCandidate& b) { return a.dist2 < b.dist2; });
        } else {
            std::sort(candidates.begin(), candidates.end(),
                      [](const OrbCandidate& a, const OrbCandidate& b) { return a.dist2 < b.dist2; });
        }
        for (std::size_t i = 0; i < limit; ++i) {
            const Orb& o = orbs[candidates[i].index];
            OrbNetState wire{};
            wire.x = quantizeCoord(o.pos.x);
            wire.y = quantizeCoord(o.pos.y);
            wire.mass = quantizeQuarter(o.mass);
            wire.radius = quantizeByte(o.radius);
            wire.colorIndex = o.colorIndex;
            wire.flags = o.isDeathOrb ? 0x01u : 0x00u;
            appendPod(outBuf_, wire);
            ++orbCount;
        }
    }

    // --- Golden core drops ---
    for (const auto& c : cores) {
        const float dx = c.pos.x - focus.x;
        const float dy = c.pos.y - focus.y;
        if (dx * dx + dy * dy > aoI2) continue;
        if (outBuf_.size() + sizeof(OrbNetState) > kMtuBytes) break;

        OrbNetState wire{};
        wire.x = quantizeCoord(c.pos.x);
        wire.y = quantizeCoord(c.pos.y);
        wire.mass = quantizeQuarter(c.mass);
        wire.radius = quantizeByte(c.radius);
        wire.colorIndex = 0;
        wire.flags = 0x02u;
        appendPod(outBuf_, wire);
        ++coreCount;
    }

    const auto& zone = room.world.zone();
    header.serverTick = room.world.tickCount();
    header.zoneX = zone.center.x;
    header.zoneY = zone.center.y;
    header.zoneRadius = zone.radius;
    header.zoneTimer = zone.timer;
    header.zonePhase = static_cast<std::uint8_t>(zone.phase);
    header.zoneShrinking = zone.isShrinking ? 1u : 0u;
    header.yourId = client.snakeId;
    header.yourFlags = static_cast<std::uint8_t>(((me && me->alive) ? 0x01u : 0x00u) | (aliveTotal <= 1 ? 0x02u : 0x00u));
    header.snakeCount = snakeCount;
    header.orbCount = orbCount;
    header.coreCount = coreCount;
    header.aliveCount = static_cast<std::uint16_t>(std::min<std::size_t>(65535, aliveTotal));
    std::memcpy(outBuf_.data(), &header, sizeof(header));

    socket_.sendTo(outBuf_.data(), outBuf_.size(), client.endpoint);
}

void Server::pruneClients(double now) {
    for (std::size_t i = clients_.size(); i-- > 0;) {
        if (now - clients_[i].lastHeard <= config_.clientTimeoutSeconds) continue;

        if (clients_[i].roomId != kLobby) {
            if (Room* room = findRoom(clients_[i].roomId)) {
                if (Snake* s = room->world.findSnake(clients_[i].snakeId)) s->alive = false;
                reassignOwner(*room);
            }
        }
        clients_.erase(clients_.begin() + static_cast<std::ptrdiff_t>(i));
    }
}

void Server::reapEmptyRooms() {
    for (std::size_t i = rooms_.size(); i-- > 1;) { // never drop room 1 (Main Room)
        if (playersIn(rooms_[i]->id) == 0) rooms_.erase(rooms_.begin() + static_cast<std::ptrdiff_t>(i));
    }
}

void Server::tick(float dt) {
    if (!running_) return;

    const double now = nowSeconds();
    const double interval = 1.0 / std::max(1.0f, config_.snapshotHz);

    for (auto& rp : rooms_) {
        Room& room = *rp;
        if (!room.started) {
            // Waiting room: no simulation, just keep the player list fresh.
            for (const auto& client : clients_) {
                if (client.roomId == room.id && now - client.lastRosterSent >= 1.0) sendRoster(room, client, now);
            }
            continue;
        }

        room.world.step(dt);

        if (now - room.lastSnapshot < interval) continue;
        room.lastSnapshot = now;

        for (const auto& client : clients_) {
            if (client.roomId != room.id) continue;
            if (now - client.lastRosterSent >= 1.0) sendRoster(room, client, now);
            sendSnapshot(room, client);
        }
    }
}

void Server::run() {
    using Clock = std::chrono::steady_clock;
    constexpr auto kTickDuration = std::chrono::microseconds(16667); // 60 Hz

    auto nextTick = Clock::now();
    while (running_ && !g_stopRequested.load(std::memory_order_relaxed)) {
        pollNetwork();
        tick(kFixedDt);

        nextTick += kTickDuration;
        const auto now = Clock::now();
        if (nextTick < now) nextTick = now;
        std::this_thread::sleep_until(nextTick);
    }
}

} // namespace coil::net
