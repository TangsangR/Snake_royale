# SNAKE ROYALE — C++20 Snake Battle Royale (Game + Dedicated Server)

> **made by Tangsang rai** — every source file in this project carries the same credit line.
> If you find this code somewhere else without it, it was taken from this project.

A modular, **zero-dependency** headless C++20 simulation engine, an authoritative 60 Hz dedicated
server with a real UDP transport, a compact binary wire protocol, automated unit tests, and a
**raylib** graphical client that plays both offline and online.

## Project Structure

```text
snake_royale/
├── CMakeLists.txt
├── Dockerfile                 # dedicated server image (UDP 7777)
├── build.sh                   # g++ one-shot build (convenience; CMake works too)
├── LICENSE                    # MIT (bundled fonts are OFL — see assets/fonts/OFL-*.txt)
├── installer/
│   ├── snake_royale.iss       # Inno Setup script -> dist/SnakeRoyale-Setup-1.0.0.exe
│   └── README.txt             # player quick start, shipped inside dist/
├── assets/fonts/              # bundled OFL type family (Titan One, Poppins, Space Mono) + licences
├── assets/icon.{ico,png}      # app icon art (rendered from the game's own snake art)
│                              #   - sounds AND fonts live inside the exe: src/client/embedded_assets.cpp
├── config/maps.json           # 5 themed arenas (Sunlit Meadow, Coral Reef, Candy Cloudland, Magma Forge, Autumn Courtyard)
├── include/coil/
│   ├── core/Math.hpp          # Vec2 & constexpr math helpers
│   ├── core/Types.hpp         # Strongly typed ids, MapId, SnakeConfig
│   ├── sim/SpatialGrid.hpp    # Reusable-bucket uniform spatial hash grid
│   ├── sim/Snake.hpp          # std::deque trail history + contiguous segments
│   ├── sim/Zone.hpp           # 5-phase shrinking solid-wall arena
│   ├── sim/World.hpp          # Deterministic 60 Hz simulation
│   ├── net/Protocol.hpp       # Packed packets, angle/coord quantisation
│   ├── net/UdpSocket.hpp      # Cross-platform non-blocking UDP socket (pimpl)
│   ├── net/Server.hpp         # Authoritative server (joins, inputs, AoI snapshots)
│   ├── net/Client.hpp         # Game client (handshake, inputs, interpolated snapshots)
│   └── net/Prediction.hpp     # Client-side prediction of the local snake (pure maths, tested)
├── src/
│   ├── sim/World.cpp
│   ├── net/UdpSocket.cpp      # Winsock2 / BSD sockets behind a clean header
│   ├── net/Server.cpp
│   ├── net/Client.cpp
│   ├── server/main_server.cpp # Headless 60 Hz dedicated server
│   ├── client/ui.hpp          # typography + widget kit (fonts, panels, buttons, pills, keycaps)
│   └── client/main_client.cpp # raylib client (offline + online)
├── tools/                     # asset generators (audio synth, embed, icon) — not part of the build
└── tests/
    ├── sim_tests.cpp          # Simulation + protocol round-trip
    └── net_tests.cpp          # Real UDP loopback: join, snapshots, inputs, pruning, 2 players
```

## Download & install (Windows)

Grab `SnakeRoyale-Setup-1.0.0.exe` from the [Releases](../../releases) page and run it. It
installs the game, the dedicated server, `libraylib.dll` and the font licence texts, and adds
Start Menu / desktop shortcuts. No admin rights are needed (per-user install by default).

To build the installer yourself:

```bash
./build.sh run        # build + run both test suites
./build.sh installer  # dist/ sync, then Inno Setup -> dist/SnakeRoyale-Setup-1.0.0.exe
```

`ISCC.exe` (Inno Setup 6) must be installed — set `ISCC=/path/to/ISCC.exe` if it is not in the
default location.

## Build & Run

```bash
# CMake
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/snake_royale_server

# or without CMake (MSYS2/MinGW g++)
./build.sh          # tests + server
./build.sh client   # also build the raylib client
./build.sh run      # build everything, then run both test suites
```

Graphical client (needs raylib 5.x):

```bash
cmake -B build -DSNAKE_BUILD_CLIENT=ON
cmake --build build --target snake_royale
```

## Playing Online

```bash
snake_royale_server --port 7777 --bots 19 --map 0 --snapshot-hz 20
SNAKE_SERVER=127.0.0.1:7777 ./snake_royale
```

Then press **PLAY ONLINE** in the menu. `SNAKE_SERVER` sets the address shown on the button
(`host:port`); with no env var it defaults to `127.0.0.1:7777`.

