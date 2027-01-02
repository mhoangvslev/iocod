# Sound

The stock games name every sound by an **alias**. Scripts, weapon files and effects ask for `weap_kar98k_fire`, and alias files say which files that is and how to play them.

iocod loads the aliases of a map (`code/qcommon/bg_soundalias.c`, `code/client/cl_soundalias.c`) and plays them for your own weapon, footsteps and scripts. The console command `soundalias <name>` lists the rows of a loaded alias and `playalias <name>` plays one.

The retail behaviour below was read from the multiplayer executable of United Offensive (disassembly, not run), and the counts from the stock alias files.

## Files

- `soundloadspecs/mp/<map>.csv` lists the alias files the map uses, one name a line. `soundloadspecs/mp/default.csv` serves maps without one, which includes the CoD1 maps under United Offensive. Call of Duty without United Offensive ships no load specs, so iocod then reads every file in `soundaliases/`.
- `soundaliases/<file>.csv` holds the aliases. Later pk3 files replace whole files of the same name.
- The audio is below `sound/`: PCM WAV, and 1107 MP3 files.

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

## Playing

- Retail plays at 0.8 of a volume drawn from `vol_min` to `vol_max`, with a pitch drawn from its range.
- A sound in the world fades in a straight line from full at `dist_min` to silent at `dist_max`, and is not started beyond that. `local`, `music`, `announcer`, `shellshock` and `menu` have no place in the world.
- Your own weapon plays `fireSound`, `lastShotSound` for the last round, `reloadSound` or `reloadEmptySound` (a round-by-round reload plays `reloadStartSound` for the opening, which includes the first round, `reloadSound` for each further one and `reloadEndSound` for closing, as the stock game does; other players hear the opening only), `raiseSound` and `putawaySound` from its [weapon file](weapons-and-damage.md). A machine gun has no `fireSound`: its `loopFireSound` plays from the first shot until it is ready again with no next one, and then `stopFireSound` (the cool-down) plays once (`BG_LoopFireStep`). The client adds the loop after cgame's frame (`CL_WeaponLoopSound`): cgame starts each frame by clearing the looping sounds, and a loop added before it is never heard. This has not been compared with the stock game by ear.
- Another player's shot, reload and raise play `fireSound`, `reloadSound` and `raiseSound` at their position, from the weapon file of the weapon in their hand. cgame passes the weapon's name and the action to the client, which reads the file.
- Another player's machine gun loops `loopFireSound` where they fired it, from a shot until none has followed within `fireTime` plus 150 ms (for the snapshot rate), then plays `stopFireSound`. The client works this out from the shot events, so nothing is added to the network protocol. Switching, a melee or death stop it without the cool-down.
- A bolt-action weapon (`boltAction` 1) plays `rechamberSound` `fireTime` after a shot, hip or aimed, as the bolt is worked. Your own does not after the last round; another player's does, since the event does not carry the clip.

### Where this differs from the stock game
Melee sounds are in no weapon file: the stock client and server hold the alias names (read from the game code, not heard in the running game). `melee_swing_large` for weapons with `rifleBullet` and for launchers, `melee_swing_small` for the rest, when the swing begins; `melee_hit` from the victim when the blow lands on a player, and nothing on a wall. iocod's server sends the hit as it sends a script's `playSound`, where stock uses an entity event.

Picking a weapon up plays its `pickupSound`, and taking ammo from one its `ammoPickupSound`, heard by everyone from the player. A file that names none, or no raise or putaway sound, gets `weap_pickup`, `weap_ammo_pickup`, `weap_raise` or `weap_putaway`.

Pulling a grenade's pin plays `pullbackSound`, starting to cook it `us_grenade_lever`, and holding the trigger on a weapon with no rounds left `player_out_of_ammo` every 500 ms (alias names held by the stock game code).

On purpose: a reload or bolt sound stops when the reload or the bolt is interrupted, by switching weapons, a melee, death or, for a machine gun, releasing the sights. The stock game lets it play to its end (for a machine gun whose sights are released it also cancels the reload; read from the retail game code, its sound left running is inferred, not heard). A reload or bolt that runs its time is left to ring out. Sprinting does not interrupt a reload.

## MP3

`code/client/snd_codec_mp3.c` decodes with libmpg123 (LGPL 2.1), chosen by the maintainer on 2027-01-01. CMake downloads a pinned release and links it statically (`cmake/libraries/mpg123.cmake`). A sound is decoded whole unless it is ambience or music, and iocod does not stream the others: a file that decodes to more than 8 MB, or a third of the free hunk, is refused with a warning instead of ending the game. Retail streams the aliases marked `streamed`. `USE_INTERNAL_MPG123=OFF` uses the system's `libmpg123` if pkg-config finds one, and `USE_CODEC_MP3=OFF` leaves MP3 out, which is the default for Emscripten. Configuring needs network access the first time. With MSVC, the download is patched to leave out the generic ASM language, which its CMake project enables and MSVC cannot build.

