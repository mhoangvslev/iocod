# Build and test

## Build
CMake; project `iocod`, base game folder `main`. `BUILD_STANDALONE` is on, QVMs are off, GL1 is removed.

```
git submodule update --init
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -- -k 0
```

The build and the tests download libmpg123 the first time; see [sound.md](sound.md#mp3).

A 32-bit Linux build needs `gcc-multilib`, 32-bit SDL2 and `-DCMAKE_C_FLAGS="-m32 -msse -msse2"`. libmpg123's assembly files get the same C flags (`cmake/libraries/mpg123.cmake`). That build runs in CI only on `main`, so try it by hand after changing how a dependency is built.

## Third-party code
Libraries under `code/thirdparty/` are git submodules, each pinned to an upstream release (`libgsc` to a commit in [our fork](https://github.com/mhoangvslev/gsc)): zlib, ogg, vorbis, opus, opusfile, the script engine `libgsc`, and the headers of SDL2, curl and OpenAL Soft. Clone with `git clone --recurse-submodules --shallow-submodules`. In an existing clone, and in every new worktree, run `git submodule update --init` after pulling or switching to a commit that has `.gitmodules`; run it again whenever a pin moves. Configuring stops with that command if a folder is empty.

A branch from before the submodules keeps its own copies in versioned folders such as `zlib-1.3.1`, so switching to it still works; the submodule folders stay behind as untracked files. Merge `main` into it to move it over. Do not edit files inside a submodule, except `libgsc`: commit and push there to the fork, then commit the new pin here.

The build compiles only part of each upstream tree. The folders and left-out files are listed in `cmake/libraries/*.cmake`; check them when moving a pin. `ogg/config_types.h`, which libogg's own build would write, is generated into the build folder.

Still kept in the repository:
- `jpeg-9f`: its author publishes release archives, not a git repository.
- `libs`: prebuilt SDL2 binaries for Windows and macOS. Keep them on the same version as the `SDL2` submodule.

`misc/update-libs.sh` refreshes `jpeg` and the SDL2 binaries. To move a library, check out the new release tag in its submodule and commit the new pin.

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
`container/sandbox/sandbox.py` runs a client, a server or the stock game in Docker, off your desktop: scripted keys, mouse and screenshots. See [container/sandbox](../container/sandbox/README.md). It builds the Linux version only. For parity work, its `parity.py` compares the stock game and iocod on screen, layer by layer.

## Platforms
Tested on Windows only. Linux looks for CoD in the Steam path; Linux and macOS are untested.

Pull requests build only Linux and Windows MSVC, which also run the unit tests. Windows MinGW, Linux with system libraries, Emscripten, FreeBSD and OpenBSD build after the merge, on `main` and on tags; on a pull request they show as skipped, which GitHub counts as passed for a required check. A break on one of them therefore shows only after the merge, as a failed run on `main`. A newer push to `main` cancels the run before it, so the break may have come from any merge since the last run that finished.

CI does not build for macOS, and releases have no `.dmg`: the job is commented out in `.github/workflows/build.yml` because macOS runners left jobs queued for a long time. A stand-in job that is always skipped keeps the required `macOS` check passing.

## UO needs

- The load test covers one UO map, `mp_foy`, and by default only its default gametype. Loading every stock map is still to do.
- No test runs a client in the game.
