# Stock assets as entry points

Each type of stock asset is a way into a gap: list its attributes, see how retail uses them, compare with iocod, then follow the code that depends on it. This page is the broad first pass. Detailed findings go on the page for each subsystem.

**How this was made (2027-01-01, main `ee97741`):** the stock CoD and UO packs were listed and their text formats, BSP entity strings and binary headers read with scripts. iocod was checked by searching the source. Nothing was run, in iocod or in retail, so "not drawn" or "silent" means no code for it was found. Counts are files or uses in the stock packs.

## Gaps, most serious first

| # | Entry point | What iocod does not do | Player sees | Size | Owner |
|---|---|---|---|---|---|
| 1 | `mp/playeranim.script`, `character/`, `xmodelalias/`, `xmodel`, `xanim` | Only your own third-person body is drawn, from a local test path. `cg_players.c` asks for Quake 3 models and gives up | Other players are invisible | large | open |
| 2 | `soundaliases/` (32 CSV), `soundloadspecs/`, `sound/` | No alias loader. Script sound builtins do nothing. No MP3 decoder, and 1107 sounds are MP3 | Silence | large | open |
| 3 | `fx/*.efx` (1228), `fx/*impacts.csv` | No effect loader. `playfx`, `playfxontag` are empty; `loadfx` only returns a number | No muzzle flashes, impacts, smoke, fire or explosions | large | open |
| 4 | `default_mp.cfg` | Never run: the engine runs `default.cfg`, whose binds are the single player ones. No `+sprint`, `weapalt`, `mp_QuickMessage` or `mp_quickmap` command was found | Wrong default keys, no sprint, no alternate fire mode, no quick chat | small for the config, medium with the commands | open (`weapalt`: weapons) |
| 5 | gametype scripts, `.arena` | `ctf`, `dom`, `bas` run as `dm`. 46 builtins the stock scripts call are missing, and at least 28 more do nothing | Three of nine gametypes cannot be played | large | open |
| 6 | weapon files (`weapons/`) | Many attributes unused or hard-coded, see [weapons-and-damage.md](weapons-and-damage.md) | Weapons handle unlike retail | large | weapons |
| 7 | `vehicles/` (40), `script_vehicle`, `script_vehicle_collmap` | Vehicles are static models | No driving | large | vehicles |
| 8 | `misc_mg42` (54 placed; `weaponinfo`, `leftarc`, `rightarc`) | Can be used ([map-guns.md](map-guns.md)); gunner not animated | Other players see no gunner pose | medium | map guns |
| 9 | `.menu`, `.str` | Several menu keywords ignored, see [client-and-hud.md](client-and-hud.md) | Menu and HUD differences | medium | HUD and scoreboard |
| 10 | `shadertypes/*.stype` (159) | Not read. Most skin images are named `type@name`, and the type matches a template that gives blend, alpha test, culling and surface type. iocod guesses these from the name | Wrong transparency or culling on some models | small to medium | open |
| 11 | material surface type (`surfaceparm bark`, `metal`, `snow`, ...) | No lookup of the surface type was found | Footsteps and hits cannot differ by surface (needed by 2 and 3) | medium | with 2 and 3 |
| 12 | `trigger_lookat` (64), `trigger_damage`, `trigger_hurt` | `lookat` never fires, `damage` does not notify (a fix is in review), `hurt` keeps the Quake 3 rules | Map objectives and hazards may misbehave | small | map triggers |
| 13 | `.shock` (8), `camerashake` in effects | `shellshock` ignores its preset | Explosions do not daze | medium | open |
| 14 | shader files (912 materials) | `nextbundle` (330 uses), `requires`, `texEnvCombine`, `perlight`, `waterMap`, `cubemap` and vendor blocks ignored | Duller water, glass and detail | medium | open |
| 15 | `.sun` (37), `corona` (453 placed) | Ignored | No sun glare, flare or lamp halos | small | open |
| 16 | BSP lumps: portals, occluders, AABB trees, visibility | Not used; everything is frustum culled only | Lower frame rate | medium | open |

## Suggested pieces of work