## Footsteps and landings

cgame turns the footstep and fall events into `step_run_<surface>` and `land_<surface>`, from what the player stands on. Bits 20 to 24 of a material's surface flags are the surface type, read from the retail executable's table:

`bark brick carpet cloth concrete dirt flesh foliage glass grass gravel ice metal mud paper plaster rock sand snow water wood asphalt` are 1 to 22. The alias files spell the last one `asphault`, while the engine's surface table, maps and impact tables spell it `asphalt`: retail appears to ask for `..._asphalt` and find nothing, so asphalt is silent there. iocod asks every sound (footsteps, landings, bullet impacts, blasts) by the alias files' spelling, on purpose; do not "correct" it. Surfaces with no type use `dirt`, which is a guess. Terrain and curved collision patches take the type from the material their header names.

The same bits overlap Quake 3's `SURF_METALSTEPS` and `SURF_NOSTEPS`, so on CoD maps `SURF_NOSTEPS` (`clipshot` in retail) still suppresses the footstep event.

Retail on the ground makes footstep events only for a standing player who is not walking: walking, crouching and prone are silent, as here. This was read from the movement code in the retail game DLL. In water up to the waist every stance steps, as `step_prone_water`, `step_walk_water`, `step_sprint_water` or `step_run_water`. Steps also play `gear_rattle_run`, `_walk` or `_sprint`, which `cg_footsteps 0` does not mute. A sprinting player's own steps are `step_sprint_<surface>` ([movement.md](movement.md#seen-and-heard)). Not done: retail plays `step_walk_*` while the sights are coming up; surfaces with no type are silent in retail and play dirt here. Retail multiplayer plays no body fall sound: the death animations carry `bodyfall` notes, but only single player handles them.

## Loop sounds

`ent playLoopSound(alias)` puts the alias name in a `CS_SOUNDS` configstring and its index in the entity's `loopSound`, and `stopLoopSound` clears it. The entity is sent to everyone wherever they are; the client fades it by the alias's distances. Each client draws one row, volume and pitch when the loop starts and keeps them (`SA_Loop`). A name with a dot is a sound file, as movers of the engine use. Players' entities take their loop sound from the player state, so a script's loop on a player is lost.

## Explosions

A grenade or rocket that ends (`EV_MISSILE_HIT`, `MISS`, `MISS_METAL`) plays `grenade_explode_default` or `rocket_explode_default` (a weapon file with a `projExplosionSound`, such as the smoke grenade's `smokegrenade_explode`, plays that instead: the server sends it and sets the missile's `generic1`), and a bounce plays `grenade_bounce_default`. Retail picks `grenade_explode_<surface>`, with the same surface names as footsteps; the events here do not carry the surface yet.

## Script sounds

| Builtin | Sent as | Heard by |
|---|---|---|
| `ent playSound(alias)` | server command `snd "alias" entity x y z` | everyone, from where the entity was |
| `player playLocalSound(alias)` | server command `snd "alias"` to that client | that player |
| `ambientPlay(alias)`, `ambientStop()` | configstring `CS_MUSIC` | everyone, late joiners too; looped in place of music |

The client engine handles both (`code/client/cl_soundalias.c`); cgame does not see them. The alias is picked on each client, so two players may hear different variants. Retail sends an entity event with an alias index instead.

## Known gaps

- The end of another player's reload is silent, and their last round and empty reload sound like any other: the [weapon event](weapons-and-damage.md#what-other-players-are-told) does not carry the clip.
- The fade times of `ambientPlay` and `ambientStop` are ignored, its volume is `s_musicvolume` rather than the alias's, and a script sound does not follow a moving entity.
- Weapon sounds not played yet: `rechamberSound`.
- OpenAL caps the gain of a source at 1, so the loudest aliases are quieter than written. The `s_useOpenAL 0` mixer ignores pitch.
- The menus' aliases are not loaded.
- Master and slave volumes, and channels cutting each other off, are not done. Nothing was compared by ear with retail.
- Subtitles and reverb presets (`eagle/*.eal`) are not read.

## Bullet impacts
The effect files of a hit have no sound; the client plays `bullet_small_<surface>` or `bullet_large_<surface>` where each bullet lands, its own shooter included. The weapon file's `ammoType` picks the size (`smg` and `pistol` are small). The surface is the map's, with asphalt spelled `asphault` as the stock tables have it. A player hit sounds `bullet_<size>_flesh`; the one hit takes the size from `rifleBullet` instead. World impacts are not heard past 700 units. Read from the retail modules and sound tables, not compared by ear. Not done: the one hit is still drawn the flesh effect, which retail leaves out.

