# Snake Royale

[![CI](https://github.com/TangsangR/Snake_royale/actions/workflows/ci.yml/badge.svg)](https://github.com/TangsangR/Snake_royale/actions/workflows/ci.yml)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)](https://en.cppreference.com/w/cpp/20)
[![raylib](https://img.shields.io/badge/raylib-5.0-black)](https://www.raylib.com/)
[![license MIT](https://img.shields.io/badge/license-MIT-green)](LICENSE)


A snake battle royale written from scratch in C++20. You steer a cartoon snake around a
shrinking arena, swallow orbs to grow, and try to be the last coil still moving.

The whole thing is one small project with no engine underneath it: the simulation, the UDP
netcode, the server, the renderer, the interface, the music and even the app icon are all
written here. raylib draws the window and plays the sound, and that is the entire dependency
list.

I built it because I wanted to know what actually happens between pressing a key and seeing a
snake turn on someone else's screen. It turns out the honest answer is a 60 Hz simulation
running on the server, a tiny packet that describes the world around you, and a client that
guesses well enough that you never notice the round trip. Everything in this repository is
that answer, kept readable on purpose.

![Snake Royale main menu](docs/screenshot-menu.png)

![Snake Royale gameplay](docs/screenshot-gameplay.png)

## Play it

Grab `SnakeRoyale-Setup-1.0.2.exe` from the [Releases](../../releases) page and run it. The
installer places the game, the dedicated server and `libraylib.dll` where they belong, and adds
the Start Menu and desktop shortcuts. It installs per user, so it never asks for administrator
rights.

The download is about 9 MB and the whole game lives inside it. Music, sound effects, every
typeface and the fonts' OFL licence texts are baked into the executable, which is why the
installed folder is flat: two executables, one DLL, a readme — no `assets/` directory, no
audio folder to lose, no loose `.ttf` files to keep next to the game. The GCC runtime is
linked statically as well, so nothing has to be installed beforehand.

### Controls

| Input | Action |
| --- | --- |
| Mouse | aim the snake's head |
| Left mouse button or Space | boost, which burns mass |
| W A S D, arrow keys, Enter | second player on a shared keyboard, and menu navigation |
| M | mute |
| F11 | toggle fullscreen |

## What is in the game

Five arenas, each with its own palette and its own music loop: Sunlit Meadow, Coral Reef,
Candy Cloudland, Magma Forge and Autumn Courtyard. Seven snake skins. A safe zone that closes
in five phases until the arena is too small to hide in, and a storm ring that is a solid wall
rather than a soft warning.

Offline you play against bots. Online you get a room browser where you can join the public
Main Room or create your own match with a name, an optional passcode, a player cap and a bot
count. Whoever creates a room owns it and starts the match when everyone is ready.

The HUD keeps the numbers you actually need while steering: alive count, mass, kills, frame
rate, the zone timer and a phase bar, a leaderboard, and a minimap with the safe ring on it. In
an online match the latency badge tells you what the connection is doing right now.

## Build it yourself

With MSYS2 and its MinGW toolchain on Windows, the whole thing builds from one shell:

```bash
./build.sh          # simulation, UDP layers, server, both test suites
./build.sh client   # also the raylib client
./build.sh run      # build everything, then run the tests
./build.sh installer  # dist sync, then Inno Setup, producing the Setup exe
```

CMake is supported too, and the headless parts work on Linux and macOS without any extra
package:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

The graphical client needs raylib 5 and is enabled with `-DSNAKE_BUILD_CLIENT=ON`. The
Inno Setup script lives in `installer/snake_royale.iss`, and `build.sh installer` finds
`ISCC.exe` on its own unless you point `ISCC` at it.

To run a match locally, start the server and then the client:

```bash
snake_royale_server --port 7777 --bots 19
SNAKE_SERVER=127.0.0.1:7777 ./snake_royale
```

Then press **PLAY ONLINE**. `SNAKE_SERVER` only chooses which address the button points at.
There are a few more switches for working on the game: `SNAKE_AUTOPLAY=1` drops straight into
an online match, `SNAKE_AUTOPLAY=local` starts an offline one, and
`SNAKE_DEBUG_STATE=pause|gameover|win` opens a result screen directly.

## How the code is arranged

The layout follows the dependency order instead of the feature list: the simulation knows
nothing about networking, and the networking knows nothing about rendering.

```text
include/coil/
  core/    Math.hpp, Types.hpp        vectors, ids, the world constants
  sim/     World.hpp, Snake.hpp,      the deterministic 60 Hz world, the trail
           Zone.hpp, SpatialGrid.hpp  history, the five zone phases, the hash grid
  net/     Protocol.hpp,              packets and quantisation, the socket,
           UdpSocket.hpp, Server.hpp,  the authoritative server, the client,
           Client.hpp, Prediction.hpp  the prediction maths
src/
  sim/World.cpp                       the simulation, headless and testable on its own
  net/                                UDP transport, server, client
  server/main_server.cpp              the dedicated server
  client/main_client.cpp              the raylib client, offline and online
  client/ui.hpp                       the typography and widget kit
  client/audio.hpp                    the audio manager, header only
  client/embedded_assets.cpp          the baked sounds and fonts (generated)
tests/                                  the two suites CI runs
tools/                                  audio synthesis, asset embedding, icon rendering
installer/                              Inno Setup script and the player quick start
```

### The netcode

UDP, no third-party library, one MTU per snapshot. The server is authoritative and the client
is only allowed to guess about its own snake.

| Piece | What it does |
| --- | --- |
| Transport | non-blocking UDP, Winsock2 on Windows and BSD sockets everywhere else, behind one small header |
| Handshake | `ClientJoin` earns a `ServerWelcome` with the snake id, plus a `ServerRoster` that maps ids to names and skins |
| Input | `ClientInput` carries a quantised angle and a boost bit, streamed every frame |
| Snapshots | 20 Hz by default, cut down to the area of interest around each player and capped at 1200 bytes |
| Payload | tick, zone centre, radius, timer and phase, the nearby snakes, the nearest orbs and any core drops |
| Latency probe | `ClientPing` every 250 ms against a `ServerPong`, kept as a running RTT and jitter average and shown on the HUD |
| Client render | an interpolation buffer sized from the measured snapshot interval, with trails rebuilt locally from streamed head positions |
| Your own snake | extrapolated over the interpolation delay plus half the round trip, then corrected by an offset that decays instead of snapping |
| Sessions | a client that goes quiet for ten seconds is dropped and its snake is retired |

Coordinates travel as 16 bits over `[-3000, 3000]` and angles as 16 bits over `[0, 2π)`.
Rooms are listed live, up to sixteen at a time, and one server process comfortably runs a
twenty player match.

### The look

raylib's default bitmap font is not used anywhere. A small typography kit in
`src/client/ui.hpp` gives every screen one type scale: Titan One for the logo and the big
result words, Poppins in three weights for labels and buttons, and Space Mono for every
number so digits never jitter while they count. On top of that sits a set of widgets with
vertical gradient text, outlined display titles, layered soft shadows, glass panels, springy
buttons with a 3D lip, segmented toggles, progress bars, keycap hints and a vignette.

Each of the five maps carries its own palette, and that palette drives the arena, the minimap,
the map pill and the zone and leaderboard accents, so a match feels like it is in a place
rather than on a grid.

### The sound

There is no recorded audio in this project and no audio library either. Twenty two sounds are
synthesised by three scripts that only use `math` and `wave` from the Python standard library.
Six of them are music loops, one per map plus the title theme, and they are rendered into a
circular buffer so the note tails fold back into the start of the loop. That is what makes the
loop point inaudible instead of a click.

| Track | Key and tempo | What it sounds like |
| --- | --- | --- |
| menu | D major, 100 BPM | the title theme, a singing lead over a bell hook |
| Sunlit Meadow | C major, 108 BPM | bright plucked sixteenths and bird calls |
| Coral Reef | F major, 84 BPM | sine pads with vibrato, sub bass, water droplets |
| Candy Cloudland | G major, 124 BPM | music box bells, bouncy bass, claps |
| Magma Forge | D minor, 112 BPM | saw bass, metallic hits, toms, brass stabs |
| Autumn Courtyard | A minor, 94 BPM | warm finger picked plucks and rim clicks |

Every effect gets a gentle one-pole lowpass before it is written, which is why nothing in the
game sounds harsh. The pickups have three different bubbles picked at random with a little
pitch jitter, so a long feeding streak never repeats itself.

`python tools/gen_audio.py` regenerates every WAV and `python tools/embed_assets.py` bakes
them, together with the five font files, into `src/client/embedded_assets.cpp` as one base64
table of twenty seven blobs. `python tools/check_embed.py` decodes the table again and compares
it byte for byte with the files it came from.

### The icon

The app icon is drawn by the game. `tools/make_icon.cpp` includes the same
`drawCartoonSnake()` that the client uses and renders a scene with the hero snake coiled into
a ring, a rival sneaking in, the star core, orbs and the gold safe zone ring. Then
`tools/make_icon.py` packs it into a multi size `.ico` and `windres` links it into both
executables. Nothing about it was drawn by hand or generated by a model, which I think is the
right way for a game icon to exist.

## Hosting your own server

The server speaks raw UDP on port 7777 and it has to stay running. That rules out serverless
hosts: Vercel cannot hold a long lived process or open a UDP socket, and the free tiers that
can only do HTTP go to sleep when nobody is talking. A small always on VM is the honest
answer.

| Host | Why it fits |
| --- | --- |
| Oracle Cloud Always Free | a real VM that stays free, ARM or AMD, just open UDP 7777 in the security list |
| Google Cloud e2 micro | free in a few regions, add a VPC firewall rule for UDP 7777 |
| Hetzner CX22 | about four euros a month, good European ping |
| DigitalOcean or Linode | four to six dollars, plenty of regions |
| Your own PC | free, but you need a public address and a port forward, fine for testing |

On a fresh Linux box the whole server is one command, since it needs nothing but a compiler:

```bash
sudo apt install g++ git
g++ -std=c++20 -O2 -Iinclude \
    src/server/main_server.cpp src/net/Server.cpp src/net/UdpSocket.cpp src/sim/World.cpp \
    -o snake_royale_server
./snake_royale_server --port 7777 --bots 19 --snapshot-hz 20
sudo ufw allow 7777/udp
```

The server also reads `PORT` and then `SNAKE_PORT` when no `--port` is given, so container
platforms that inject a port just work. A `Dockerfile` is included for that case:
`docker build -t snake-royale-server .` and then
`docker run -d -p 7777:7777/udp snake-royale-server`.

Players only need the game folder and one line saying where to connect. Copy
`server.txt.example` to `server.txt` and put `your.ip:7777` in it, and the address appears on
the PLAY ONLINE button. Those six files are exactly what the installer packs.

## Tests

Two suites, run by `./build.sh run` and by CI on Linux and Windows.

| Suite | What it proves |
| --- | --- |
| `tests/sim_tests.cpp` | the simulation stays deterministic, the zone phases advance, orbs spawn, and the protocol round trips |
| `tests/net_tests.cpp` | real UDP on loopback: joins, snapshots, inputs, rooms, passcodes, host controls, pruning and the prediction maths, 61 assertions in all |

The raylib client is not built in CI, simply because the runner has no raylib, so the
graphical half is verified locally by running it.

## Credits and licence

The code and the assets in this repository are released under the [MIT License](LICENSE).

The three typefaces are licensed under the SIL Open Font License 1.1, and their licence texts
travel with them in `assets/fonts` and inside the installer.

| Font | Designed by |
| --- | --- |
| Titan One | Rodrigo Fuenzalida |
| Poppins | Indian Type Foundry |
| Space Mono | Colophon Foundry |

All music and sound effects are synthesised by this project's own scripts, so there is no
third party audio anywhere in it. [raylib](https://www.raylib.com/) is linked as a DLL and is
zlib licensed.

Every source file carries the line `made by Tangsang rai`. If you find this code somewhere
else without it, it was taken from here.
