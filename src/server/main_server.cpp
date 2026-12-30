// made by Tangsang rai
#include "coil/net/Server.hpp"
#include "coil/net/UdpSocket.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <thread>

// SNAKE ROYALE — authoritative 60 Hz dedicated server.
// Usage: snake_royale_server [--port 7777] [--bots 19] [--map 0..4] [--snapshot-hz 20] [--seconds N]

namespace {

std::atomic<bool> g_interrupted{false};

void onSignal(int) {
    g_interrupted.store(true);
    coil::net::Server::requestStop();
}

struct Options {
    std::uint16_t port = coil::net::kDefaultPort;
    std::size_t bots = 19;
    std::uint8_t map = 0;
    float snapshotHz = 20.0f;
    double seconds = -1.0; // < 0 = run until Ctrl+C
    bool helpRequested = false;
};

const char* mapName(std::uint8_t index) {
    switch (index % 5) {
        case 0: return "Sunlit Meadow";
        case 1: return "Coral Reef";
        case 2: return "Candy Cloudland";
        case 3: return "Magma Forge";
        default: return "Autumn Courtyard";
    }
}

bool parseArgs(int argc, char** argv, Options& out) {
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        auto next = [&](const char* name) -> const char* {
            if (i + 1 >= argc) {
                std::cerr << "[SnakeRoyale] Missing value for " << name << "\n";
                return nullptr;
            }
            return argv[++i];
        };
        if (arg == "--port") {
            const char* v = next("--port");
            if (!v) return false;
            out.port = static_cast<std::uint16_t>(std::atoi(v));
        } else if (arg == "--bots") {
            const char* v = next("--bots");
            if (!v) return false;
            // Capped: the roster packet can only describe ~70 snakes inside one MTU, and a
            // typo like `--bots 20000` should not turn into a 60 Hz O(n^2) collision pass.
            out.bots = static_cast<std::size_t>(std::clamp(std::atoi(v), 0, 64));
        } else if (arg == "--map") {
            const char* v = next("--map");
            if (!v) return false;
            out.map = static_cast<std::uint8_t>(std::clamp(std::atoi(v), 0, 4));
        } else if (arg == "--snapshot-hz") {
            const char* v = next("--snapshot-hz");
            if (!v) return false;
            // The sim ticks at 60 Hz, so a faster snapshot rate buys nothing and just floods
            // the uplink; below 5 Hz the client's interpolation buffer starves.
            out.snapshotHz = std::clamp(static_cast<float>(std::atof(v)), 5.0f, 30.0f);
        } else if (arg == "--seconds") {
            const char* v = next("--seconds");
            if (!v) return false;
            out.seconds = std::atof(v);
        } else if (arg == "--help" || arg == "-h") {
            std::cout << "Usage: snake_royale_server [--port 7777] [--bots 19] [--map 0..4] [--snapshot-hz 20] [--seconds N]\n";
            out.helpRequested = true;
            return true; // asking for help is not a usage error
        } else {
            std::cerr << "[SnakeRoyale] Unknown argument: " << arg << "\n";
            return false;
        }
    }
    return true;
}

} // namespace

int main(int argc, char** argv) {
    Options opts{};
    if (!parseArgs(argc, argv, opts)) return 1;
    if (opts.helpRequested) return 0;

    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);

    // Hosting platforms (Oracle, Fly, Docker) tell the app which port to use via env.
    // Explicit --port wins, then PORT, then SNAKE_PORT, then the built-in 7777.
    bool portFromCli = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--port") portFromCli = true;
    }
    if (!portFromCli) {
        for (const char* key : {"PORT", "SNAKE_PORT"}) {
            if (const char* env = std::getenv(key); env != nullptr && env[0] != 0) {
                const int parsed = std::atoi(env);
                if (parsed > 0 && parsed <= 65535) {
                    opts.port = static_cast<std::uint16_t>(parsed);
                    break;
                }
            }
        }
    }

    coil::net::ServerConfig config{};
    config.port = opts.port;
    config.botCount = opts.bots;
    config.mapId = static_cast<coil::MapId>(opts.map);
    config.snapshotHz = opts.snapshotHz;
    config.seed = 1337u;

    coil::net::Server server;
    if (!server.start(config)) {
        std::cerr << "[SnakeRoyale] Failed to bind UDP port " << config.port << " (already in use?)\n";
        return 2;
    }

    // std::endl, not "\n": when the server runs under Docker or a log pipe stdout is fully
    // buffered, so newline-terminated lines sat in the buffer and never reached the log.
    std::cout << "[SnakeRoyale] Listening on UDP 0.0.0.0:" << server.port()
              << " | map: " << mapName(opts.map)
              << " | bots: " << opts.bots
              << " | 60 Hz sim / " << config.snapshotHz << " Hz snapshots" << std::endl;

    const auto started = std::chrono::steady_clock::now();
    auto nextLog = started + std::chrono::seconds(1);

    // The 60 Hz loop runs here so we can report live stats without buffering delays.
    using Clock = std::chrono::steady_clock;
    constexpr auto kTickDuration = std::chrono::microseconds(16667);
    auto nextTick = Clock::now();

    while (!g_interrupted.load() && server.running()) {
        server.pollNetwork();
        server.tick(coil::kFixedDt);

        const auto now = Clock::now();
        if (now >= nextLog) {
            const auto st = server.world().stats();
            std::cout << "[SnakeRoyale] tick " << st.tick << " | alive " << st.aliveCount << " | orbs " << st.orbCount
                      << " | zone r" << static_cast<int>(server.world().zone().radius) << " | clients "
                      << server.clientCount() << std::endl;
            nextLog = now + std::chrono::seconds(1);
        }
        if (opts.seconds > 0.0) {
            const double elapsed = std::chrono::duration<double>(now - started).count();
            if (elapsed >= opts.seconds) break;
        }

        nextTick += kTickDuration;
        if (nextTick < now) nextTick = now;
        std::this_thread::sleep_until(nextTick);
    }

    server.stop();
    std::cout << "[SnakeRoyale] Shutdown cleanly." << std::endl;
    return 0;
}
