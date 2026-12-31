#!/usr/bin/env bash
# made by Tangsang rai
# One-shot build for SNAKE ROYALE using the MSYS2/MinGW g++ toolchain.
# (CMake works too — see CMakeLists.txt. This script is handy when cmake isn't installed.)
#
#   ./build.sh            # tests + server
#   ./build.sh client     # also build the raylib client
#   ./build.sh run        # build everything, then run the test suites
#   ./build.sh dist       # copy the built exe + assets into dist/
#   ./build.sh installer  # dist + Inno Setup -> dist/SnakeRoyale-Setup-<version>.exe
#
# Objects are cached in .build/obj and rebuilt only when their source (or a header) is
# newer, so editing one file recompiles one file instead of the whole game.

set -euo pipefail
cd "$(dirname "$0")"

CXX="${CXX:-g++}"
OUT=".build"
OBJ="$OUT/obj"
mkdir -p "$OUT" "$OBJ"

FLAGS=(-std=c++20 -O2 -Iinclude)
NET_SRC=(src/net/UdpSocket.cpp src/net/Server.cpp src/net/Client.cpp)
SIM_SRC=(src/sim/World.cpp)

raylib_inc="${RAYLIB_INCLUDE:-/c/msys64/ucrt64/include}"
raylib_lib="${RAYLIB_LIB:-/c/msys64/ucrt64/lib}"

WIN_LIBS=()
# -static on Windows: bake libgcc / libstdc++ / libwinpthread INTO the exe. Without it the
# shipped binaries need those three MinGW DLLs next to them, which no normal Windows PC has
# (they only exist on a machine with MSYS2 installed) -> "libgcc_s_seh-1.dll was not found".
STATIC_LIBS=()
case "${OSTYPE:-unknown}" in
    msys*|cygwin*|win*) WIN_LIBS=(-lws2_32); STATIC_LIBS=(-static) ;;
esac

# Fail loudly if a shipped exe still drags in a MinGW runtime DLL.
check_no_mingw_deps() {
    command -v objdump >/dev/null 2>&1 || return 0
    local bad
    bad=$(objdump -p "$1" | grep -i 'DLL Name' \
          | grep -Ei 'libgcc|libstdc\+\+|libwinpthread' || true)
    if [ -n "$bad" ]; then
        echo "!! $1 still imports a MinGW runtime DLL:" >&2
        echo "$bad" >&2
        exit 1
    fi
}

# Windows only: compile the .rc so the exe carries the app icon (and looks right in Explorer).
ICON_OBJ=()
build_icon() {
    case "${OSTYPE:-unknown}" in
        msys*|cygwin*|win*)
            if command -v windres >/dev/null 2>&1 && [ -f res/icon.rc ]; then
                windres res/icon.rc -O coff -o "$OUT/icon.o" && ICON_OBJ=("$OUT/icon.o")
            fi
            ;;
    esac
}

# --- incremental object cache ---------------------------------------------------------
objpath() { echo "$OBJ/$(basename "${1%.*}").o"; }

# True when the cached object is missing, older than its source, or older than any header.
needs_compile() {
    local src="$1" o
    o="$(objpath "$src")"
    [ -f "$o" ] || return 0
    [ "$src" -nt "$o" ] && return 0
    [ -n "$(find include src -name '*.hpp' -newer "$o" -print -quit 2>/dev/null)" ] && return 0
    return 1
}

compile() { # compile <source> [extra compiler flags...]
    local src="$1"; shift
    if needs_compile "$src"; then
        echo "  cc $src"
        "$CXX" "${FLAGS[@]}" "$@" -c "$src" -o "$(objpath "$src")"
    fi
}

objs() { # objs <sources...> -> prints the object paths
    local out=() s
    for s in "$@"; do out+=("$(objpath "$s")"); done
    echo "${out[@]}"
}

build_core() {
    compile tests/sim_tests.cpp
    compile src/sim/World.cpp
    echo "==> snake_royale_tests"
    "$CXX" "${FLAGS[@]}" $(objs tests/sim_tests.cpp "${SIM_SRC[@]}") -o "$OUT/snake_royale_tests.exe"

    compile tests/net_tests.cpp
    for s in "${NET_SRC[@]}"; do compile "$s"; done
    echo "==> snake_royale_net_tests"
    "$CXX" "${FLAGS[@]}" $(objs tests/net_tests.cpp "${NET_SRC[@]}" "${SIM_SRC[@]}") "${WIN_LIBS[@]}" \
        -o "$OUT/snake_royale_net_tests.exe"

    compile src/server/main_server.cpp
    echo "==> snake_royale_server"
    "$CXX" "${FLAGS[@]}" "${STATIC_LIBS[@]}" $(objs src/server/main_server.cpp "${NET_SRC[@]}" "${SIM_SRC[@]}") \
        "${WIN_LIBS[@]}" "${ICON_OBJ[@]:-}" -o "$OUT/snake_royale_server.exe"
    check_no_mingw_deps "$OUT/snake_royale_server.exe"
}

