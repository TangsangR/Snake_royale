// made by Tangsang rai
cmake_minimum_required(VERSION 3.20)
project(SnakeRoyale VERSION 1.0.2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SNAKE_BUILD_CLIENT "Build graphical client (requires raylib)" OFF)
option(SNAKE_BUILD_TESTS "Build headless unit tests" ON)

# Shared strict compiler warnings
add_library(snake_warnings INTERFACE)
if(MSVC)
    target_compile_options(snake_warnings INTERFACE /W4 /permissive-)
else()
    target_compile_options(snake_warnings INTERFACE -Wall -Wextra -Wpedantic -Wconversion)
endif()

# Core headless simulation library (zero rendering, zero networking dependencies)
add_library(snake_core STATIC
    src/sim/World.cpp
)
target_include_directories(snake_core PUBLIC include)
target_link_libraries(snake_core PUBLIC snake_warnings)

# Networking layer: zero-dependency UDP transport, authoritative server, game client
add_library(snake_net STATIC
    src/net/UdpSocket.cpp
    src/net/Server.cpp
    src/net/Client.cpp
)
target_link_libraries(snake_net PUBLIC snake_core)
if(WIN32)
    target_link_libraries(snake_net PUBLIC ws2_32)
endif()

# Windows: embed the app icon (assets/icon.ico) into the binary via res/icon.rc.
set(SNAKE_ICON_SRC "")
if(WIN32 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/res/icon.rc")
    set(SNAKE_ICON_SRC res/icon.rc)
endif()

# Authoritative dedicated server executable
add_executable(snake_royale_server
    src/server/main_server.cpp
    ${SNAKE_ICON_SRC}
)
target_link_libraries(snake_royale_server PRIVATE snake_net)

# Optional graphical client (pass -DSNAKE_BUILD_CLIENT=ON when raylib is installed)
if(SNAKE_BUILD_CLIENT)
    find_package(raylib CONFIG REQUIRED)
    add_executable(snake_royale
        src/client/main_client.cpp
        src/client/WindowIcon.cpp
        src/client/embedded_assets.cpp
        ${SNAKE_ICON_SRC}
    )
    target_include_directories(snake_royale PRIVATE src/client)
    target_link_libraries(snake_royale PRIVATE snake_net raylib)
endif()

# Unit tests
if(SNAKE_BUILD_TESTS)
    enable_testing()
    add_executable(snake_royale_tests
        tests/sim_tests.cpp
    )
    target_link_libraries(snake_royale_tests PRIVATE snake_core)
    add_test(NAME SimulationTests COMMAND snake_royale_tests)

    add_executable(snake_royale_net_tests
        tests/net_tests.cpp
    )
    target_link_libraries(snake_royale_net_tests PRIVATE snake_net)
    add_test(NAME NetworkingTests COMMAND snake_royale_net_tests)
endif()
