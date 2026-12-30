// made by Tangsang rai
#include "coil/net/Client.hpp"

#include "coil/core/Math.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <vector>

namespace coil::net {

namespace {

double steadyNow() {
    using Clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
}

constexpr std::size_t kMaxSnapshotsKept = 40;

// A ping every 250 ms is plenty to track RTT and still costs ~10 bytes/s each way.
constexpr double kPingIntervalSeconds = 0.25;
// Pings are dropped from the outbox after this long, so a lost pong never leaks memory
// or gets mistakenly paired with a later reply (nonces make that impossible anyway).
constexpr double kPingTimeoutSeconds = 3.0;

// One-way smoothing factor for the RTT EMA. 0.25 tracks a real route change in ~4 samples
// (~1 s) without chasing every single-packet spike.
constexpr double kRttSmoothing = 0.25;

void copyFieldToName(const char (&field)[16], std::string& out) {
    std::size_t len = 0;
    while (len < sizeof(field) && field[len] != '\0') ++len;
    out.assign(field, len);
}

float lerpAngle(float a, float b, float t) noexcept {
    constexpr float kPi = 3.14159265358979323846f;
    float delta = b - a;
    while (delta > kPi) delta -= 2.0f * kPi;
    while (delta < -kPi) delta += 2.0f * kPi;
    return a + delta * t;
}

} // namespace

bool Client::connect(const std::string& host, std::uint16_t port, const std::string& playerName,
                     std::uint8_t skinIndex) {
    disconnect();
    if (!socket_.open(0)) return false;

    server_ = UdpSocket::makeEndpoint(host, port);
    if (!server_.valid()) {
        socket_.close();
        return false;
    }

    playerName_ = playerName.empty() ? "Viper" : playerName;
    skinIndex_ = skinIndex;
    welcomed_ = false;
    lobbyMode_ = false;
    yourId_ = kInvalidSnakeId;
    currentRoom_ = 0;
    lastJoinError_ = 0;
    inputSequence_ = 0;
    droppedPackets_ = 0;
    lastJoinSent_ = -1.0;
    lastPacketTime_ = 0.0;
    lastLobbyRequest_ = -1.0;
    resetLatencyState();
    sendJoin();
    return true;
}

bool Client::connectLobby(const std::string& host, std::uint16_t port, const std::string& playerName,
                          std::uint8_t skinIndex) {
    disconnect();
    if (!socket_.open(0)) return false;

    server_ = UdpSocket::makeEndpoint(host, port);
    if (!server_.valid()) {
        socket_.close();
        return false;
    }

    playerName_ = playerName.empty() ? "Viper" : playerName;
    skinIndex_ = skinIndex;
    welcomed_ = false;
    lobbyMode_ = true;
    yourId_ = kInvalidSnakeId;
    currentRoom_ = 0;
    lastJoinError_ = 0;
    droppedPackets_ = 0;
    lastJoinSent_ = -1.0;
    lastPacketTime_ = 0.0;
    lastLobbyRequest_ = -1.0;
    resetLatencyState();
    sendLobbyHello();
    return true;
}

void Client::sendLobbyHello() {
    if (!socket_.isOpen() || !server_.valid()) return;
    LobbyPacket hello{};
    copyName(hello.name, playerName_);
    hello.skinIndex = skinIndex_;
    std::vector<std::byte> buf;
    appendPod(buf, hello);
    socket_.sendTo(buf.data(), buf.size(), server_);
}

void Client::requestRoomList() {
    if (!socket_.isOpen() || !server_.valid()) return;
    const double now = steadyNow();
    if (lastLobbyRequest_ > 0.0 && now - lastLobbyRequest_ < 0.25) return;
    lastLobbyRequest_ = now;
    sendLobbyHello();
}

void Client::createRoom(const std::string& roomName, const std::string& passcode, std::uint8_t maxPlayers,
                        std::uint8_t bots, std::uint8_t mapId) {
    if (!socket_.isOpen() || !server_.valid()) return;
    CreateRoomPacket pkt{};
    copyName(pkt.name, roomName);
    copyName(pkt.passcode, passcode);
    pkt.maxPlayers = maxPlayers;
    pkt.bots = bots;
    pkt.mapId = mapId;
    lastJoinError_ = 0;
    std::vector<std::byte> buf;
    appendPod(buf, pkt);
    socket_.sendTo(buf.data(), buf.size(), server_);
}

void Client::joinRoom(std::uint16_t roomId, const std::string& passcode) {
    if (!socket_.isOpen() || !server_.valid()) return;
    JoinRoomPacket pkt{};
    pkt.roomId = roomId;
    copyName(pkt.passcode, passcode);
    lastJoinError_ = 0;
    std::vector<std::byte> buf;
    appendPod(buf, pkt);
    socket_.sendTo(buf.data(), buf.size(), server_);
}

void Client::startRoom() {
    if (!socket_.isOpen() || !server_.valid()) return;
    StartRoomPacket pkt{};
    std::vector<std::byte> buf;
    appendPod(buf, pkt);
    socket_.sendTo(buf.data(), buf.size(), server_);
}

void Client::kickPlayer(SnakeId target) {
    if (!socket_.isOpen() || !server_.valid()) return;
    KickPacket pkt{};
    pkt.target = target;
    std::vector<std::byte> buf;
    appendPod(buf, pkt);
    socket_.sendTo(buf.data(), buf.size(), server_);
}

void Client::leaveRoom() {
    if (!socket_.isOpen() || !server_.valid()) return;
    LeaveRoomPacket pkt{};
    std::vector<std::byte> buf;
    appendPod(buf, pkt);
    socket_.sendTo(buf.data(), buf.size(), server_);
    welcomed_ = false;
    lobbyMode_ = true;
    currentRoom_ = 0;
    snapshots_.clear();
}

void Client::disconnect() noexcept {
    socket_.close();
    welcomed_ = false;
    lobbyMode_ = false;
    yourId_ = kInvalidSnakeId;
    currentRoom_ = 0;
    lastJoinError_ = 0;
    snapshots_.clear();
    roster_.clear();
    rooms_.clear();
    resetLatencyState();
}

void Client::resetLatencyState() noexcept {
    pingOut_.clear();
    pingNonce_ = 0;
    lastPingSent_ = -1.0;
    rttMs_ = 0.0;
    jitterMs_ = 0.0;
    lastRttMs_ = -1.0;
    snapshotInterval_ = 0.05;
    lastSnapshotRecv_ = 0.0;
}

void Client::sendPing() {
    if (!socket_.isOpen() || !server_.valid()) return;
    const double now = steadyNow();
    if (lastPingSent_ > 0.0 && now - lastPingSent_ < kPingIntervalSeconds) return;
    lastPingSent_ = now;

    PingPacket pkt{};
    pkt.nonce = ++pingNonce_;
    pingOut_.push_back({pkt.nonce, now});
    // Never keep more than a second or so of probes in flight.
    while (pingOut_.size() > 16) pingOut_.pop_front();

    std::vector<std::byte> buf;
    appendPod(buf, pkt);
    socket_.sendTo(buf.data(), buf.size(), server_);
}

void Client::notePong(std::uint32_t nonce, double now) {
    for (std::size_t i = 0; i < pingOut_.size(); ++i) {
        if (pingOut_[i].nonce != nonce) continue;
        const double sample = (now - pingOut_[i].sentAt) * 1000.0;
        pingOut_.erase(pingOut_.begin() + static_cast<std::ptrdiff_t>(i));

        if (lastRttMs_ >= 0.0) {
            // RFC 3550-style interarrival jitter: smooth the absolute difference between
            // consecutive samples so a steady connection still reports a small value.
            jitterMs_ += (std::fabs(sample - lastRttMs_) - jitterMs_) * kRttSmoothing;
        }
        lastRttMs_ = sample;
        rttMs_ = (rttMs_ <= 0.0) ? sample : rttMs_ + (sample - rttMs_) * kRttSmoothing;
        return;
    }
}

double Client::interpolationDelay() const noexcept {
    // Two snapshot intervals of buffer plus the observed jitter, so one late packet does not
    // leave the view with nothing to interpolate towards.
    const double base = snapshotInterval_ * 2.0 + jitterMs_ * 0.001;
    return std::clamp(base, 0.075, 0.25);
}

double Client::predictionHorizon() const noexcept {
    // The view lags "now" by the interpolation delay, and the newest snapshot was already
    // one way (rtt/2) old when it arrived. Extrapolating across both lands the local snake
    // on what the server is simulating right now instead of on stale data.
    return interpolationDelay() + (rttMs_ * 0.5) * 0.001;
}

void Client::sendJoin() {
    if (!socket_.isOpen() || !server_.valid()) return;
    const double now = steadyNow();
    if (lastJoinSent_ > 0.0 && now - lastJoinSent_ < 0.25) return;
    lastJoinSent_ = now;

    JoinPacket join{};
    copyName(join.name, playerName_);
    join.skinIndex = skinIndex_;

    std::vector<std::byte> buf;
    appendPod(buf, join);
    socket_.sendTo(buf.data(), buf.size(), server_);
}

void Client::sendInput(float angleRadians, bool boost) {
    if (!socket_.isOpen() || !welcomed_) return;

    InputPacket input{};
    input.sequence = ++inputSequence_;
    input.quantizedAngle = quantizeAngle(angleRadians);
    input.flags = boost ? 0x01u : 0x00u;

    std::vector<std::byte> buf;
    appendPod(buf, input);
    socket_.sendTo(buf.data(), buf.size(), server_);
}

void Client::poll() {
    if (!socket_.isOpen()) return;

    const double now = steadyNow();
    std::byte buffer[kMtuBytes + 64];
    Endpoint from{};
    for (int guard = 0; guard < 1024; ++guard) {
        const int got = socket_.recvFrom(buffer, sizeof(buffer), from);
        if (got <= 0) break;
        if (from != server_) continue; // ignore strangers
        handleDatagram(buffer, static_cast<std::size_t>(got), now);
    }

    if (!welcomed_ && !lobbyMode_) sendJoin(); // quick join: keep knocking until acknowledged
    if (welcomed_) {
        sendPing();
        // Drop probes whose reply never came back instead of holding them forever.
        while (!pingOut_.empty() && now - pingOut_.front().sentAt > kPingTimeoutSeconds) pingOut_.pop_front();
    }
}

bool Client::timedOut(double timeoutSeconds) const noexcept {
    // Only counts once the server has actually answered — the join phase is covered by joinTimedOut().
    if (lastPacketTime_ <= 0.0) return false;
    return steadyNow() - lastPacketTime_ > timeoutSeconds;
}

bool Client::joinTimedOut(double timeoutSeconds) const noexcept {
    if (welcomed_ || lastJoinSent_ <= 0.0) return false;
    return steadyNow() - lastJoinSent_ > timeoutSeconds;
}

void Client::handleDatagram(const std::byte* data, std::size_t size, double now) {
    if (size == 0) return;
    const auto type = static_cast<PacketType>(static_cast<std::uint8_t>(data[0]));
    std::size_t offset = 0;

    if (type == PacketType::ServerWelcome) {
        WelcomePacket welcome{};
        if (!readPod(data, size, offset, welcome)) return;
        welcomed_ = true;
        yourId_ = welcome.yourId;
        snapshotHz_ = welcome.snapshotHz;
        mapId_ = welcome.mapId;
        lastPacketTime_ = now;
        return;
    }

    if (type == PacketType::ServerJoinResult) {
        JoinResultPacket result{};
        if (!readPod(data, size, offset, result)) return;
        if (result.result == static_cast<std::uint8_t>(JoinResultCode::Ok)) {
            welcomed_ = true;
            lobbyMode_ = false;
            yourId_ = result.yourId;
            currentRoom_ = result.roomId;
            lastJoinError_ = 0;
            snapshots_.clear();
            roster_.clear();
        } else {
            lastJoinError_ = result.result;
            welcomed_ = false;
            lobbyMode_ = true; // stay in the browser instead of quick-joining again
            currentRoom_ = 0;
        }
        lastPacketTime_ = now;
        return;
    }

    if (type == PacketType::ServerRoomList) {
        RoomListPacket list{};
        if (!readPod(data, size, offset, list)) return;
        rooms_.clear();
        rooms_.reserve(list.count);
        for (std::uint16_t i = 0; i < list.count; ++i) {
            RoomEntry entry{};
            if (!readPod(data, size, offset, entry)) break;
            RoomInfo info{};
            info.id = entry.roomId;
            copyFieldToName(entry.name, info.name);
            info.players = entry.players;
            info.maxPlayers = entry.maxPlayers;
            info.bots = entry.bots;
            info.locked = (entry.flags & 0x01u) != 0;
            rooms_.push_back(info);
        }
        roomsUpdated_ = now;
        lastPacketTime_ = now;
        return;
    }

    if (type == PacketType::ServerPong) {
        PongPacket pong{};
        if (!readPod(data, size, offset, pong)) return;
        notePong(pong.nonce, now);
        lastPacketTime_ = now;
        return;
    }

    if (type == PacketType::ServerRoomState) {
        RoomStatePacket state{};
        if (!readPod(data, size, offset, state)) return;
        roomOwnerId_ = state.ownerId;
        roomStarted_ = (state.flags & 0x01u) != 0;
        lastPacketTime_ = now;
        return;
    }

    if (type == PacketType::ServerRoster) {
        RosterPacket header{};
        if (!readPod(data, size, offset, header)) return;
        roster_.clear();
        roster_.reserve(header.count);
        for (std::uint16_t i = 0; i < header.count; ++i) {
            RosterEntry entry{};
            if (!readPod(data, size, offset, entry)) break;
            std::string name;
            copyFieldToName(entry.name, name);
            RosterPlayer player{};
            player.id = entry.id;
            player.name = name;
            player.bot = (entry.flags & 0x01u) != 0;
            roster_.push_back(player);
        }
        lastPacketTime_ = now;
        return;
    }

    if (type != PacketType::ServerSnapshot) return;

    SnapshotHeader header{};
    if (!readPod(data, size, offset, header)) return;

    Snapshot snap{};
    snap.recvTime = now;
    snap.serverTick = header.serverTick;
    snap.zoneX = header.zoneX;
    snap.zoneY = header.zoneY;
    snap.zoneRadius = header.zoneRadius;
    snap.zoneTimer = header.zoneTimer;
    snap.zonePhase = header.zonePhase;
    snap.zoneShrinking = header.zoneShrinking != 0;
    snap.yourId = header.yourId;
    snap.yourAlive = (header.yourFlags & 0x01u) != 0;
    snap.matchOver = (header.yourFlags & 0x02u) != 0;
    snap.aliveCount = header.aliveCount;

    snap.snakes.reserve(header.snakeCount);
    for (std::uint16_t i = 0; i < header.snakeCount; ++i) {
        SnakeNetState state{};
        if (!readPod(data, size, offset, state)) break;
        NetSnake s{};
        s.id = state.id;
        s.x = state.x;
        s.y = state.y;
        s.angle = dequantizeAngle(state.quantizedAngle);
        s.mass = static_cast<float>(state.mass);
        s.skinIndex = state.skinIndex;
        s.alive = (state.flags & 0x01u) != 0;
        s.boosting = (state.flags & 0x02u) != 0;
        s.slingshot = (state.flags & 0x04u) != 0;
        s.bot = (state.flags & 0x08u) != 0;
        snap.snakes.push_back(s);
    }

    snap.orbs.reserve(header.orbCount);
    for (std::uint16_t i = 0; i < header.orbCount; ++i) {
        OrbNetState state{};
        if (!readPod(data, size, offset, state)) break;
        NetOrb o{};
        o.x = dequantizeCoord(state.x);
        o.y = dequantizeCoord(state.y);
        o.mass = dequantizeQuarter(state.mass);
        o.radius = dequantizeByte(state.radius);
        o.colorIndex = state.colorIndex;
        o.deathOrb = (state.flags & 0x01u) != 0;
        snap.orbs.push_back(o);
    }

    snap.cores.reserve(header.coreCount);
    for (std::uint16_t i = 0; i < header.coreCount; ++i) {
        OrbNetState state{};
        if (!readPod(data, size, offset, state)) break;
        NetCore c{};
        c.x = dequantizeCoord(state.x);
        c.y = dequantizeCoord(state.y);
        c.mass = dequantizeQuarter(state.mass);
        c.radius = dequantizeByte(state.radius);
        snap.cores.push_back(c);
    }

    if (!snap.yourId || snap.yourId == kInvalidSnakeId) snap.yourId = yourId_;
    yourId_ = snap.yourId;
    welcomed_ = true;
    lastPacketTime_ = now;

    // Track the real snapshot cadence so the interpolation buffer follows the server
    // instead of assuming a fixed 20 Hz. Slow EMA (0.06) so network jitter on one packet
    // does not shrink the buffer just before it is needed.
    if (lastSnapshotRecv_ > 0.0 && now > lastSnapshotRecv_) {
        const double gap = now - lastSnapshotRecv_;
        if (gap < 0.5) snapshotInterval_ += (gap - snapshotInterval_) * 0.06;
    }
    lastSnapshotRecv_ = now;

    snapshots_.push_back(std::move(snap));
    while (snapshots_.size() > kMaxSnapshotsKept) snapshots_.pop_front();
}

void Client::sample(double delaySeconds, SampledView& out) const {
    // Reset field by field instead of `out = SampledView{}`: the default-assign would drop
    // the three vectors' buffers and re-allocate them every single frame.
    out.serverTick = 0;
    out.zoneX = 0.0f;
    out.zoneY = 0.0f;
    out.zoneRadius = kWorldInitialRadius;
    out.zoneTimer = 0.0f;
    out.zonePhase = 0;
    out.zoneShrinking = false;
    out.yourId = kInvalidSnakeId;
    out.yourAlive = false;
    out.matchOver = false;
    out.aliveCount = 0;
    out.snakes.clear();
    out.orbs.clear();
    out.cores.clear();
    if (snapshots_.empty()) return;

    const double target = steadyNow() - std::max(0.0, delaySeconds);

    const Snapshot* a = &snapshots_.front();
    const Snapshot* b = &snapshots_.back();

    if (snapshots_.size() >= 2) {
        if (target >= snapshots_.back().recvTime) {
            a = b = &snapshots_.back();
        } else if (target <= snapshots_.front().recvTime) {
            a = b = &snapshots_.front();
        } else {
            for (std::size_t i = snapshots_.size() - 1; i > 0; --i) {
                if (snapshots_[i - 1].recvTime <= target && target <= snapshots_[i].recvTime) {
                    a = &snapshots_[i - 1];
                    b = &snapshots_[i];
                    break;
                }
            }
        }
    }

    const Snapshot& newest = snapshots_.back();

    out.serverTick = newest.serverTick;
    out.zoneX = b->zoneX;
    out.zoneY = b->zoneY;
    out.zoneRadius = b->zoneRadius;
    out.zoneTimer = b->zoneTimer;
    out.zonePhase = b->zonePhase;
    out.zoneShrinking = b->zoneShrinking;
    out.yourId = newest.yourId;
    out.yourAlive = newest.yourAlive;
    out.matchOver = newest.matchOver;
    out.aliveCount = newest.aliveCount;
    out.orbs = newest.orbs;
    out.cores = newest.cores;

    float t = 1.0f;
    if (a != b) {
        const double span = b->recvTime - a->recvTime;
        if (span > 1e-5) t = static_cast<float>(std::clamp((target - a->recvTime) / span, 0.0, 1.0));
    }

    if (a == b) {
        out.zoneX = b->zoneX;
        out.zoneY = b->zoneY;
        out.zoneRadius = b->zoneRadius;
    } else {
        out.zoneX = lerp(a->zoneX, b->zoneX, t);
        out.zoneY = lerp(a->zoneY, b->zoneY, t);
        out.zoneRadius = lerp(a->zoneRadius, b->zoneRadius, t);
    }

    if (out.snakes.capacity() < b->snakes.size()) out.snakes.reserve(b->snakes.size());
    for (const auto& sb : b->snakes) {
        NetSnake s = sb;
        if (a != b) {
            for (const auto& sa : a->snakes) {
                if (sa.id != sb.id) continue;
                s.x = lerp(sa.x, sb.x, t);
                s.y = lerp(sa.y, sb.y, t);
                s.angle = lerpAngle(sa.angle, sb.angle, t);
                s.mass = lerp(sa.mass, sb.mass, t);
                break;
            }
        }
        out.snakes.push_back(s);
    }
}

std::string Client::nameOf(SnakeId id) const {
    for (const auto& player : roster_) {
        if (player.id == id) return player.name;
    }
    return {};
}

} // namespace coil::net