build_client() {
    echo "==> snake_royale (raylib)"
    # -mwindows: GUI subsystem, so Windows does not pop a console window behind the game.
    # The server stays a console app (that console is its log).
    for s in src/client/main_client.cpp src/client/WindowIcon.cpp src/client/embedded_assets.cpp; do
        compile "$s" -I"$raylib_inc"
    done
    # -l:libraylib.dll.a keeps raylib as the one DLL we ship even under -static (a plain
    # -lraylib would pick libraylib.a and pull the whole renderer into the exe).
    "$CXX" "${FLAGS[@]}" -mwindows "${STATIC_LIBS[@]}" \
        $(objs src/client/main_client.cpp src/client/WindowIcon.cpp src/client/embedded_assets.cpp \
                "${NET_SRC[@]}" "${SIM_SRC[@]}") \
        -L"$raylib_lib" -l:libraylib.dll.a -lopengl32 -lgdi32 -lwinmm "${WIN_LIBS[@]}" \
        "${ICON_OBJ[@]:-}" -o "$OUT/snake_royale.exe"
    check_no_mingw_deps "$OUT/snake_royale.exe"
    # raylib's DLL and the bundled fonts must sit next to the executable on Windows.
    # Audio is baked into the exe (tools/embed_assets.py) — no assets/audio copy needed.
    cp -f "$raylib_lib/../bin/libraylib.dll" "$OUT/" 2>/dev/null || true
    mkdir -p "$OUT/assets/fonts"
    cp -f assets/fonts/*.ttf "$OUT/assets/fonts/" 2>/dev/null || true
    cp -f assets/icon.png "$OUT/assets/" 2>/dev/null || true
}

# Refreshes dist/ (the folder that gets handed to players) from .build/.
# The sounds and the type family are baked into the exe (tools/embed_assets.py), so the only
# asset files that ship are the fonts' OFL licence texts — they must travel with the fonts.
sync_dist() {
    mkdir -p dist/assets/fonts
    rm -rf dist/assets/audio
    rm -f dist/assets/fonts/*.ttf dist/assets/icon.png dist/coil_profile.cfg
    cp -f .build/snake_royale.exe .build/snake_royale_server.exe .build/libraylib.dll dist/
    cp -f assets/fonts/OFL-*.txt dist/assets/fonts/
    cp -f installer/README.txt dist/README.txt
    echo "==> dist/ synced from .build/"
}

# Windows installer (Inno Setup). ISCC must be on PATH or found in its default location.
make_installer() {
    local iscc
    iscc="${ISCC:-}"
    if [ -z "$iscc" ]; then
        for c in "$(command -v ISCC.exe 2>/dev/null || true)" \
                 "$LOCALAPPDATA/Programs/Inno Setup 6/ISCC.exe" \
                 "/c/Program Files (x86)/Inno Setup 6/ISCC.exe"; do
            [ -n "$c" ] && [ -x "$c" ] && iscc="$c" && break
        done
    fi
    if [ -z "$iscc" ] || [ ! -x "$iscc" ]; then
        echo "ISCC.exe (Inno Setup 6) not found — install it or set ISCC=/path/to/ISCC.exe" >&2
        exit 1
    fi
    sync_dist
    echo "==> SnakeRoyale-Setup.exe"
    MSYS2_ARG_CONV_EXCL="*" "$iscc" /Q "installer/snake_royale.iss"
    echo "==> dist/SnakeRoyale-Setup-*.exe"
}

build_icon
case "${1:-}" in
    dist) sync_dist ;;
    installer) make_installer ;;
    run)
        build_core
        build_client
        "$OUT/snake_royale_tests.exe"
        "$OUT/snake_royale_net_tests.exe"
        ;;
    client|all)
        build_core
        build_client
        ;;
    *)
        build_core
        ;;
esac

echo "Done. Binaries in $OUT/"
