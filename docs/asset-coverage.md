# Stock assets as entry points

Each type of stock asset is a way into a gap: list its attributes, see how retail reads them, compare with iocod, then follow the code that depends on it. Detailed findings go on the page for each subsystem.

**How this was made (2027-01-01, main `830e137`):**

- The non-picture, non-sound files of the 28 stock packs were read with scripts, and the entity and material lumps of every map.
- Retail's side comes from the tables of names in `uo_game_mp_x86.dll`, `uo_cgame_mp_x86.dll`, `uo_ui_mp_x86.dll` and the strings of `CoDUOMP.exe`. Addresses below are for the UO 1.51 files. Of the code behind those names only the footstep path was disassembled (gap 2), so elsewhere how retail uses a value is known only where a subsystem page says it was measured.
- iocod was checked by reading its source. Neither retail nor iocod was run, except `misc/scoreboard.py --no-load` for the builtin counts.

So "present" means iocod has code for it, not that it behaves like retail. A name iocod's source never mentions is a strong sign of a gap, not proof.

## Completeness by feature

A feature is done when everything retail reaches from the player's action is ported: the server's behaviour, what you see yourself, what others see, sound, effects and HUD. Trace from three lists before calling one done:

- the 211 events of retail's table (game `0x20083428`, cgame `0x30082428`) and the cgame switch that handles events 139 to 210 (`0x30023564`);
- the weapon file's asset fields (anim, sound, effect, model and icon names);
- the events of `mp/playeranim.script` (`fireweapon`, `meleeattack`, `dropweapon`, `raiseweapon`, `reload`, `jump`, `jumpbk`, `land`, `pain`).

**Basis (2027-01-02):** event and field names, the script, and iocod's source were read. Most of retail's handlers were not disassembled for this table and nothing was compared in a running game, so **yes** means iocod has it, not that it matches. **part**: some is there. **no**: nothing found. **?**: not checked. **-**: does not apply. `#n` is an open pull request that adds or fixes it.

