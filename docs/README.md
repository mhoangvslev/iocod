# iocod documentation

What iocod adds on top of ioquake3, one document per subsystem.

**Baseline:** ioquake3 `30912dd0` (2026-01-30). **Code read at:** `c249f66d`.
Written by reading the source. Claims are untested unless a document says otherwise; line numbers are approximate.

| Document | Covers |
|---|---|
| [maps-and-collision.md](maps-and-collision.md) | CoD BSP loading, patches, terrain |
| [rendering.md](rendering.md) | world, materials, models, animation, fonts |
| [ray-tracing-spike.md](ray-tracing-spike.md) | experiment: one map in Vulkan with ray-traced light and time of day |
| [scripting.md](scripting.md) | GSC VM, callbacks, builtins, map entities, bots |
| [movement.md](movement.md) | stances, jump, ladder, lean, falling |
| [weapons-and-damage.md](weapons-and-damage.md) | weapon files, firing, hit locations, death |
| [client-and-hud.md](client-and-hud.md) | viewmodel, characters, HUD, menus, sound |
| [networking.md](networking.md) | protocol, message limits, what is not sent |
| [build-and-test.md](build-and-test.md) | build options, game data, unit tests, load test |
| [scoreboard.md](scoreboard.md) | the command that shows the distance to retail |
| [merging.md](merging.md) | when a pull request may merge on its own |

## CoD1 and UO

Almost no code branches on the game. The differences found are data (`radiant/gmi_keys.txt`, terrain patches with no triangles in `mp_foy`, the size of its gamestate), and `+set fs_game uo` selects UO's files. So the documents are split by subsystem, and each notes game differences where they exist. A per-game folder would be nearly empty today.

## Gating

`BUILD_STANDALONE` is on by default and switches most game behaviour. Map and model formats are picked at run time from the file. Several changes are not gated at all, so they also affect a non-standalone build.

## Most serious faults found

The first three were checked in the source; the rest come from a single reading. None was reproduced at run time.

1. Melee, sights and lean buttons are bits 16 and up, but only 16 bits of `buttons` are sent ([networking.md](networking.md)).
2. The new movement fields in `playerState_t` are not sent ([networking.md](networking.md)).
3. `cloneplayer` uses the body queue, which a standalone build never creates ([scripting.md](scripting.md)).
4. Script sounds are no-ops and no sound alias loader was found ([client-and-hud.md](client-and-hud.md)).
5. `finishPlayerDamage` does nothing, so scripts cannot change damage ([scripting.md](scripting.md)).
6. Collision surfaces may be indexed out of bounds ([maps-and-collision.md](maps-and-collision.md)).

## UO needs

Each document describes the CoD1 baseline, itself incomplete, and ends with what UO still needs. UO state comes from [UO_PORT.md](../UO_PORT.md) and session tests; "unknown" and "unchecked" mean nobody has looked.

## Keeping this current

A change to a subsystem updates its document in the same pull request. When a subsystem has decisions to record, its document gains **Decisions** (with source and date) and **Open questions** sections and becomes its design authority.
