// made by Tangsang rai
#include "coil/net/Client.hpp"
#include "coil/net/Prediction.hpp"
#include "coil/net/Server.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <thread>

namespace {

int g_failures = 0;

void check(bool condition, const char* what) {
    if (condition) {
        std::printf("[PASS] %s\n", what);
    } else {
        std::printf("[FAIL] %s\n", what);
        ++g_failures;
    }
}

double nowSeconds() {
    using Clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(Clock::now().time_since_epoch()).count();
}

// Drives server + client together for `seconds`, mimicking the two real loops.
// Like the real game client, it streams an input packet every iteration — that also
// doubles as the keep-alive the server uses for its idle timeout.
void pump(coil::net::Server& server, coil::net::Client& client, double seconds, bool heartbeat = true) {
    const double until = nowSeconds() + seconds;
    while (nowSeconds() < until) {
        server.pollNetwork();
        server.tick(coil::kFixedDt);
        client.poll();
        if (heartbeat) client.sendInput(0.0f, false);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}

} // namespace

int main() {
    coil::net::Server server;
    coil::net::ServerConfig config{};
    config.port = 0; // ephemeral port, safe when tests run twice
    config.botCount = 6;
    config.mapId = coil::MapId::CoralReef;
    config.snapshotHz = 30.0f;
    config.seed = 7u;

    if (!server.start(config)) {
        std::printf("[SKIP] Could not bind a UDP socket — networking unavailable on this machine\n");
        return 0;
    }
    check(server.port() != 0, "Server bound an ephemeral UDP port");

    coil::net::Client client;
    const bool connected = client.connect("127.0.0.1", server.port(), "NetTester", 3);
    check(connected, "Client opened a UDP socket and sent ClientJoin");

    // --- 1. Join handshake ---
    pump(server, client, 0.6);
    check(client.welcomed(), "Client received ServerWelcome");
    check(client.yourId() != coil::kInvalidSnakeId, "Server assigned a snake id");
    check(server.clientCount() == 1, "Server tracks one connected client");
    check(server.world().snakes().size() == 7, "World holds 6 bots + 1 networked player");

    // --- 2. Snapshots flow ---
    pump(server, client, 0.5);
    check(client.snapshotCount() > 0, "Client received snapshots");

    coil::net::SampledView view{};
    client.sample(0.0, view);
    check(!view.snakes.empty(), "Snapshot decodes snake entries");

    bool foundSelf = false;
    for (const auto& s : view.snakes) {
        if (s.id == client.yourId()) foundSelf = true;
    }
    check(foundSelf, "Snapshot contains the client's own snake");
    check(view.zoneRadius > 0.0f, "Snapshot carries zone state");

    // --- 3. Input reaches the simulation ---
    const coil::Snake* serverSnake = server.world().findSnake(client.yourId());
    check(serverSnake != nullptr, "Server world has the joined player");

    const coil::Vec2 before = serverSnake ? serverSnake->head : coil::Vec2{};
    for (int i = 0; i < 40; ++i) {
        client.sendInput(0.0f, true); // steer toward +X and boost
        pump(server, client, 0.016);
    }
    serverSnake = server.world().findSnake(client.yourId());
    const coil::Vec2 after = serverSnake ? serverSnake->head : coil::Vec2{};
    const float travelled = std::hypot(after.x - before.x, after.y - before.y);
    check(travelled > 5.0f, "Player input drives the authoritative snake movement");

    // --- 4. Server-side orb/zone data survives the wire ---
    check(!view.orbs.empty(), "Snapshot decodes nearby orbs");
    bool orbCoordsSane = true;
    for (const auto& o : view.orbs) {
        const float lo = coil::net::kNetCoordMin;
        const float hi = coil::net::kNetCoordMin + coil::net::kNetCoordSpan;
        if (o.x < lo || o.x > hi || o.y < lo || o.y > hi || o.radius <= 0.0f) orbCoordsSane = false;
    }
    check(orbCoordsSane, "Quantized orb coordinates round-trip inside the arena bounds");

    // --- 5. Roster names survive the wire ---
    const std::string name = client.nameOf(client.yourId());
    check(name == "NetTester", "Roster packet carries the player's name");

    // --- 5b. Latency probe: pings are answered and the buffers size themselves from it ---
    pump(server, client, 0.7); // poll() fires a ping every 250 ms, so 2-3 round trips
    const double rtt = client.rttMs();
    check(rtt > 0.0, "Server answers ClientPing, so the client has an RTT estimate");
    // This is a loopback socket: anything over a few tens of ms means the probe is timing
    // the wrong thing rather than the round trip.
    check(rtt < 60.0, "Measured loopback RTT stays in a sane range");

    const double delay = client.interpolationDelay();
    check(delay >= 0.075 - 1e-9 && delay <= 0.25 + 1e-9,
          "Interpolation delay stays inside the clamped 75-250 ms band");
    check(delay > 0.05, "Interpolation delay covers at least a snapshot interval");
    check(client.predictionHorizon() >= delay,
          "Prediction horizon includes the interpolation delay");
    check(client.predictionHorizon() > delay + 0.001,
          "Prediction horizon adds the measured one-way latency on top");

    // --- 6. Disconnect pruning ---
    client.disconnect();
    const double until = nowSeconds() + 0.3;
    while (nowSeconds() < until) {
        server.pollNetwork();
        server.tick(coil::kFixedDt);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    // Default timeout is 10 s, so the session must still be there.
    check(server.clientCount() == 1, "Session kept while inside the idle timeout");
    // Dropping the socket has to clear the latency state, or the next connection would
    // inherit the previous server's RTT.
    check(client.rttMs() == 0.0, "Disconnect clears the measured RTT");

    coil::net::Server fastPrune;
    coil::net::ServerConfig fastConfig = config;
    fastConfig.port = 0;
    fastConfig.clientTimeoutSeconds = 0.2f;
    check(fastPrune.start(fastConfig), "Second server started for timeout test");

    coil::net::Client idler;
    idler.connect("127.0.0.1", fastPrune.port(), "Idler", 1);
    pump(fastPrune, idler, 0.4);
    const bool joined = fastPrune.clientCount() == 1;
    idler.disconnect(); // stop sending input — the server must now time the session out

    const double pruneUntil = nowSeconds() + 0.5;
    while (nowSeconds() < pruneUntil) {
        fastPrune.pollNetwork();
        fastPrune.tick(coil::kFixedDt);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    check(joined && fastPrune.clientCount() == 0, "Silent client is pruned after the idle timeout");

    // --- 7. Two clients share a room and see each other ---
    {
        coil::net::Server room;
        coil::net::ServerConfig roomConfig = config;
        roomConfig.port = 0;
        roomConfig.botCount = 0;
        check(room.start(roomConfig), "Room server started for the two-client test");

        coil::net::Client alpha;
        coil::net::Client bravo;
        alpha.connect("127.0.0.1", room.port(), "Alpha", 0);
        bravo.connect("127.0.0.1", room.port(), "Bravo", 1);

        coil::net::SampledView aView{};
        coil::net::SampledView bView{};
        auto sampleBoth = [&]() {
            alpha.sample(0.0, aView);
            bravo.sample(0.0, bView);
        };
        auto bothSeeEachOther = [&]() {
            bool alphaSeesBravo = false;
            bool bravoSeesAlpha = false;
            for (const auto& s : aView.snakes) {
                if (s.id == bravo.yourId()) alphaSeesBravo = true;
            }
            for (const auto& s : bView.snakes) {
                if (s.id == alpha.yourId()) bravoSeesAlpha = true;
            }
            return alphaSeesBravo && bravoSeesAlpha;
        };

        // Snapshot arrival is timing dependent: a busy machine can take a few extra
        // snapshots before the area of interest around each player includes the other
        // snake, so pump until both of them see each other instead of after a fixed wait.
        const double roomUntil = nowSeconds() + 3.0;
        while (nowSeconds() < roomUntil) {
            room.pollNetwork();
            room.tick(coil::kFixedDt);
            alpha.poll();
            bravo.poll();
            alpha.sendInput(0.0f, false);
            bravo.sendInput(3.14159f, false);
            sampleBoth();
            if (bothSeeEachOther()) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }

        check(room.clientCount() == 2, "Two clients join the same room");
        check(alpha.yourId() != bravo.yourId(), "Each client owns a distinct snake id");
        check(bothSeeEachOther(), "Both clients see the other player's snake");
        check(alpha.nameOf(bravo.yourId()) == "Bravo", "Roster resolves the other player's name");

        alpha.disconnect();
        bravo.disconnect();
        room.stop();
    }

    // --- 8. Lobby: public list, private rooms, passcodes, player cap ---
    {
        coil::net::Server lobby;
        coil::net::ServerConfig cfg = config;
        cfg.port = 0;
        cfg.botCount = 0;
        cfg.maxClients = 2;
        cfg.maxRooms = 4;
        check(lobby.start(cfg), "Lobby server started for the room tests");

        auto pumpClients = [&](std::initializer_list<coil::net::Client*> cs, double seconds) {
            const double until = nowSeconds() + seconds;
            while (nowSeconds() < until) {
                lobby.pollNetwork();
                lobby.tick(coil::kFixedDt);
                for (coil::net::Client* c : cs) {
                    c->poll();
                    if (!c->inRoom()) c->requestRoomList(); // lobby clients keep refreshing
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
        };

        coil::net::Client host;
        host.connectLobby("127.0.0.1", lobby.port(), "Host", 0);
        pumpClients({&host}, 0.5);
        check(!host.rooms().empty() && host.rooms()[0].id == 1, "Room list contains the Main Room");
        check(host.rooms()[0].name == "Main Room", "Main Room keeps its name in the list");

        host.createRoom("Secret", "pw123", 2, 3);
        pumpClients({&host}, 0.5);
        check(host.inRoom() && host.currentRoom() != 1 && host.yourId() != coil::kInvalidSnakeId,
              "Host creates and joins a private room");
        const std::uint16_t secretId = host.currentRoom();

        coil::net::Client guest;
        guest.connectLobby("127.0.0.1", lobby.port(), "Guest", 1);
        pumpClients({&host, &guest}, 0.5);

        bool sawSecret = false;
        bool secretLocked = false;
        for (const auto& room : guest.rooms()) {
            if (room.name == "Secret") {
                sawSecret = true;
                secretLocked = room.locked;
            }
        }
        check(sawSecret, "Guest sees the created room in the list");
        check(secretLocked, "Private room is listed as locked");

        guest.joinRoom(secretId, "nope");
        pumpClients({&host, &guest}, 0.4);
        check(guest.lastJoinError() == static_cast<std::uint8_t>(coil::net::JoinResultCode::BadPassword),
              "Wrong passcode is rejected");
        check(!guest.inRoom(), "Rejected client stays in the lobby");

        guest.joinRoom(secretId, "pw123");
        pumpClients({&host, &guest}, 0.4);
        check(guest.inRoom() && guest.currentRoom() == secretId, "Correct passcode joins the private room");

        // Room cap is 2 -> a third player must be refused.
        coil::net::Client third;
        third.connectLobby("127.0.0.1", lobby.port(), "Third", 2);
        pumpClients({&host, &guest, &third}, 0.4);
        third.joinRoom(secretId, "pw123");
        pumpClients({&host, &guest, &third}, 0.4);
        check(third.lastJoinError() == static_cast<std::uint8_t>(coil::net::JoinResultCode::Full),
              "Full room refuses another player");

        // An unlocked room can be joined without a passcode.
        host.leaveRoom();
        host.createRoom("Open", "", 4, 2);
        pumpClients({&host, &guest, &third}, 0.4);
        std::uint16_t openId = 0;
        for (const auto& room : third.rooms()) {
            if (room.name == "Open") openId = room.id;
        }
        check(openId != 0, "New public room appears for everyone");
        third.joinRoom(openId, "");
        pumpClients({&host, &guest, &third}, 0.4);
        check(third.inRoom() && third.currentRoom() == openId, "Public room joins without a passcode");

        host.disconnect();
        guest.disconnect();
        third.disconnect();
        lobby.stop();
    }

    // --- 9. Host controls: start match + kick ---
    {
        coil::net::Server hostSrv;
        coil::net::ServerConfig cfg = config;
        cfg.port = 0;
        cfg.botCount = 0;
        check(hostSrv.start(cfg), "Host-controls server started");

        auto pump2 = [&](std::initializer_list<coil::net::Client*> cs, double seconds) {
            const double until = nowSeconds() + seconds;
            while (nowSeconds() < until) {
                hostSrv.pollNetwork();
                hostSrv.tick(coil::kFixedDt);
                for (coil::net::Client* c : cs) c->poll();
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
        };

        coil::net::Client host;
        host.connectLobby("127.0.0.1", hostSrv.port(), "Boss", 0);
        pump2({&host}, 0.4);
        host.createRoom("Arena", "", 4, 0);
        pump2({&host}, 0.4);

        check(host.inRoom() && host.roomOwnerId() == host.yourId(), "Creator becomes the room owner");
        check(!host.roomStarted(), "A created room waits until the host starts it");

        coil::net::Client guest;
        guest.connectLobby("127.0.0.1", hostSrv.port(), "Guesty", 1);
        pump2({&host, &guest}, 0.4);
        guest.joinRoom(host.currentRoom(), "");
        pump2({&host, &guest}, 0.5);
        check(guest.inRoom() && guest.currentRoom() == host.currentRoom(), "Guest joins the waiting room");
        check(!guest.roomStarted(), "Room is still waiting after a guest joins");

        // A non-owner must not be able to start the match.
        guest.startRoom();
        pump2({&host, &guest}, 0.4);
        check(!guest.roomStarted(), "Non-owner cannot start the match");

        // Host kicks the guest.
        host.kickPlayer(guest.yourId());
        pump2({&host, &guest}, 0.4);
        check(!guest.inRoom(), "Kicked player is removed from the room");
        check(guest.lastJoinError() == static_cast<std::uint8_t>(coil::net::JoinResultCode::NotFound),
              "Kicked player is told the room is gone");
        check(host.inRoom(), "Host stays in the room after kicking");

        // Guest rejoins, then the host starts.
        guest.joinRoom(host.currentRoom(), "");
        pump2({&host, &guest}, 0.4);
        check(guest.inRoom(), "Kicked player can rejoin");

        host.startRoom();
        pump2({&host, &guest}, 0.6);
        check(host.roomStarted() && guest.roomStarted(), "Host start is broadcast to everyone");
        check(host.snapshotCount() > 0 && guest.snapshotCount() > 0, "Snapshots begin after the match starts");

        host.disconnect();
        guest.disconnect();
        hostSrv.stop();
    }

    server.stop();

    // --- client-side prediction of the local snake (coil/net/Prediction.hpp) ---
    {
        const coil::SnakeConfig cfg{};
        constexpr float halfPi = 1.5707963f;

        // Straight ahead, no turning: 0.1 s of travel at base speed.
        const auto straight = coil::net::predictHead(0.0f, 0.0f, 0.0f, 0.0f, false, 0.1f);
        const float expected = cfg.baseSpeed * 0.1f;
        check(std::fabs(straight.x - expected) < 0.5f && std::fabs(straight.y) < 0.01f,
              "Prediction moves the head baseSpeed * horizon along the heading");

        // A hard turn is clamped to the turn rate, so the head never snaps round instantly.
        const auto turned = coil::net::predictHead(0.0f, 0.0f, 0.0f, halfPi, false, 0.05f);
        check(std::fabs(turned.angle - cfg.normalTurnRate * 0.05f) < 0.01f,
              "Prediction clamps the turn to the server turn rate");

        // Boost is faster and turns slower, exactly like the authoritative sim.
        const auto boosted = coil::net::predictHead(0.0f, 0.0f, 0.0f, halfPi, true, 0.05f);
        check(boosted.x > straight.x * (0.05f / 0.1f) * 1.5f, "Boosted prediction advances faster");
        check(std::fabs(boosted.angle - cfg.boostTurnRate * 0.05f) < 0.01f,
              "Boosted prediction uses the slower boost turn rate");

        // Ahead of the interpolated view, and never further than the clamped horizon.
        const auto big = coil::net::predictHead(0.0f, 0.0f, 0.0f, 0.0f, false, 5.0f);
        check(big.x <= cfg.baseSpeed * 0.35f + 0.5f, "Prediction horizon is clamped");

        const auto none = coil::net::predictHead(7.0f, 9.0f, 1.0f, 1.0f, false, 0.0f);
        check(none.x == 7.0f && none.y == 9.0f && none.angle == 1.0f,
              "Zero horizon leaves the head untouched");

        // Wrapping across +-pi must take the short way round.
        const auto wrapped = coil::net::predictHead(0.0f, 0.0f, 3.0f, -3.0f, false, 0.04f);
        check(wrapped.angle > 3.0f, "Prediction turns the short way across the +-pi seam");
    }

    if (g_failures == 0) {
        std::printf("All SNAKE ROYALE networking tests passed!\n");
    } else {
        std::printf("%d networking check(s) FAILED\n", g_failures);
    }
    return g_failures == 0 ? 0 : 1;
}