Dev hooks: `SNAKE_AUTOPLAY=1` jumps straight into an online match, `SNAKE_AUTOPLAY=local`
starts offline single-player directly (windowed smoke tests),
`SNAKE_SERVER` chooses the target, and `SNAKE_DEBUG_STATE=pause|gameover|win` opens a screen
directly for screenshots.

### Rooms

`PLAY ONLINE` opens a **room browser** (not a blind join):

- Every server always has **Main Room** — the quick-join room, open to everyone, populated with the
  `--bots` count from the command line (max `--max-clients`, default 32 players).
- **CREATE ROOM** lets a player host their own match: room name, an optional **passcode**
  (empty = public room), max players (2–32) and bots (0–24).
- Public rooms show a **JOIN** button. Passcode rooms show a lock; clicking asks for the passcode.
- Created rooms open a **waiting room**: the host sees every player with a **KICK** button and a
  **START MATCH** button; everyone else waits until the host starts. The match only begins when
  the host presses start.
- Rooms are listed live (refreshed from the server ~once a second) with players/max + bots.
- A server hosts up to 16 rooms at once (`maxRooms`); empty player rooms are reaped automatically.
- Leaving to the main menu frees your slot; a room that runs out of players disappears.

### How the netcode works

| Piece | Detail |
| --- | --- |
| Transport | UDP, non-blocking, no third-party library (Winsock2 / BSD sockets) |
| Handshake | `ClientJoin` → `ServerWelcome` (assigns the snake id) + `ServerRoster` (id → name/skin) |
| Input | `ClientInput` with a quantised angle + boost bit, streamed every frame (~60 Hz) |
| Snapshots | 20 Hz by default; per-client **area-of-interest** around the player, capped at one MTU (1200 B) |
| Payload | tick, zone (centre/radius/timer/phase), snakes (id, x, y, angle, mass, flags, skin), nearest orbs, core drops |
| Latency probe | `ClientPing` every 250 ms → `ServerPong`; the client keeps an RTT/ jitter EMA and shows it in the online badge (`ONLINE · 28 MS`, green < 90 ms, amber < 180, red above) |
| Client render | Interpolation buffer sized from the measured snapshot interval + jitter (not a fixed number); trails rebuilt locally from streamed head positions |
| Own snake | Extrapolated over `interpolation delay + rtt/2` with the live input (`coil/net/Prediction.hpp`), so steering answers instantly; server corrections fade in over a decaying offset instead of snapping |
| Session | Clients that go silent for 10 s are dropped and their snake is retired |

Coordinates are quantised to 16 bits over `[-3000, 3000]`; angles to 16 bits over `[0, 2π)`.

## Look & Feel

The client uses a small widget/typography kit (`src/client/ui.hpp`) instead of raylib's default
bitmap font, so every screen shares one type scale:

| Role | Font | Used for |
| --- | --- | --- |
| Display | **Titan One** | logo, VICTORY ROYALE / ELIMINATED, PAUSED, ZONE CLOSING, big buttons |
| UI SemiBold | **Poppins** | section labels, HUD captions, list text |
| UI Bold | **Poppins** | button labels, player names |
| Mono | **Space Mono** | every number (mass, timers, rank, FPS) so digits never jitter |

Fonts are baked into the exe with the sounds (`tools/embed_assets.py`) and loaded through
`LoadFontFromMemory`; a `.ttf` in `assets/fonts/` is read only when the baked copy is missing,
then Windows system fonts (`ARLRDBD.TTF`, `segoeuib.ttf`, `consolab.ttf`) and finally raylib's
default, so the game still runs even with no asset files at all.

Aesthetic building blocks: vertical-gradient text, 8-way outlined display titles, soft
multi-layer shadows, glass panels with gradient bodies and hairline borders, chunky springy
buttons with a 3D lip, segmented toggles, progress bars, pills, keycap hints and a screen
vignette. Each map keeps its own palette (`kMaps`) that drives the arena, minimap, map pill and
zone/leaderboard accents.

### Sound

