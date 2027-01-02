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
| [stairs-and-view-bob.md](stairs-and-view-bob.md) | retail stair smoothing, walk bob and weapon swing, and how they were found |
| [spawning.md](spawning.md) | spawn points and `placeSpawnpoint` |
| [weapons-and-damage.md](weapons-and-damage.md) | weapon files, firing, hit locations, death |
| [map-guns.md](map-guns.md) | the machine guns fixed to maps |
| [weapon-actions.md](weapon-actions.md) | what stock does for each weapon action, and what iocod lacks |
| [effects.md](effects.md) | effect files |
| [weather.md](weather.md) | snow that comes and goes in a running map |
| [weapon-files.md](weapon-files.md) | every weapon file attribute: parsed, used, read by the stock game |
| [client-and-hud.md](client-and-hud.md) | viewmodel, characters, HUD, menus, sound |
| [vehicles.md](vehicles.md) | UO vehicle definitions, what retail does with each key, what iocod lacks |
| [sound.md](sound.md) | sound alias files, which rows a map uses, how a row is picked |
| [networking.md](networking.md) | protocol, message limits, what is not sent |
| [build-and-test.md](build-and-test.md) | build options, game data, unit tests, load test |
| [scoreboard.md](scoreboard.md) | the command that shows the distance to retail |
| [test-maps.md](test-maps.md) | small maps for comparing with retail; map format and compiler |
| [asset-coverage.md](asset-coverage.md) | every stock asset type, what iocod reads, ranked gaps |
| [single-player.md](single-player.md) | how retail splits SP and MP, and the plan to share one codebase |
| [ai.md](ai.md) | plan for shared bot and soldier AI, navigation mesh and one skeleton |
| [ui-api.md](ui-api.md) | one API for the stock menus and any other UI, and what of it exists |
| [merging.md](merging.md) | when a pull request may merge on its own |

## CoD1 and UO

Almost no code branches on the game. The differences found are data (`radiant/gmi_keys.txt`, terrain patches with no triangles in `mp_foy`, the size of its gamestate), and `+set fs_game uo` selects UO's files. So the documents are split by subsystem, and each notes game differences where they exist. A per-game folder would be nearly empty today.

## Gating

`BUILD_STANDALONE` is on by default and switches most game behaviour. Map and model formats are picked at run time from the file. Several changes are not gated at all, so they also affect a non-standalone build.

## Most serious faults found

These come from a single reading of the source and were not reproduced at run time.

1. Other players' weapons are silent ([sound.md](sound.md)).
2. Collision surfaces may be indexed out of bounds ([maps-and-collision.md](maps-and-collision.md)).

## UO needs

Each document describes the CoD1 baseline, itself incomplete, and ends with what UO still needs. UO state comes from [UO_PORT.md](../UO_PORT.md) and session tests; "unknown" and "unchecked" mean nobody has looked.

## Decisions

Made by the maintainer.

- **Retail is the reference (2027-01-01).** Behaviour and numbers come from the maintainer's own retail copy of the game. Code and values are not taken from opencod1.
- **Jolt physics (2026-12-31):** players, vehicles and projectiles will use it; see [movement.md](movement.md#decisions).
- **One codebase for single player and multiplayer (2027-01-01)**, unlike retail; multiplayer comes first, then one single player mission ([single-player.md](single-player.md)).
- **One AI module and one skeleton (2027-01-01)** for both modes ([ai.md](ai.md)).
- **Retail network compatibility** is not a goal ([networking.md](networking.md)).

## Keeping this current

A change to a subsystem updates its document in the same pull request, and a pull request with nothing to document says so in one line. Write down what the code alone does not show: how retail behaves and how that was measured, file formats, design choices and known gaps. The repository is public, so no game data, retail tool files or local paths. When a subsystem has decisions to record, its document gains **Decisions** (with source and date) and **Open questions** sections and becomes its design authority.
