# Sound

The stock games name every sound by an **alias**. Scripts, weapon files and effects ask for `weap_kar98k_fire`, and alias files say which files that is and how to play them.

iocod loads the aliases of a map (`code/qcommon/bg_soundalias.c`, `code/client/cl_soundalias.c`). It does not play them yet. The console command `soundalias <name>` lists the rows of a loaded alias.

The retail behaviour below was read from the multiplayer executable of United Offensive (disassembly, not run), and the counts from the stock alias files.

## Files

- `soundloadspecs/mp/<map>.csv` lists the alias files the map uses, one name a line. `soundloadspecs/mp/default.csv` serves maps without one, which includes the CoD1 maps under United Offensive. Call of Duty without United Offensive ships no load specs, so iocod then reads every file in `soundaliases/`.
- `soundaliases/<file>.csv` holds the aliases. Later pk3 files replace whole files of the same name.
- The audio is below `sound/`: PCM WAV, and 1107 MP3 files for which there is no decoder yet.

A map uses about 2500 rows.

## Alias files

Comma separated, with `"` quoting. A row that starts with `#` or has an empty first field is a comment. The first other row names the columns; `name` and `file` must be among them, the order is free, unknown columns are ignored, and an empty field keeps the default.

| Column | Meaning | Default |
|---|---|---|
| `name` | alias, case does not matter | required |
| `sequence` | tells the rows of one alias apart | 0 |
| `file` | path below `sound/` | required |
| `vol_min`, `vol_max` | volume range, may exceed 1 | 1; `vol_max` follows `vol_min` |
| `pitch_min`, `pitch_max` | speed range | 1; `pitch_max` follows `pitch_min` |
| `dist_min` | full volume within this many units | 120 |
| `dist_max` | not started beyond this | five times `dist_min` (the comments in the stock files say "any distance"; the code does not) |
| `lod_min`, `lod_max` | the row is for a listener in `[lod_min, lod_max)`, such as a distant gunshot | any |
| `channel` | `auto`, `menu`, `weapon`, `voice`, `item`, `body`, `local`, `music`, `announcer`, `shellshock` | `auto` |
| `type` | `streamed` or `loaded` | loaded |
| `loop` | `looping` or `nonlooping` | nonlooping |
| `probability` | weight when picking a row | 1 |
| `masterslave` | `master`, or the volume to stay under while a master sound plays | neither |
| `loadspec` | which maps use the row, see below | all |
| `subtitle` | text for the line (not read by iocod yet) | none |

### loadspec

A list of words. It is matched with the map name (`mp_foy`, or `menu` in the menus) and with the game directory the map's BSP comes from (`main` or `uo`).

- A list with the map name includes the row.
- `game_uo` or `game_main` includes it for maps of that game.
- `all_mp` includes it; `all_sp` does not.
- `menu` rows are the only ones loaded for the menus.
- A list that starts with `!` is the reverse: `! airfield game_uo` is every map except `airfield` and UO's.

### Several rows

Rows with one name are variants. Two with the same name and sequence count once: the one from the alias file whose name sorts last wins.

Each play picks one row among those in range of the listener, weighted by `probability`. With three or more in range, the row played last is not played again.

## Known gaps

- Nothing plays the aliases: weapons, footsteps, script calls, ambience and music come next.
- The menus' aliases are not loaded.
- MP3 files cannot be decoded. The decoder will be libmpg123 (LGPL 2.1), decided by the maintainer on 2027-01-01.
- Volume fall-off, master and slave volumes and what each channel does are not measured yet.
- Subtitles and reverb presets (`eagle/*.eal`) are not read.
