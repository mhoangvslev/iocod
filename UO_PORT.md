# United Offensive on iocod: state and gaps

Baseline: `riicchhaarrd/iocod` main (9e7b9582), MSVC x64, 2026-12-31. `KILLTUBE/iocod` main does not link
(`get_yacht` and `makeSpiralCollidePatch` are called but defined nowhere).

## Since the baseline: players join and play `dm` on `mp_foy`

Dedicated server, x64. `python misc/load_test.py --data <game folder>` runs `mp_carentan` and `mp_foy`
for about 600 game frames with no player. With `--players` two server-side test clients play `dm` on
`mp_foy`: team and weapon menus, spawn, kill, killcam, respawn, score limit, intermission, map
restart, join again.

The `testclient` server command drives those clients through the same connect, menu response and
usercmd paths as a real player (`add`, `<n> menu|move|buttons|look|aim|goto|status|remove`). It runs
no client code, so it does not test menus, HUD or prediction on the client side. With `developer 1`
it prints the server commands each test client receives.

- Unimplemented builtins return undefined and are logged once. A `dm` match on `mp_foy` reports
  `viewkick`.
- A script error ends the thread it happened in, not the server.
- `notify`, `waittill` and `endon` match on object and name, and only see events raised afterwards.
- Map entity keys reach scripts, so gametypes now delete the objects of other gametypes.
- Network protocol 72: 32 bit fragment offsets, 128 KB messages.

Known gaps:

- Only `dm` on `mp_foy` has been played. Other gametypes and maps are load-tested only.
- A thread looping on `waittill` can miss a second `notify` of the same event raised in the same
  server frame.
- `ctf`, `dom` and `bas` are not recognised as gametype names and run `dm` instead.
- No killcam: `archivetime` reads 0 and no history is replayed.
- The engine applies damage before the script's damage callback, so `finishPlayerDamage` does
  nothing and scripts cannot change or refuse a hit.
- Vehicles and tree fall are largely unimplemented (`moveto`, `linkto` and others).
- `\n` and other escapes in script strings are not processed.
- Two menu responses sent in the same server frame lose the second.
- `mp_foy` with 64 client slots needs a larger `com_hunkMegs`.

## Measured (dedicated server, map load + `status` + `quit`; no frames of play, no client)

- Build: client, server, `main` game modules build. `missionpack/ui` fails to link (`Localize_*`).
- `mp_carentan` (CoD1, `dm`): initialises and quits cleanly.
- `mp_foy` (UO, `dm`): collision loads, game module starts, scripts run until
  `_shellshock_gmi::precacheShellshock`, a missing builtin. The process then crashes.

## Changes so far

- `cm_load.c`: skip terrain patches with fewer than 3 indices (`mp_foy` has one).
- `gsc/vm.c`: object pool 1<<16 -> 1<<19 (`mp_foy` ran out of object fields). A fixed pool is still
  a limit; it should grow or be an option of `gsc_create`.

## Client (windowed, x64, 1280x720)

- `mp_carentan`: renders with textures and lightmaps. Seen: tree foliage draws as solid dark shapes,
  localised strings print raw (`MPSCRIPT_CONNECTED[object]`), spectator label and timer overlap.
- `mp_foy`: does not draw on the unmodified tree. With temporary local hacks (not
  committed) and an empty `maps/mp/mp_foy.gsc` in the home folder it enters the game and draws terrain,
  trees and props from one viewpoint, then crashes within seconds on a script error in
  `_rank_gmi::CheckPlayersForRankChanges`.

What stood in the way, in order, each needing a proper fix:

1. Missing builtin `precacheShellshock` (patch: stub).
2. `_treefall_gmi` reads the entity field `spawnflags`, which is not set (worked around: empty map script).
3. Gamestate larger than `MAX_MSGLEN` 65536 (patch: 131072; 262144 overflows the stack).
4. Loopback queue of 16 packets (patch: 128; not shown to be needed on its own).
5. Fragment offset sent as a signed 16-bit value (patch: 32-bit; a protocol change).

## Builtins

The 66 stock UO `maps/mp` scripts call 164 engine builtins; iocod registers 54 of them and lacks 110
(text match against `codgsc/data/mp.json` of CoD-Remastered, so approximate).
Most used of the missing: destroy, openMenu, setClientCvar, setShader, getEntityNumber, getGuid,
delete, playLocalSound, setText, finishPlayerDamage, useButtonPressed.

## Proposed slices

1. A missing builtin is reported and returns undefined instead of crashing.
2. HUD elements, menus and client cvars (`newHudElem` family, `openMenu`, `setClientCvar`).
3. Player and weapon methods (damage, weapon slots, buttons, sounds).
4. Script entities (models, movers, triggers, linking).
5. UO features: vehicles and turrets, shellshock, sprint, binoculars, artillery.
6. CI check that loads every stock map and fails on any script error.

Stock game data is never committed.
