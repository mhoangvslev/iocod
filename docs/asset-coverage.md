# Stock assets as entry points

Each type of stock asset is a way into a gap: list its attributes, see how retail reads them, compare with iocod, then follow the code that depends on it. Detailed findings go on the page for each subsystem.

**How this was made (2027-01-01, main `830e137`):**

- The non-picture, non-sound files of the 28 stock packs were read with scripts, and the entity and material lumps of every map.
- Retail's side comes from the tables of names in `uo_game_mp_x86.dll`, `uo_cgame_mp_x86.dll`, `uo_ui_mp_x86.dll` and the strings of `CoDUOMP.exe`. Addresses below are for the UO 1.51 files. Of the code behind those names only the footstep path was disassembled (gap 2), so elsewhere how retail uses a value is known only where a subsystem page says it was measured.
- iocod was checked by reading its source. Neither retail nor iocod was run, except `misc/scoreboard.py --no-load` for the builtin counts.

So "present" means iocod has code for it, not that it behaves like retail. A name iocod's source never mentions is a strong sign of a gap, not proof.

## Gaps nobody has in hand, most serious first

| # | Gap | Retail evidence | iocod | Player notices |
|---|---|---|---|---|
| 1 | Mounted machine guns: `misc_mg42` (54 placed; `weaponinfo`, `leftarc`, `rightarc`, `bottomarc`) | `HINT_MG42`, event `EV_FIRE_WEAPON_MG42`, stance `MG42` | can be used ([map-guns.md](map-guns.md)); the gunner is not animated | other players see no gunner pose |
| 2 | Ladder climbing sounds, and the quieter walking step while leaning | `PM_Footsteps` (game `0x2000B960`) steps by climbing speed on a ladder; `0x20009970` picks the walk sound when leaning | no sound on ladders; leaning players sound like runners | an enemy on a ladder cannot be heard |
| 3 | Head icons: `self.headicon`, `headiconteam`, `precacheHeadIcon` | client fields (game `0x2006F750`), `iHeadIcon` and `iHeadIconTeam` network fields (`CoDUOMP.exe`) | the builtin does nothing and the fields are not read | no icons over team mates or chatting players. **Needs a protocol change** |
| 4 | Quick messages: `mp_QuickMessage`, `mp_quickmap`, `sayteam`, `pingplayer` | command table (cgame `0x3008ADB8`) | commands missing, both builtins empty | the quick chat keys do nothing |
| 5 | Shellshock presets `scripts/*.shock` (8, 27 keys) | cvar table (cgame `0x30085DC0`): screen blur, view kick, sound muffling, volumes, mouse slowdown | `shellshock` ignores the preset name and only slows movement | explosions do not daze |
| 6 | Script methods on entities: `linkto`, `setContents`, `doDamage`, `setHintString`, `setCursorHint`, `playLocalAnnouncerSound` and others (39 builtins missing, 21 empty) | method tables (game `0x2006FC58`, `0x20087C98`) | not registered | falling trees, effects that follow vehicles, announcer lines, use hints |
| 7 | Material templates `shadertypes/*.stype` (159) | `.stype` and `shadertypes/` strings in `CoDUOMP.exe` | only `identityLighting` is read (lamp shades); blend and culling are guessed from names | some models with wrong transparency or culling |
| 8 | `corona` (453 placed; `scale`, `zcutoff`, `zfadeout`) | `zcutoff`, `zfadeout` in `CoDUOMP.exe` | ignored | no lamp halos |
| 9 | Menu keywords `execOnCvarIntValue` (27 uses), `execOnCvarFloatValue` (8), `consoleFont`, `boldFont`, `extraBigFont`, `openForGameType`, `closeForGameType` | menu keyword tables (cgame `0x3008ACC0`, `0x3008B2E0`) | not parsed | some menu entries and fonts differ |
| 10 | `trigger_lookat` (64) never fires; `trigger_hurt` (74) keeps Quake 3's rules and sound | not looked at | `g_spawn.c`, `g_trigger.c` | map objectives and hazards may differ |
| 11 | Reverb `eagle/*.eal` (29) and the shock presets' room types | `eagle/%s.eal` in `CoDUOMP.exe` | not read | no room echo |
| 12 | BSP portals, occluders, AABB trees | not looked at | defined, unused | lower frame rate |

## Gaps in hand

