// made by Tangsang rai
# SNAKE ROYALE — dedicated server image (UDP 7777).
# Build:  docker build -t snake-royale-server .
# Run:    docker run -d -p 7777:7777/udp --name snake-royale snake-royale-server
FROM debian:bookworm-slim

RUN apt-get update && apt-get install -y --no-install-recommends g++ \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY include ./include
COPY src ./src

RUN g++ -std=c++20 -O2 -Iinclude \
        src/server/main_server.cpp src/net/Server.cpp src/net/UdpSocket.cpp src/sim/World.cpp \
        -o snake_royale_server

EXPOSE 7777/udp
ENTRYPOINT ["./snake_royale_server"]
CMD ["--port", "7777", "--bots", "19"]