All audio is synthesised from scratch by three stdlib-only scripts (`tools/audio_synth.py`,
`tools/audio_music.py`, `tools/gen_audio.py` — `math` + `wave`, no audio library, no downloads,
no licences). Music loops are rendered into a circular buffer, so note tails fold back to the
start and every loop point is seamless. Re-run `python tools/gen_audio.py` to regenerate all 22
WAVs into `assets/audio/` (only when you need them — the folder is not kept in the repo),
then `python tools/embed_assets.py` to bake them — together with the five `.ttf` files in
`assets/fonts/` — into `src/client/embedded_assets.cpp` (one base64 blob table, 27 entries).
The exe carries its own audio and type, so it ships with no `assets/audio` folder and no
font files; a WAV or `.ttf` left next to the exe is still used as a fallback.
`python tools/check_embed.py` re-decodes the generated table and compares every clip
byte-for-byte with the WAV it came from (it prints SKIP when `assets/audio` has not been
regenerated).

| Track | Key / tempo | Mood |
| --- | --- | --- |
| `music_menu.wav` | D major, 100 BPM, 16 bars | the title theme — singing lead + bell hook, pad, bass, soft kit |
| `music_map_0.wav` Sunlit Meadow | C major, 108 BPM | bright plucked 16ths and bird calls |
| `music_map_1.wav` Coral Reef | F major, 84 BPM | sine pads with vibrato, sub bass, water droplets |
| `music_map_2.wav` Candy Cloudland | G major, 124 BPM | music-box bells, bouncy bass, claps |
| `music_map_3.wav` Magma Forge | D minor, 112 BPM | saw bass, metallic hits, toms, brass stabs |
| `music_map_4.wav` Autumn Courtyard | A minor, 94 BPM | warm finger-picked plucks, rim clicks |

Each map plays its own loop; the menu, lobby and result screens share the title theme. Online
players follow the map the server put them on.

| Effect | When |
| --- | --- |
| `sfx_click`, `sfx_hover` | chunky cartoon pop on every button/row; a bubbly air tone on hover |
| `sfx_join`, `sfx_create`, `sfx_start` | joining a room, creating one, host pressing START |
| `sfx_error`, `sfx_back`, `sfx_confirm` | rejected join, passcode dialog, kick, leave, pause |
| `sfx_eat1/2/3` | pickups — three different bubbles chosen at random with pitch jitter, so a feeding streak never repeats |
| `sfx_kill`, `sfx_death`, `sfx_zone`, `sfx_boost`, `sfx_count` | eliminations, death, zone-closing alarm, boost |

Every effect is passed through a gentle one-pole lowpass (`soften()`) so nothing sounds harsh.

`src/client/audio.hpp` is a header-only manager: it decodes the baked blobs
(`aud::soundFromMemory` / `musicFromMemory` → raylib's `LoadWaveFromMemory` /
`LoadMusicStreamFromMemory`), swaps tracks when the scene/map changes, streams
`UpdateMusicStream` each frame, and turns into a no-op when the audio device is missing (a
headless VM build never crashes). **M** mutes.

The game client is linked with `-mwindows` (Windows GUI subsystem) so no console window opens
behind it; the server stays a console app because that console is its log.

### Icon

The app icon is **generated from the game's own snake art**: `tools/make_icon.cpp` includes
`src/client/snake_art.hpp` (the same `drawCartoonSnake()` the game uses) and renders a 1024 px
scene — the hero snake coiled into a ring, a rival sneaking in, the star core, orbs and the gold
safe-zone ring. Nothing about the icon is hand-drawn or AI-generated; the snakes are the ones you
play with.

```bash
# 1. render assets/icon.png (512 px) + a raw 256 px block, needs raylib
g++ -std=c++20 -O2 -Isrc/client -Iinclude -I/c/msys64/ucrt64/include tools/make_icon.cpp     -L/c/msys64/ucrt64/lib -lraylib -lopengl32 -lgdi32 -lwinmm -o .build/make_icon.exe
./.build/make_icon.exe assets/icon.png .build/icon_256.raw
# 2. pack the multi-size assets/icon.ico (256, 128, 64, 48, 32, 24, 16)
python tools/make_icon.py
```

`build.sh` then runs `windres res/icon.rc` and links the result into **both** executables, so
Explorer, the taskbar and Alt-Tab show the icon; at runtime the client also calls
the window icon from that same embedded resource, falling back to `assets/icon.png` only if
the resource is missing. `CMakeLists.txt` adds `res/icon.rc` the same way; `dist/` therefore
ships no icon file at all.

### Font credits

All three families are licensed under the **SIL Open Font License 1.1** — see the `OFL-*.txt`
files in `assets/fonts/`. The fonts are embedded in the exe, so those licence texts are the
only asset files that `dist/` still ships (`dist/assets/fonts/`).

- Titan One — Rodrigo Fuenzalida
- Poppins — Indian Type Foundry
- Space Mono — Colophon Foundry

## Hosting the multiplayer server