1. **Default MP config and missing commands.** Cheapest large improvement. Sprint needs retail numbers first.
2. **Other players.** Draw and animate them from the character scripts and `playeranim.script`.
3. **Sound.** Alias CSVs, MP3 decoding, then script, weapon, footstep and ambient sounds.
4. **Effects.** `.efx` loader, then the impact tables and script effects.
5. **UO gametypes and builtins.** `ctf`, `dom`, `bas`, driven by the scripts.
6. **Mounted machine guns.**
7. **Material templates.** Read `.stype` instead of guessing from names.

Surface types (11) come before footstep sounds and impact effects.

## Every asset type

| Type | Count | State in iocod |
|---|---|---|
| `maps/*.bsp` v59 | 85 (35 multiplayer) | read; lumps 11 to 19 partly or not, 28 and 30 to 32 not (30 to 32 not identified) |
| map entities | 37416 in MP maps | see below |
| `.gsc` | 1138 | MP scripts run; builtins in row 5 |
| `weapons/` | 224 | read, unknown keys ignored |
| `vehicles/` | 40 | not read |
| `xmodel`, `xmodelparts`, `xmodelsurfs` v14 | 5133 | read: first level of detail, one bone per vertex, fullbright |
| `xanim` v14 | 4261 | read; root motion and note tracks dropped |
| `animtrees/*.atr` | 134 | not read |
| `animscripts/`, `aitype/`, `mptype/` | 239 | single player or unused by iocod |
| `character/`, `xmodelalias/` | 506 | read by the local third-person body only |
| `mp/playeranim.script` | 2 | only the jump animation is looked up. iocod also reads `mp/playeranimtypes.txt`, which the stock packs do not contain |
| `info/mp_lochit_dmgtable` | 1 | read |
| `skins/`, `textures/`, `gfx/` images | 5309 | DDS (DXT1, 3, 5), TGA, JPG read |
| `scripts/*.shader` | 55 | read, gaps in row 14 |
| `fxshaders/` | 14 | not read |
| `shadertypes/` | 159 | not read |
| `scripts/*.sun`, `*.shock` | 45 | not read |
| `env/` skies | 408 | read through sky shaders |
| `sound/` WAV | 3093 | PCM, decoder present |
| `sound/` MP3 | 1107 | no decoder |
| `soundaliases/`, `soundloadspecs/` | 50 | not read |
| `eagle/*.eal` (reverb) | 29 | not read |
| `fx/`, `lofx/` | 2203 | not read |
| `localizedstrings/` (English) | 89 | read |
| `ui/`, `ui_mp/` menus | 135 | read, some keywords ignored |
| `fonts/` | 17 | read |
| `radiant/*keys.txt` | 2 | read |
| `collmaps/*.map` | 473 | not read; used by the map compiler |
| `levelshots/` | 583 | images; loading screen not compared |
| `video/`, `cameras/` | 19 | `.bik` unsupported; single player or intro use |
| `*.cfg`, `configure*.csv`, `gl.csv` | about 110 | `default.cfg` run; the rest not |
| `*_mp_x86.dll`, `game` / `cgame` / `ui` | 6 | retail code, never loaded; the place to measure behaviour that no asset states |

## Map entities in multiplayer maps

- **Handled:** spawn points (`mp_*_spawn*`), weapon pickups (`mpweapon_*`), `misc_model` (21722), `script_model`, `script_brushmodel`, `script_origin`, `trigger_multiple`, `trigger_use`.
- **Partly:** `trigger_damage`, `trigger_hurt`, `trigger_lookat`, `script_vehicle`, `misc_mg42` (rows 7, 8, 12).
- **Ignored:** `corona`.
- **Compile time only:** `light` and the sun keys on `worldspawn`.
- **Worth checking:** `script_exploder`, `script_fxid` and `fxid` on `script_model` lead into destruction and map effects (row 3). The `wait`, `random` and `spawnflags` keys on pickups have not been compared with retail.

## Script builtin counts

The 175 builtins here are names called under `maps/mp` in both games that no script defines. The [scoreboard](scoreboard.md) counts a builtin as having a body when it calls a shared no-op helper (`G_Scr_NoopReturn0` and friends), so sound, weapon enable and team chat builtins are counted as present there.
