# Build and test

## Build
CMake; project `iocod`, base game folder `main`. `BUILD_STANDALONE` is on, QVMs are off, GL1 is removed.

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -- -k 0
```

The build and the tests download libmpg123 the first time; see [sound.md](sound.md#mp3).

## Game data
You need your own copy of the game; never commit its files. UO is selected with `+set fs_game uo`.

Retail installs name the folder `Main`. Game folders are matched whatever their capitalisation, and the exact spelling wins where both exist, so Linux can point `fs_basepath` straight at an install. Only the game folder is matched this way; file names inside it are not.

## Unit tests
`tests/` builds on its own and needs no game data. CI runs it in the Linux and Windows MSVC jobs.

```
cmake -S tests -B build-tests
cmake --build build-tests --config Release
ctest --test-dir build-tests -C Release --output-on-failure
```

A new test is a `tests/test_<name>.c` and its own `tests/cases/<name>.cmake` holding `iocod_test(<name> <sources>)` and any settings for `test_<name>`. Do not add it to `tests/CMakeLists.txt`: branches that append to that list conflict with each other. The older tests are still listed there. Tests of the Python tools (`tests/test_testmap.py`) run from the same `ctest` when Python 3 is found. What may merge without the owner is in [merging.md](merging.md).

## Load test

```
python misc/load_test.py --data <game data folder>
python misc/load_test.py --data <game data folder> --triggers
python misc/load_test.py --data <game data folder> --vehicles
```

Loads `mp_carentan` and `mp_foy` on the dedicated server and fails on a crash, script error or too few frames. It does not cover a client. With `--players`, two server-side test clients also play a `dm` match (spawn, kill, respawn, score limit, map restart).

## Scoreboard
`misc/scoreboard.py` loads every map and gametype pair and counts missing builtins; see [scoreboard.md](scoreboard.md).

## Test maps
`misc/testmap.py` writes and compiles small maps to run in retail and iocod; see [test-maps.md](test-maps.md).

## Sandbox
`container/sandbox/sandbox.py` runs a client, a server or the stock game in Docker, off your desktop: scripted keys, mouse and screenshots. See [container/sandbox](../container/sandbox/README.md). It builds the Linux version only.

## Platforms
Tested on Windows only. Linux looks for CoD in the Steam path; Linux and macOS are untested.

Pull requests build only Linux and Windows MSVC, which also run the unit tests. Windows MinGW, Linux with system libraries, Emscripten, FreeBSD and OpenBSD build after the merge, on `main` and on tags; on a pull request they show as skipped, which GitHub counts as passed for a required check. A break on one of them therefore shows only after the merge, as a failed run on `main`. A newer push to `main` cancels the run before it, so the break may have come from any merge since the last run that finished.

CI does not build for macOS, and releases have no `.dmg`: the job is commented out in `.github/workflows/build.yml` because macOS runners left jobs queued for a long time. A stand-in job that is always skipped keeps the required `macOS` check passing.

## UO needs

- The load test covers one UO map, `mp_foy`, and by default only its default gametype. Loading every stock map is still to do.
- No test runs a client in the game.