The server speaks **raw UDP** on port 7777 and has to stay running continuously. That rules out
serverless / HTTP-only platforms: **Vercel** cannot run a long-lived process or open a UDP
socket, and **Render's free tier** is HTTP-only and sleeps on idle (the slow cold start).

Good fits, cheapest first:

| Option | Why | Notes |
| --- | --- | --- |
| **Oracle Cloud Always Free** | a real VM, UDP fine, free forever | Ampere A1 (ARM) or AMD micro; open UDP 7777 in the security list |
| **Google Cloud free e2-micro** | free in us-west1 / us-central1 / us-east1 | add a VPC firewall rule for UDP 7777 |
| **Hetzner Cloud CX22** (~€3.79/mo) | best EU ping, simple | open UDP 7777 |
| **DigitalOcean / Linode** ($4–6/mo) | simple, many regions | open UDP 7777 |
| **Fly.io** | tiny cost, global edge | `fly.toml` needs a `[[services]]` block with `protocol = "udp"` |
| **Your own PC** | free | needs a public IP (not CGNAT) + UDP 7777 port-forward; fine for testing |

### Port

The server takes `--port N`. If you do not pass it, it reads the **`PORT`** env var (then
`SNAKE_PORT`), then falls back to 7777 — so hosting panels and container setups that inject
`PORT` just work.

### Linux VM (Oracle Cloud, Hetzner, DigitalOcean, ...)

Upload **`include/` and `src/`** (the headers matter — `src/` alone will not compile), then on the VM:

```bash
sudo apt update && sudo apt install -y g++ git
g++ -std=c++20 -O2 -Iinclude src/server/main_server.cpp src/net/Server.cpp     src/net/UdpSocket.cpp src/sim/World.cpp -o snake_royale_server
./snake_royale_server --bots 19            # or: PORT=7777 ./snake_royale_server
```

No third-party libraries are needed: the server uses only the C++ standard library plus
POSIX sockets (`UdpSocket.cpp` has the Linux branch built in). Open **UDP 7777** in the
provider's firewall / security list, then players only need the `dist/` folder with
`server.txt` pointing at `your.vm.ip:7777`.

### What to upload

Only the server binary — it is headless and needs **no assets, no fonts, no DLLs**:

```text
snake_royale_server        # Linux build (or the Docker image)
```

Build on the VM (g++ is the only dependency):

```bash
sudo apt-get install -y g++            # Debian/Ubuntu
g++ -std=c++20 -O2 -Iinclude \
    src/server/main_server.cpp src/net/Server.cpp src/net/UdpSocket.cpp src/sim/World.cpp \
    -o snake_royale_server

./snake_royale_server --port 7777 --bots 19 --snapshot-hz 20
sudo ufw allow 7777/udp                # plus the cloud provider's firewall / security list
```

A `Dockerfile` is included: `docker build -t snake-royale-server .` then
`docker run -d -p 7777:7777/udp snake-royale-server`.

### What to ship to players

```text
snake_royale.exe   libraylib.dll   assets/fonts/   server.txt
```

`server.txt` holds one line — `host:port` of your server (e.g. `203.0.113.10:7777`). The client
reads it at startup and shows the address on the PLAY ONLINE button; `SNAKE_SERVER=host:port`
overrides it. See `server.txt.example`.

One server process comfortably runs a 20-player room; for more players run several on
different ports (7778, 7779, …) and point each group at its own address. The bundled
`./build.sh installer` packs exactly this file set into `SnakeRoyale-Setup-1.0.0.exe`.

## Testing

```bash
./build.sh run     # builds everything, then runs both suites
```

| Suite | Covers |
| --- | --- |
| `tests/sim_tests.cpp` | simulation determinism, zone phases, orb spawning, protocol round-trip |
| `tests/net_tests.cpp` | real UDP loopback — join/welcome/roster, snapshots, inputs, rooms, passcodes, host controls, pruning, prediction |

GitHub Actions runs the headless part of the same thing on Linux and Windows
(`.github/workflows/ci.yml`); the raylib client is built locally because it needs a raylib
install on Windows.

## Credits & License

**made by Tangsang rai** — every source file in this project carries the same credit line.

Code and assets are released under the [MIT License](LICENSE). The three bundled typefaces
(Titan One, Poppins, Space Mono) are **SIL Open Font License 1.1** — see
`assets/fonts/OFL-*.txt`. All music and sound effects are synthesised from scratch by this
project's own scripts, so no third-party audio is used. [raylib](https://www.raylib.com/)
(zlib) is linked as a DLL.
