# Single player and multiplayer

Retail ships single player (SP) and multiplayer (MP) as separate programs. iocod plans to serve both from one engine and one game module. **Only MP is being developed.** This page records the plan so that MP work does not close the door on SP.

## Decisions
- **One codebase, unlike retail (maintainer, 2027-01-01).** SP is treated as MP on a host: a local server with one player, with MP adding the network side. Each can then use the other's work.
- **Current scope is MP only (maintainer, 2027-01-01).** SP and co-op have no milestone, and 1.0 does not include them.

## How retail splits them
Read from the maintainer's retail copy (CoD and UO) on 2027-01-01, stock packs only. Counts come from text matching and file names, so treat them as approximate.

- **Programs:** separate executables (`CoDSP`/`CoDMP`, `CoDUOSP`/`CoDUOMP`) and separate game, cgame and UI libraries.
- **Maps:** MP maps are under `maps/mp/`, SP maps directly under `maps/`. There are 32 base and 17 UO BSPs outside `maps/mp/`, against 16 and 11 under it.
- **Scripts:** SP has 986 `.gsc` files (about 260,000 lines) and MP 84 (about 40,000). SP calls 316 engine builtins and MP 175; 101 are common.
- **Weapons:** `weapons/sp` has 89 files and `weapons/mp` 63, with no file name in both. All 53 pairs matched by name differ, most often in damage, movement speed, damage radius and spread.
- **Level entities:** SP maps hold AI actors and spawners (`actor_*`, up to about 230 in a map), path and cover nodes (`node_*`, about 35,000 `node_pathnode` in all) and vehicle paths (`info_vehicle_node`). None of these classes is in an MP map.

## What iocod has today
Read at `b43943c`.

- One game source for all modes. Movement, weapons, damage, vehicles and the script VM are the parts SP would reuse.
- `G_Scr_Init` falls back to `maps/<name>.gsc` when `maps/mp/<name>.gsc` is missing, but still starts a gametype and the MP callbacks. No SP map has been run.
- The UI refuses `startSinglePlayer`. `GT_SINGLE_PLAYER` and `ui_singlePlayerActive` are left over from Quake 3 and are not CoD SP.
- `BG_ParseWeaponDef` reads `weapons/sp` before `weapons/mp` in every mode. Stock names do not collide, but a mod's could.
- Of the 215 builtins that only SP scripts call, about 10 are registered.

## Designing for both
Guidance for MP work now. It asks for no SP code.

- Put what is common in shared code, and let the mode choose rules and data: script startup, weapon folder, death and respawn, scoring.
- Do not assume that a level always has a gametype, teams or respawning.
- Do not assume that every actor or AI target is a client.
- Keep a local game with one player working without a remote connection.

## What SP would need
- AI: pathfinding on the map's nodes, cover, sight, and `animscripts` driving animation trees.
- The SP-only builtins, including objectives, vehicle paths and scripted animation.
- Level start without a gametype, level changes, save games and checkpoints, cinematics.
- SP menus, HUD and weapon rules.

## What co-op would need on top
- **Scripts:** stock missions assume one player. `level.player` appears about 3,100 times in 123 SP script files, so missions cannot run unchanged with several players.
- **Rules:** what happens on death instead of a failed mission, who sets off triggers, what the other players do while a scripted moment controls one of them, difficulty by player count, who saves.
- **Network:** actors and their animation sent to clients. A snapshot holds 256 entities ([networking.md](networking.md#snapshot-size)).

## Open questions
- When SP starts, and whether it comes before co-op or co-op starts with a few adapted or new missions.
- Whether stock missions must run unmodified in SP, as stock scripts must in MP.
- How co-op adapts stock missions: script patches, or an engine rule for what `level.player` means.
