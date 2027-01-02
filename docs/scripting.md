# Scripting and server

## GSC VM (`code/thirdparty/libgsc`)
A submodule of [our fork of gsc](https://github.com/mhoangvslev/gsc), changed from upstream: object references, notify, limit options, a hook for unknown builtins, larger stack, frame and object limits. Unary minus negates, and floats turn into text with `%g` (30, 0.5); vectors still print two decimals (`tests/test_script_number.c`).
- A thread resumes in the frame its `waittill` event is delivered, and a loop that waits for the same event again also gets the others already sent. What a thread sends to itself arrives the next frame (`tests/test_gsc_notify.c`).
- `thread f()` runs the new thread up to its first wait before the caller goes on, as retail scripts expect (`tests/test_gsc_notify.c`).
- `(int)x` truncates and `(float)x` converts, as the UO Domination script needs (`tests/test_script_number.c`).
- String literals turn `\n`, `\t`, `\"` and `\\` into the character; other backslashes stay as written. Not compared with retail.

## Script layer (`code/game/g_scr.c`, standalone only)
- `G_Scr_Init` compiles a level's scripts and runs them; `G_RunFrame` ticks them. Which scripts is decided by `G_ScrPlanStartup` (`code/game/g_scr_startup.c`, `tests/test_scr_startup.c`), below. The map's `main` runs first, then the gametype's, then `CodeCallback_StartGameType`. The order matters: the gametype deletes the entities of other gametypes, and some map scripts copy those first (`mp_foy` leaves the wrecked base assault bunkers in every other gametype).
- `setmodel` on a script entity sets the model the clients draw. A `script_model` is also solid by its model's collision triangles ([maps-and-collision.md](maps-and-collision.md)).
- Gametypes: dm, tdm, hq, sd, re, bel and UO's dom (`g_scr_startup.c`). Anything else runs dm, including UO's ctf and bas for now.
- A server run from the game client shares the `g_gametype` cvar with it, so the client game leaves the cvar alone there (`cg_gametype.c`). On a remote server it sets the cvar to a number for the menus, as Quake III did.
- A `wait` ends in the server frame that completes its time: `wait 0.05` is one frame at 20 frames a second. It used to take two frames more, which made a 5 second bomb plant take 15 (`tests/test_script_wait.c`).
- `!` also takes a decimal (`!0.0` is true). The stock `orientToNormal` needs it when a Search and Destroy bomb is planted (`tests/test_script_not.c`).
- `endon` holds until the function that declared it returns. Stock scripts need this: `stopwatch_delete` ends and notifies on the same name, and without the scope its caller, such as the round restart of Base Assault, died at its next wait (`tests/test_script_endon.c`).
- Callbacks: connect, spawn, disconnect, damage, killed; notifies `begin`, `menuresponse` and `trigger` (below).
- The `testclient` server command drives server-side players through the same connect, menu response and usercmd paths as a real one (`add`, `<n> menu|move|buttons|weapon|look|aim|goto|walk|status|remove`). No client code runs. With `developer 1` it prints the server commands each receives.
- Entity, player and HUD objects. Map entity keys reach scripts, typed by `radiant/keys.txt` and, for UO, `radiant/gmi_keys.txt`.
- About 160 builtins are registered, of which about 35 are empty. An unknown builtin logs once and returns undefined.
- Script menus, script HUD and client cvars are sent to the client. `setClientCvar` can set only the cvars on a safe list (see below).

## Level startup

| Level | When | Runs | Players |
|---|---|---|---|
| Gametype | any map not matched below | the gametype, `_callbacksetup` and `maps/mp/<map>.gsc` | spectators until the script spawns them |
| Level script | the BSP is not under `maps/mp/`, there is no `maps/mp/<map>.gsc` and there is a `maps/<map>.gsc` | `maps/<map>.gsc` only; no `CodeCallback_*`, and `g_scriptGametype` is empty | spawned by the engine |

- The server's `mapname` keeps the `mp/` of a multiplayer map, which is how the two are told apart.
- `G_Scr_IsActive` means scripts are running; `G_Scr_HasGametype` means a gametype also owns spawning and respawning. Use the second for anything a gametype takes over from the engine.
- A level script's `main` is held until the first player is in (`G_Scr_HoldLevelMain`), because missions read `level.player` in their first lines. On a server with no player it does not run; `testclient` brings one in.
- Level scripts are for single player ([single-player.md](single-player.md)). What a mission still misses is listed there; it is not measured how retail single player calls into its scripts beyond the map script.

## Syntax and math builtins

- The script engine (our fork, `code/thirdparty/libgsc`) takes `do { } while ( );`, treats `in` as an ordinary name, and lets a parameter be named twice (the later argument wins). Stock CoD1 mission scripts use all three (`tests/test_gsc_syntax.c`).
- `sin`, `cos` and `asin` work in degrees. They, `vectordot`, `anglestoright`, `anglestoup`, `randomfloatrange`, `getaiarray`, `getspawnerarray` and `getspawnerteamarray` are in `code/game/g_scr_math.c` (`tests/test_scr_builtins.c`).

## Moving entities

- `moveto`, `rotateto`, `rotatepitch`, `rotateyaw`, `rotateroll` (an amount to turn by), `rotatevelocity` and `movegravity` work on entities other than players, and notify `movedone` or `rotatedone` when they arrive (`code/game/g_scr_mover.c`, tests in `tests/test_script_mover.c`).
- The optional speed up and slow down times give a trapezoid speed: even acceleration, steady, even deceleration. Retail's curve has not been measured.
- The server places the entity each frame and clients interpolate. Nothing blocks a move, players standing on a mover are not carried, and `movegravity` does not collide. Gravity is 800.
- In the sandbox on `mp_foy`, moves ended at their targets and notified on time. Server positions only were checked, not what a client draws.

## Triggers
- `trigger_multiple` and `trigger_once` raise `trigger` on the trigger, with the player, when walked into. They keep the Quake 3 `wait` (0.5 s unless the map says otherwise); retail's rate has not been measured.
- `trigger_use` is an unseen volume that raises `trigger` on the use key, within 128 units of its origin and roughly faced.
- CoD's spawnflags are not read as Quake 3 team filters, which had kept the `mp_hurtgen` minefields from ever firing.
- `trigger_damage` raises `trigger` when damaged, and no longer hurts whoever touches it. Its spawnflags ignore damage types (1 pistol, 2 rifle, 4 projectile, 8 explosion, 16 splash, 32 melee, 64 flame, 256 everything else, which includes the `radiusDamage` builtin). `threshold` is the weakest hit that counts, `accumulate` the damage needed in all, `wait` (1 s by default) and `random` the time before it can fire again. Rules are in `g_damage_trigger.c`; the keys and flags follow the game's entity definitions.
- Bullets and melee are tested against the volume's box. An explosion reaches it without a line of sight, since the volume wraps the thing it stands for. Neither has been measured on retail.
- `other` is the attacker when that is a player, and undefined otherwise.
- A deleted entity still answers `.origin` with where it was. `mp_foy` needs it: one thread deletes the bell tower's trigger before another reads its position.
- A rocket damages every `trigger_damage` volume it flies through, as a projectile hit, since no trace reports those volumes. This is what brings down the `mp_foy` bell tower, which ignores small arms and splash damage. Grenades that bounce through a volume do not set it off. Neither has been measured on retail.
- Not raised: `trigger_hurt` and `trigger_lookat`.

## Player damage
- `G_Damage` computes the hit location, then calls `CodeCallback_PlayerDamage` through `gsc_call_now`, which runs it up to its first `wait` before returning. The script applies the damage with `finishPlayerDamage`, changed or not, or blocks it by not calling it. It may apply it to another player (reflected friendly fire).
- `finishPlayerDamage` calls `G_ApplyDamage`: health, death, pain and the hurt fields.
- Without a damage callback, or if it hits a script error before applying, the engine applies the damage itself, with its own friendly fire rule.
- Suicide and telefrags skip the callback.
- The script gets the `iDFLAGS_*` values of `_callbacksetup.gsc`, not the engine's `DAMAGE_*` bits.

## Entities, server, bots
- `g_spawn.c` accepts CoD spawn points and class names; turrets and vehicles become static models or placeholders.
- `sv_pure 0`, port 28960 and legacy protocol 6 in standalone builds.
- Bots are off by default, and missing bot configuration is no longer fatal. `addtestclient` is empty. No CoD navigation was found.

## Gaps
- A script error ends the thread it happened in; outside a thread it stops the process (`vm_error` in `gsc/vm.c`).
- Empty: precaches, effects, ambient and entity sounds, objective state, score updates, weapon enable and disable, team chat, among others.
- Damage passes the weapon the attacker holds, not the one that did the damage (a grenade may name the rifle).
- The killed callback runs on the next script frame, after the damage callback has finished, so the stock damage log also records the killing hit as a hit on a live player.
- Deaths are counted by the gametype script (`self.deaths++` in its killed callback), not by the engine. A server with no gametype script counts none.
- Objectives are stored but not sent to clients. `exitLevel` only restarts the map. `shellshock` shows part of its preset, see [client-and-hud.md](client-and-hud.md#shellshock).
- A debug workaround for `game["menu_team"]` is still in the code.

## Tested
`misc/load_test.py`, `mp_carentan` and `mp_foy`. With `--players`, a two-client dm match on `mp_foy`, including that shots do nothing during a ceasefire (the stock damage callback drops them). With `--triggers`, the `trigger` notify from a `trigger_multiple` and a `trigger_use` on `mp_carentan` and a minefield on `mp_hurtgen`.

## UO needs

- **Gametypes:** `dom` starts and players respawn; capturing has not been tried. Two UO modes do not play yet:
  - `ctf` failed without `map_restart(true)`: `level.roundstarttime` was never set and the first respawn failed. The builtin exists now (see Rounds); `ctf` has not been tried since.
  - `bas` also needs it, and killed players never respawn: `Respawn()` waits for a `respawn_<team>` notification that does not reach it. Cause unknown.
- **Builtins:** an earlier text match found the 66 stock UO `maps/mp` scripts calling 164 builtins, with 110 missing. That count is out of date: HUD and menu builtins are now registered. It needs re-measuring.
- **Seen on `mp_foy` `dm` with no player:** `precachevehicle`, `precacheShellshock` and `settakedamage` are missing.
- **Limits:** `mp_foy` needed more script threads and objects. With 64 player slots it also needs a larger `com_hunkMegs`.

## Rounds

`map_restart(true)` restarts the map and keeps `game[]` and each player's `pers[]`; `map_restart(false)` and `maprestart()` keep neither. The restart reloads the game module, so `G_Scr_Shutdown` writes the two to `script_persist.dat` in the game folder and the next `G_Scr_Init` reads it once (`g_scr_persist.c`). `game[]` is back before any script runs, `pers[]` before the player's `CodeCallback_PlayerConnect`. Numbers, strings, vectors and arrays are kept, entities, HUD elements and functions are not, and all of it has to fit in 64 KB.

## Respawning

The stock gametype scripts respawn their players: they show a prompt, wait for the use key (or `scr_forcerespawn`), then call `self spawn()` and give the weapons. While a script runs the engine therefore never respawns anyone itself (`g_respawn.c`); Quake's `g_forcerespawn` (20 s by default) used to, which left the player with a pistol and the prompt still on screen.

A script's `self spawn(origin, angles)`, like the `setviewpos` command, puts the player down standing still (`g_place.c`). Only map teleporters throw the player forward.

## Which settings a server may change

`self setClientCvar(name, value)` reaches the player as the server command `scr_setcvar`. The client applies it only for the names listed in `serverCvars` (`code/cgame/cg_scrcvar.c`), compared without case; anything else is refused with a console warning.

The list is every name the stock gametype scripts pass (all `.gsc` files in the retail `main` and `uo` packs, searched for `setClientCvar`; each passes a literal name):

| Cvar | Used for |
|---|---|
| `cg_hudcompassMaxRange` | compass range |
| `cg_objectiveText` | objective text |
| `cl_stance` | forcing a player up where prone is not allowed |
| `g_scriptMainMenu` | menu that Escape opens |
| `g_scriptQuickMap` | quick map menu |
| `scr_showweapontab` | showing the weapon tab |
| `ui_weapontab` | weapon tab in the menus |

To add one: find the script that needs it, check that a hostile server setting it could not harm the player (no file, network, password, name or input settings), add it to the list and to the tests in `tests/test_scr_cvar.c`, and say why here. Mod scripts that set other cvars get the warning.

The Quake 3 engine has a second path, the `systeminfo` configstring. It is limited the same way (`code/client/cl_systeminfo.c`, tests in `tests/test_systeminfo.c`) to what the engine and game send: `fs_game`, `g_synchronousClients`, `pmove_fixed`, `pmove_msec`, `sv_cheats`, `sv_pakNames`, `sv_paks`, `sv_pure`, `sv_referencedPakNames`, `sv_referencedPaks`, `sv_serverid`, `sv_voipProtocol` and `timescale`. A new `CVAR_SYSTEMINFO` cvar in the game must be added there or clients ignore it.
