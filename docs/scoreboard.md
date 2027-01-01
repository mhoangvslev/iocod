# Parity scoreboard

This page is about the score script. The in-game scoreboard is in [client-and-hud.md](client-and-hud.md).

One command that shows how far iocod is from retail United Offensive multiplayer.

```
python misc/scoreboard.py --data <game folder> --out scoreboard.md
```

It needs Python 3.9 or newer, your own game folder (`main/` and `uo/`) and, for the load matrix, a
build with `iocod-ded` (`--build`, default `build/Release`). The game folder is only read.

The full matrix is a few hundred server starts. To narrow it:

| Option | Effect |
|---|---|
| `--no-load` | only what the source and pack files tell; seconds |
| `--maps <regex>` | load only matching `game:map`, e.g. `--maps "uo:mp_foy$"` |
| `--gametype <name>` | load only this gametype; repeat for more |
| `--jobs <n>` | servers at once |
| `--logs <folder>` | keep each load's server output |

## First run

`1a80f63`, x86_64 Linux build, stock packs, 2026-12-31:

| Measure | Result |
|---|---|
| Gametypes recognised | 6 of 9 (`ctf`, `dom`, `bas` run `dm`) |
| Stock script builtins with a body | 112 of 179 (20 empty, 47 missing) |
| Map and gametype pairs that load | 259 of 330 |
| ... and hit no unknown builtin | 184 of 330 |
| Retail measurements | 0 of 6 areas |

Of the 71 pairs that did not load, 43 ran `dm` instead. The others are `mp_bocage` (script does not
compile), `mp_depot` (script error in most gametypes) and `mp_uo_stanjel` (`_birdbush` does not compile).

Until 2027-01-01 the calls to `G_Scr_Noop*` helpers were counted as having a body, so the builtin
figure in the table above is too high.

## What it measures

- **Content:** maps, gametypes, vehicles, weapon and effect files counted in the stock packs. Other
  packs (mods, custom maps) are listed and left out, also when loading: the stock packs are linked
  into a temporary folder under `--build`.
- **Gametypes recognised:** the names `G_Scr_GetGametypeString` accepts.
- **Builtins:** engine calls in the stock multiplayer scripts and the files they reference, against
  the registrations in `g_scr.c`. *Missing* is not registered. *Empty* ignores its arguments and
  returns nothing or a constant, itself or through a `G_Scr_Noop*` helper; some of those, such as precaches, may be all a server needs.
- **Load matrix:** every map and gametype pair in the `.arena` files, loaded on the dedicated server
  with no players. A pair counts only if the server ran the requested gametype with no crash or
  script error.

## What it does not measure

- Retail is never run. No behaviour, number, picture or sound is compared with it.
- A registered builtin with a body may still be wrong or partial.
- No player joins, so player callbacks and most of each gametype do not run.
- Script entity fields and events are not counted.
- Calls are found by reading the scripts as text, so counts are close, not exact.

The retail measurement set and the capture procedure of milestone M1 are still to be written.
