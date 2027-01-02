# Single player and multiplayer

Retail ships single player (SP) and multiplayer (MP) as separate programs. iocod plans to serve both from one engine and one game module. **MP is developed first**; SP starts as one mission. This page records the plan so that MP work does not close the door on SP.

## Decisions
- **One codebase, unlike retail (maintainer, 2027-01-01).** SP is treated as MP on a host: a local server with one player, with MP adding the network side. Each can then use the other's work.
- **MP first, then a thin SP slice (maintainer, 2027-01-01).** 1.0 is MP only.

## Order of work
1. **Groundwork, as part of MP. Merged:**
   - Server-side posing of multiplayer players for bullet hits ([weapons-and-damage.md](weapons-and-damage.md#bullets-against-players)). SP bodies are not posed yet.
   - Level startup without a gametype ([scripting.md](scripting.md#level-startup)).
   - The interface of the shared AI module, with no pathfinding, sight or combat behind it ([ai.md](ai.md#interface)).
2. **Once two people can play a full MP match:** one stock mission playable from start to finish, with soldiers and MP bots on the same AI core. It tests the shared AI, navigation mesh, skeletons, vehicle paths and script runtime harder than MP alone does.
3. **After that mission:** decide whether full SP joins the roadmap, from what the slice cost. Co-op has no milestone.

## How retail splits them
Read from the maintainer's retail copy (CoD and UO) on 2027-01-01, stock packs only. Counts come from text matching and file names, so treat them as approximate.

- **Programs:** separate executables (`CoDSP`/`CoDMP`, `CoDUOSP`/`CoDUOMP`) and separate game, cgame and UI libraries.
- **Maps:** MP maps are under `maps/mp/`, SP maps directly under `maps/`. There are 32 base and 17 UO BSPs outside `maps/mp/`, against 16 and 11 under it.
- **Scripts:** SP has 986 `.gsc` files (about 260,000 lines) and MP 84 (about 40,000). SP calls 316 engine builtins and MP 175; 101 are common.
- **Weapons:** `weapons/sp` has 89 files and `weapons/mp` 63, with no file name in both. All 53 pairs matched by name differ, most often in damage, movement speed, damage radius and spread.
- **Level entities:** SP maps hold AI actors and spawners (`actor_*`, up to about 230 in a map), path and cover nodes (`node_*`, about 35,000 `node_pathnode` in all) and vehicle paths (`info_vehicle_node`). None of these classes is in an MP map.

## What iocod has today
Read on 2027-01-02.

- One game source for all modes. Movement, weapons, damage, vehicles and the script VM are the parts SP would reuse.
- A map outside `maps/mp/` with its own `maps/<name>.gsc` starts without a gametype or the MP callbacks ([scripting.md](scripting.md#level-startup)).
- `training`, the first mission, loads. Its level script waits for the first player, as missions read `level.player` in their first lines.
- Of 766 stock CoD1 scripts outside `maps/mp/`, all compile except the two Stalingrad ones, which needed more than 16 MB of compile memory (the limit is now 64 MB). Files were compiled one by one, so calls between them are unchecked. UO scripts are not measured.
- UO's `bastogne1` stopped while loading with `G_Alloc: failed on allocation` (tried 2027-01-01, not since).
- The UI refuses `startSinglePlayer`. `GT_SINGLE_PLAYER` and `ui_singlePlayerActive` are left over from Quake 3 and are not CoD SP.
- `BG_ParseWeaponDef` reads `weapons/sp` before `weapons/mp` in every mode. Stock names do not collide, but a mod's could.
- Most builtins that only SP scripts call are missing. `training` and the 45 scripts it reaches call 33 missing functions and 88 missing methods (measured on CoD1, 2027-01-02, before the math functions and `getaiarray` were added). Most are AI: path nodes (`getnode`, `setgoalnode`), actor animation (`setflaggedanimknoball` and its family, `orientmode`, `trackscriptstate`) and spawning. Also objectives, `saveGame` and `getkeybinding`.
- `getaiarray`, `getspawnerarray` and `getspawnerteamarray` return empty arrays: actors and spawners placed in a map are inert points.

## Designing for both
Guidance for MP work now. It asks for no SP features.

- Put what is common in shared code, and let the mode choose rules and data: script startup, weapon folder, death and respawn, scoring.
- Do not assume that a level always has a gametype, teams or respawning.
- Do not assume that every actor or AI target is a client.
- Keep a local game with one player working without a remote connection.

## What SP would need
- AI: pathfinding, cover, sight and animation ([ai.md](ai.md)).
- The SP-only builtins, including objectives, vehicle paths and scripted animation.
- Level start without a gametype, level changes, save games and checkpoints, cinematics.
- SP menus, HUD and weapon rules.

## What co-op would need on top
- **Scripts:** stock missions assume one player. `level.player` appears about 3,100 times in 123 SP script files, so missions cannot run unchanged with several players.
- **Rules:** what happens on death instead of a failed mission, who sets off triggers, what the other players do while a scripted moment controls one of them, difficulty by player count, who saves.
- **Network:** actors and their animation sent to clients. A snapshot holds 256 entities ([networking.md](networking.md#snapshot-size)).

## Open questions
- Which mission the slice uses.
- Whether co-op comes after full SP or starts with a few adapted or new missions.
- Whether stock missions must run unmodified in SP, as stock scripts must in MP.
- How co-op adapts stock missions: script patches, or an engine rule for what `level.player` means.
