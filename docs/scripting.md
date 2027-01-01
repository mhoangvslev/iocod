# Scripting and server

## GSC VM (`code/thirdparty/gsc`)
Vendored, then changed: object references, notify, limit options, a hook for unknown builtins, larger stack, frame and object limits. Unary minus negates, and floats turn into text with `%g` (30, 0.5); vectors still print two decimals (`tests/test_script_number.c`).
- A thread resumes in the frame its `waittill` event is delivered, and a loop that waits for the same event again also gets the others already sent. What a thread sends to itself arrives the next frame (`tests/test_gsc_notify.c`).

## Script layer (`code/game/g_scr.c`, standalone only)
- `G_Scr_Init` compiles the gametype, `_callbacksetup` and map scripts and runs them; `G_RunFrame` ticks them.
- Gametypes: dm, tdm, hq, sd, re, bel. UO's ctf, dom and bas fall back to dm.
- Callbacks: connect, spawn, disconnect, damage, killed; notifies `begin` and `menuresponse`.
- Entity, player and HUD objects. Map entity keys reach scripts, typed by `radiant/keys.txt` and, for UO, `radiant/gmi_keys.txt`.
- About 160 builtins are registered, of which about 35 are empty. An unknown builtin logs once and returns undefined.
- Script menus, script HUD and client cvars are sent to the client.

## Entities, server, bots
- `g_spawn.c` accepts CoD spawn points and class names; turrets and vehicles become static models or placeholders.
- `sv_pure 0`, port 28960 and legacy protocol 6 in standalone builds.
- Bots are off by default, and missing bot configuration is no longer fatal. `addtestclient` is empty. No CoD navigation was found.

## Gaps
- A script error stops the server.
- Empty: precaches, effects, ambient and entity sounds, objective state, score updates, weapon enable and disable, team chat, among others.
- `finishPlayerDamage` does nothing: the engine applies damage itself. Damage passes an empty weapon name.
- Objectives are stored but not sent to clients. `exitLevel` only restarts the map. `shellshock` ignores its preset.
- `cloneplayer` calls `CopyToBodyQue`, but a standalone build skips `InitBodyQue`: a likely crash.
- A debug workaround for `game["menu_team"]` is still in the code.

## Tested
`misc/load_test.py`, `mp_carentan` and `mp_foy`, no players.

## UO needs

- **Gametypes:** `ctf`, `dom` and `bas` are not recognised and run `dm`.
- **Builtins:** an earlier text match found the 66 stock UO `maps/mp` scripts calling 164 builtins, with 110 missing. That count is out of date: HUD and menu builtins are now registered. It needs re-measuring.
- **Seen on `mp_foy` `dm` with no player:** `precachevehicle`, `precacheShellshock` and `settakedamage` are missing.
- **Limits:** `mp_foy` needed more script threads and objects. With 64 player slots it also needs a larger `com_hunkMegs`.

## Respawning

The stock gametype scripts respawn their players: they show a prompt, wait for the use key (or `scr_forcerespawn`), then call `self spawn()` and give the weapons. While a script runs the engine therefore never respawns anyone itself (`g_respawn.c`); Quake's `g_forcerespawn` (20 s by default) used to, which left the player with a pistol and the prompt still on screen.
