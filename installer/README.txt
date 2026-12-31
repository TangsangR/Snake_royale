SNAKE ROYALE — quick start
==========================
made by Tangsang rai

Single player
  Run snake_royale.exe -> pick a map -> PLAY.

Online (your PC is the host)
  1. Double-click snake_royale_server.exe  (opens UDP 7777 — allow it in Windows Firewall)
  2. Run snake_royale.exe -> PLAY ONLINE -> "Main Room" is listed -> JOIN
  3. Friends on your network point server.txt at you:  192.168.x.x:7777

Playing on a hosted VM
  1. On the VM build and run snake_royale_server (see the project README / Dockerfile)
  2. Open UDP 7777 in the provider firewall / security list
  3. In this folder copy server.txt.example -> server.txt and put your VM's ip:7777
  4. Share the whole folder (exe + dll + server.txt) with your friends

server.txt
  One line: host:port  (for example 203.0.113.10:7777). The client reads it at start-up
  and shows the address on the PLAY ONLINE button. The SNAKE_SERVER environment
  variable overrides it.

Rooms
  PLAY ONLINE opens the room browser. Main Room is open to everyone.
  CREATE ROOM hosts a private match: name, optional passcode, max players (2-32),
  bots (0-24). You are the host: START MATCH begins, KICK removes a player.

Sound
  Music and every sound effect are baked into snake_royale.exe — there is no audio
  folder to keep. One music loop per map plus the title theme. M mutes.

Fonts and licences
  The typefaces and their SIL Open Font License texts are baked into snake_royale.exe
  too, so nothing has to sit next to it. The licence texts also ship with the source.

Files
  snake_royale.exe          the game
  snake_royale_server.exe   dedicated server (UDP 7777)
  libraylib.dll             required by the game
  server.txt.example        copy to server.txt to set the online server address