| Action | Server | First person | Third person | Sound | Effects | HUD |
|---|---|---|---|---|---|---|
| Run, sprint | yes | part (#161) | part (#181, #184) | part: no walking or running gear rattle | - | yes |
| Crouch, prone, lean | yes | part (#161) | part (#184) | part: prone step alias unused | - | part: no stance flash |
| Jump, land, fall damage | yes | part | part: `jumpbk`, `land` to check | part: surface landing only; jump and pain sounds are Quake names | ? | ? |
| Climb a ladder | yes | ? | no climb animation | #157 | - | ? |
| Wade, swim | ? | ? | ? | part: a wading step only, other water sounds are Quake names | no | - |
| Move through foliage | - | - | - | no (`movement_foliage`) | no | - |
| Fire a weapon | yes | yes (#167) | part | part: no echo, no bullet whiz past (`whizby`) | part: own flash only, no shell ejection, tracers still Quake's | part |
| Aim down the sights | yes | yes (#154, #167) | part | - | - | part: no scope timing |
| Reload, work the bolt | part: no rechamber resume | yes | yes | #153 | no brass on rechamber | yes |
| Switch, raise, drop a weapon | yes | part: no alternate raise or drop clips | part: `raiseweapon` not played | part | - | part: no weapon or fire mode icons |
| Change fire mode | #169 | #169 | no | #169, own only | - | no |
| Deploy a light machine gun | yes | part: deploy clips unused | part | yes | - | ? |
| Use a map machine gun | yes | yes | part: the gunner is not animated | yes | yes | part: no use hint icon |
| Melee | part: box trace | yes | yes | #180 | no hit effect | - |
| Throw a grenade | yes | part | part | part: no pin pull, one bounce sound | part: no spoon or trail | no fuse or danger icon |
| Fire a rocket | yes | yes | yes | part: no flight sound | part: no trail | part |
| Explosion, shellshock | yes | #162, #164 | - | yes, #163 | yes (#177, #186) | yes |
| Bullet impact | yes | - | - | yes | part: no `_reflect` rows | - |
| Take a hit | yes | part | no pain animation | no CoD pain voice | ? | no damage direction indicator |
| Die | yes | #172 | yes (#174) | no CoD death voice or body fall | ? | part |
| Kill message | yes | - | - | - | - | part: console text only, no weapon icons |
| Pick up weapon, ammo, health | yes (#178) | yes | - | no pickup sounds | - | no pickup hint |
| Use an object | part: script methods missing | - | - | ? | - | no use hint |
| Quick chat | yes (#160) | - | no gesture or head icon (#166) | yes (#160) | - | yes (#160) |
| Find players and objectives | part | - | #166 head icons | - | - | no compass pointers |
| Plant, defuse, capture | part (effects and objective modes) | ? | ? | ? | ? | ? |
| Drive or crew a vehicle | no | no | no | no | no | no |

Who has each gap. Before starting one, check this table; a gap has one owner, and **sounds of your own and others' movement and body belong to the asset survey, whatever the animation that goes with them**:

| Gaps | Thread |
|---|---|
| Fire, reload, switch, fire mode, grenade and rocket, melee, pickups: weapon clips, sounds, bullet whiz, weapon HUD | weapon handling |
| Other players: pain, ladder, `land`, `jumpbk` and `raiseweapon` animations, turning, crossfades and speed (#181, #184), your own body in third person (#174), their tracers | third-person soldiers |
| Muzzle flashes of others, shell ejection, projectile trails, water and foliage effects, objective modes and their HUD | effects and objective modes |
| Vehicles, all columns | vehicles |
| Map machine guns | machine guns |
| Movement and body sounds (ladder #157; jump, fall, water and gear #191; foliage, pain and death voice, body fall); shellshock (#162 to #165, #198); quick chat and head icons (#160, #166); kill message icons (#214), damage direction, compass pointers, use and pickup hints (weapon pickup #193; the map machine gun's use hint icon is still missing) | asset survey |

## Gaps nobody has in hand, most serious first

| # | Gap | Retail evidence | iocod | Player notices |
|---|---|---|---|---|
| 1 | Script methods on entities: `linkto`, `setContents`, `doDamage`, `setHintString`, `setCursorHint`, `playLocalAnnouncerSound` and others (39 builtins missing, 21 empty) | method tables (game `0x2006FC58`, `0x20087C98`) | not registered | falling trees, effects that follow vehicles, announcer lines, use hints |
| 2 | Material templates `shadertypes/*.stype` (159) | `.stype` and `shadertypes/` strings in `CoDUOMP.exe` | only `identityLighting` is read (lamp shades); blend and culling are guessed from names | some models with wrong transparency or culling |
| 3 | `corona` (453 placed; `scale`, `zcutoff`, `zfadeout`) | `zcutoff`, `zfadeout` in `CoDUOMP.exe` | ignored | no lamp halos |
| 4 | Menu keywords `execOnCvarIntValue` (27 uses), `execOnCvarFloatValue` (8), `consoleFont`, `boldFont`, `extraBigFont`, `openForGameType`, `closeForGameType` | menu keyword tables (cgame `0x3008ACC0`, `0x3008B2E0`) | not parsed | some menu entries and fonts differ |
| 5 | `trigger_lookat` (64) never fires; `trigger_hurt` (74) keeps Quake 3's rules and sound | not looked at | `g_spawn.c`, `g_trigger.c` | map objectives and hazards may differ |
| 6 | Reverb `eagle/*.eal` (29) and the shock presets' room types | `eagle/%s.eal` in `CoDUOMP.exe` | not read | no room echo |
| 7 | BSP portals, occluders, AABB trees | not looked at | defined, unused | lower frame rate |

## Gaps in hand

| Area | Who | Found by this pass |
|---|---|---|
| `ctf` and `bas` run as `dm`; objective modes | game effects and objective modes | `map_restart` is not registered, and `sd`, `re`, `dom`, `ctf`, `bas` call it to start a round (reported to them) |
| `weapons/` (293 fields, game `0x200853A8`) | weapon handling | see [weapon-files.md](weapon-files.md), which lists every field |
| `vehicles/` (57 fields, game `0x20087EC4`), `script_vehicle`, vehicle methods | vehicles | iocod's source names none of the 57 fields |
| `.efx` primitives, muzzle flashes, `playfxontag`, `CameraShake` | effects | see [effects.md](effects.md) |
| `weapalt` (bound in `default_mp.cfg`) | weapon handling | #169 |
| Map machine guns (`misc_mg42`) | machine guns | usable ([map-guns.md](map-guns.md)); the gunner is not animated |
| Ladder sounds, quick chat, `.shock` presets, head icons | asset survey | #157, #160, #162 to #166 |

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

The movement and body sounds and the missing HUD pieces in the completeness table are the gaps this survey holds. Before porting any of them, read the retail code behind the event or name. The footstep aliases `step_walk_*` and `step_prone_*` looked like a gap from the tables alone, but retail makes no sound for a walking, crouched or prone player on the ground either, as iocod does.