| Area | Who | Found by this pass |
|---|---|---|
| `ctf` and `bas` run as `dm`; objective modes | game effects and objective modes | `map_restart` is not registered, and `sd`, `re`, `dom`, `ctf`, `bas` call it to start a round (reported to them) |
| `weapons/` (293 fields, game `0x200853A8`) | weapon handling | see [weapon-files.md](weapon-files.md), which lists every field |
| `vehicles/` (57 fields, game `0x20087EC4`), `script_vehicle`, vehicle methods | vehicles | iocod's source names none of the 57 fields |
| `.efx` primitives, muzzle flashes, `playfxontag`, `CameraShake` | effects | see [effects.md](effects.md) |
| `weapalt` (bound in `default_mp.cfg`) | weapon handling | no such command |

## Every asset type

| Type | Files | Attributes stock files use | State | Basis |
|---|---|---|---|---|
| `weapons/` | 152 | backslash key and value | partly, see above | read |
| `vehicles/` | 39 | as above | missing | read |
| map entities | 35 MP maps | 36 classnames used more than once or by scripts | gaps 1, 8, 10; `lightingPrecalc`, `overbrightShift`, `script_*` are for the compiler or scripts: not needed in the engine | read |
| map materials | per map | surface type (bits 20 to 24) and content flags | surface type used by steps and impacts; other flags not checked | read |
| `.gsc` | 1235 | 178 builtins called in MP | 118 have a body, 21 empty, 39 missing | scoreboard, source only |
| `soundaliases/` | 27 | 18 columns | all parsed but `subtitle` (single player); `masterslave` parsed, no use found | read |
| `soundloadspecs/` | 18 | alias file list | present | read |
| `sound/` | 4200 | WAV and MP3 | present, see [sound.md](sound.md) | read |
| `fx/`, `lofx/` | 2198 | 30 keys, all parsed | partly drawn | read |
| `fx/*impacts.csv` | 2 | type, surface, effect | present | read |
| `scripts/*.shader`, `fxshaders/` | 68 | about 200 keyword forms | present; not done: `deformvertexes flap` (19), `nolightscale` (46), vendor combiner blocks (not needed) | read |
| `shadertypes/` | 159 | 18 stage keywords | only `identityLighting` read (gap 7) | read |
| `scripts/*.sun` | 37 | 20 `r_sun*` keys | present | read |
| `scripts/*.shock` | 8 | 28 `cg_shock_*` keys | missing (gap 5) | read |
| `.menu`, `.str` | 185, 127 | about 100 keywords | present but gap 9 | read |
| `default_mp.cfg` | 1 | binds and cvars | run; `weapalt`, `mp_QuickMessage`, `mp_quickmap` have no command | read |
| `configure*.csv`, `gl.csv`, player `.cfg` files | about 120 | hardware settings, developers' binds | not needed | read |
| `mp/*.arena` | 9 | map, longname, gametype | present | read |
| `mp/playeranim.script`, `character/`, `xmodelalias/`, `mptype/` | | | present, see [client-and-hud.md](client-and-hud.md) | read |
| `animtrees/` | 131 | animation names | not needed: animations load by name | read |
| `animscripts/`, `aitype/`, `cameras/`, `radiant/`, `video/` | | | single player or editor: not needed | read |
| `xmodel`, `xanim` | 5133, 4215 | geometry, note tracks | partly: one level of detail; not checked again here | not checked |
| images, fonts | | DDS, TGA, JPG | present | read |
| `eagle/*.eal` | 29 | reverb | missing (gap 11) | read |
| `info/mp_lochit_dmgtable` | 1 | damage by body part | present | read |
| `localizedstrings/` | 87 | strings | present | read |

Server settings are a further entry point: retail's game module registers about 130 cvars (game `0x20086A5C`), among them per kind vote switches (`g_allowVote*`), timeouts (`g_timeout*`) and `g_weaponAmmoPools`, which iocod does not mention.

## Next

Gaps 2 and 4 are small and need no protocol change, except the leaning step, which needs a walking footstep event. Gap 1 is large enough to be its own piece of work. Gap 3 changes the network protocol. Before porting any of them, read the retail code that uses the names above. The footstep aliases `step_walk_*` and `step_prone_*` looked like a gap from the tables alone, but retail makes no sound for a walking, crouched or prone player on the ground either, as iocod does.
