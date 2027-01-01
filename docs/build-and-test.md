# Build and test

## Build
CMake; project `iocod`, base game folder `main`. `BUILD_STANDALONE` is on, QVMs are off, GL1 is removed.

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -- -k 0
```

## Game data
You need your own copy of the game; never commit its files. UO is selected with `+set fs_game uo`.

## Load test

```
python misc/load_test.py --data <game data folder>
```

Loads `mp_carentan` and `mp_foy` on the dedicated server and fails on a crash, script error or too few frames. It does not cover a client or a player.

## Scoreboard
`misc/scoreboard.py` loads every map and gametype pair and counts missing builtins; see [scoreboard.md](scoreboard.md).

## Sandbox
`container/sandbox/sandbox.py` runs a client, a server or the stock game in Docker, off your desktop: scripted keys, mouse and screenshots. See [container/sandbox](../container/sandbox/README.md). It builds the Linux version only.

## Platforms
Tested on Windows only. Linux looks for CoD in the Steam path; Linux and macOS are untested.

## UO needs

- The load test covers one UO map, `mp_foy`, and by default only its default gametype. Loading every stock map is still to do.
- No test puts a player in the game.
