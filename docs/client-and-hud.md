# Client, HUD, menus and sound

## Shellshock

A script's `shellshock(preset, seconds)` slows the player (times in the player state) and sends that player the server command `shock <preset>`. The client reads `scripts/<preset>.shock` (`cg_shock.c`) and, while the shock lasts:

- **View:** sways on a smooth curve through random points, one every `viewKickPeriod`, up to `viewKickRadius` (a slope, so 0.05 is about 3 degrees), dying down over the last `viewKickFadeTime` seconds. Only what is drawn moves, not the aim.
- **Blur:** the last frame is drawn over the new one, under the HUD, and the result is kept for the next. A frame is down to a hundredth after `screenBlendTime` seconds, shortened over the last `screenBlendFadeTime`. The shortening follows retail; how its engine turns the time into opacity was not read.
- **Mouse:** slowed to `mouse_sensitivityscale`, coming back over the last `mouse_fadeTime` seconds.
- **Sound:** `shellshock_loop` until `soundLoopEndDelay` from the end, then `shellshock_end`.
- **Muffling:** each alias channel drops to `volume_<channel>`, over `soundFadeInTime`, and comes back over `soundFadeOutTime` starting `soundModEndDelay` from the end. It applies to sounds started during the shock and to loops, not to sounds already playing or to music.

Retail behaviour was read from its client module, not run: the view sway, the mouse scale and the sound timing follow it. Retail's random points come from a table of its own, so the exact path differs.

Not done: reverb (`soundRoomType`, `soundWetLevel`), the turn speed limits (`mouse_max*speed`), the wider weapon sway (`swayShellShockScale` in weapon files), and the preset for someone watching the player (they get `default_mp`).

## Head icons

Scripts set `self.headicon` (a shader from `precacheHeadIcon`) and `self.headiconteam` (`allies`, `axis` or `none`). The server keeps the precached names in configstrings (`CS_HEADICONS`, up to 31) and packs the player's icon and team into `entityState_t.generic1` (`bg_headicon.h`), which the CoD gametypes do not otherwise use. The client floats the icon over the player; a team's icon is shown to that team and to spectators.

As retail, the icon is a sprite of radius 6.66 drawn 18 units above the player's `Bip01 Head` bone, so it follows crouching and lying down; without that bone it is 72 above the feet (from the retail cgame's code, not yet compared side by side). Not done: retail stacks the talk, voice chat and connection icons 16 units above a head icon, and iocod does not draw those.

## Quick chat

`mp_QuickMessage` (bound to V in `default_mp.cfg`) opens `ui_mp/wm_quickmessage.menu`, whose entries open the five `quick*` script menus. A pick goes to the script as a `menuresponse` naming the menu the entry is in. The script plays the voice line and calls `sayAll` or `sayTeam` with a string key; the chat line carries it after `\x15` and each client translates it (`g_scr_say.c`, `CG_TranslateChat`).

Not done: `pingPlayer` (the sender does not flash on the compass), `mp_quickmap`, and retail's letting the mouse keep turning while the menu is up (`cl_bypassMouseInput`). How retail draws the menu and the chat line has not been compared.

These menus have no `onESC` script and their footer says "Esc. Exit", so Escape closes a menu that has number keys and no `onESC`.

## Client (`code/client`)
- **Viewmodel and weapon** (`cl_weapon_cod1.c`): animation states, sights, bob, ammo counts, and the hip fire reticle from the weapon file's `reticle*` keys.
  - The hands are the ones the character script picks with `setViewmodel`; the weapon file's `handModel` is only the fallback.
  - Reload, raise, drop and melee clips are sped up or slowed to the weapon file's times (`reloadTime`, `raiseTime` and so on), and fire and bolt clips play at their own speed, as read from the stock UO cgame. At their own speed the Gewehr 43's reload was cut short and jumped to the idle pose.
  - **A deliberate difference:** out of a reload the pose crossfades into idle over 0.1 s. The stock game switches at once (blend time 0), and some reload clips end a little off the idle pose.
  - As the sights rise the hip reticle shrinks to half size and shifts by `adsAimPitch`, over the last `adsCrosshairInFrac` of the way (`adsCrosshairOutFrac` coming down), and is gone with the sights fully up. Read from the stock UO code; the direction of the shift is inferred.
  - On the sights the mouse is slowed by the zoomed field of view over `cg_fov` (a scoped rifle at 10 of 80: 0.125), as the stock game does; it follows the zoom as the sights move. The weapon file's `adsSensitivity` is not read by the stock client either.
  - `adsUp`/`adsDown` play together with the current animation and move `tag_torso` between the hip pose and the sights, so they apply at the hip too. Where both name a bone, the pose is the mean of the two (`XAnim_EvalMixed`), a clip with no movement for it counting as zero; this is how stock's blend tree weighs them, read from its code. Firing takes the sights' fire clip only with the sights over three quarters up. Not ported: stock crosses `adsUp` and `adsDown` over half a second instead of switching between them. The Gewehr 43 is a case: its own animations also key `tag_torso`, and replacing them left the sights off centre.
  - The model sits at the camera's origin and axis; no bone places it. Read from the stock UO cgame (`CG_AddViewWeapon`), which looks up no `tag_ads`.
  - Not done: the stock game also scales the movement offsets out by twice the aim fraction, and adds its own bob and kick values on the sights. Sway is in `docs/weapons-and-damage.md`.
  - The view model has its own near plane, `r_znear_depthhack` 0.1 as in the stock game (the world keeps `r_znear` 4). With the world's, recoil on the sights brought the back of a gun past it and cut it open.
  - World and weapon are drawn at `cg_fov` (80, as in Call of Duty), zooming to the weapon's `adsZoomFov` on the sights. `cl_viewmodelFov` overrides the weapon's.
- **Third-person character**: your own body, seen with `cg_thirdPerson` or once dead, is drawn by cgame as other players are, below, with the models the server's scripts gave you.
- Reload, melee, sights, lean and stance commands; CoD console font.
- The compass turns with the map's `northyaw` key (server info `g_northYaw`). The dial is a damped spring as in the stock game (`cg_compass.c`, checked against United Offensive's cgame in `tests/test_compass.c`): it lags a turn, swings past and settles. It is rotated before it is stretched to the screen, so it keeps its shape on a wide screen; stock rotates screen pixels, which is the same at 4:3.

## Other players

The server runs the stock character scripts, so it knows what each player is made of: `setModel` for the body, `attach` for head, helmet and gear, and the weapon file's `worldModel` for the current weapon slot. It publishes this per client in the `CS_CHARACTERS` configstring (`bg_character.c`): one word per model, `<CS_MODELS index>[:<tag>]`, the body first, then `@<weapon>:<weaponClass>`.

The stock character scripts add webbing, pouches and canisters only when `g_useGear` is set (`character\_utility::useOptionalModels`). It defaults to 1: the stock game's third-person view shows that gear on a default listen server.

cgame (`cg_character.c`) poses the body with stock animations and skins every other model on that pose (`xpose.c`):

- **Empty tag** (heads, gear): each bone takes the pose of the body bone with the same name, and other bones follow their parent.
- **Named tag** (the weapon, `tag_weapon_right`): the root bone goes to that bone of the body.

The translations in a player animation are offsets from the model's bind pose, not positions: `pb_stand_alert` moves `bip01 pelvis` by about -2 in height from a bind height of 37, `pb_crouch_alert` by -22 and a prone one by -30. Taken as positions they sink the body to the waist (`XModel_OffsetPose`).

A model's pose is held in the model, so each client registers its own copy (`xmodel/name?<client>`), and each dead body another (`?<64 + entity number>`).

### Which animation

`mp/playeranim.script` (the United Offensive one replaces the Call of Duty one) names the animation for each way of moving and for events. `bg_playeranim.c` parses it: `DEFINES` sets, `STATE COMBAT` with a list per movement type, and `EVENTS`. The first block whose conditions all hold wins; conditions are separated by commas, values joined by `AND` are alternatives, and several command lines in a block are a choice. There is no `playeranimtypes` file and the weapon files have no key for it: the conditions are the weapon's name and `weaponClass`, `weapon_position` (hip or ads), `strafing`, `movetype`, and `mounted`, `vehicle` and `firing`, which never match yet.

cgame picks the movement type from the entity:

- **Stance** comes from `eFlags`. This changes what the protocol means: three bits that no CoD1 player used are `EF_CROUCHING` (was `EF_TICKING`, `0x2`), `EF_PRONE` (was `EF_KAMIKAZE`, `0x200`) and `EF_ADS` (was `EF_MOVER_STOP`, `0x400`; set while aiming or walking). The wire format is unchanged, and the server sets them (`BG_PlayerStanceFlags`).
- **Direction and speed** come from the velocity against the view yaw. Under 10 units a second is idle. A player aiming walks, otherwise runs; prone only crawls. The script never strafes a player moving backwards. The angles that split forward, back and strafe are iocod's choice, not measured.
- **Jump and land**: leaving the ground going up plays `jump` (`jumpbk` when backing up), held on its last frame until the ground, then `land` for the script's `duration`. A fall longer than 0.3 s lands too.

The server poses the same skeleton for hit detection (`docs/weapons-and-damage.md`), so none of this depends on the renderer or cgame: parsing, selection, the jump, landing and death rules (`BG_PlayerAnimTrack`, `BG_PlayerAnimPose`, `BG_PlayerAnimDeath`) are in `bg_playeranim.c`, the bone math in `qcommon/xpose.c`, and the game module builds both. The model and animation files are read in `qcommon`.

A `legs` only event leaves the torso to the movement. A torso animation (`pt_*`) keys `bip01 spine` and everything below it in the skeleton, so that subtree takes the torso pose (`XModel_MergeTorso`).

### Firing, reloading, melee and switching

`BG_PlayerAnimAction` plays the script's `fireweapon`, `reload`, `meleeattack` and `dropweapon` events over the movement (and over a jump, for the torso), choosing by the weapon and the movement at that moment. The script decides what shows: firing on the move plays nothing, a `torso` line leaves the legs running, a `both` line (a thrown grenade standing still) takes the legs too. A new action ends the one before it; the end of a reload ends only a reload.

- An action lasts the script's `duration` (automatic fire, melee), else the length of its animation. A reload plays once, cut short if the reload ends first; its length is not scaled to the weapon's reload time.
- Melee takes the block's lines in turn.
- `dropweapon` is a single pose, held for 500 ms (`PA_POSE_TIME`). `raiseweapon` is empty in the stock script.

The durations that the script leaves out, and the 500 ms, are iocod's choice and not measured against retail. The server sends `EV_FIRE_WEAPON`, `EV_RELOAD_START`, `EV_RELOAD_END`, `EV_MELEE` and `EV_CHANGE_WEAPON` (`docs/weapons-and-damage.md`). `BG_PlayerAnimEventAction` reads them for both cgame, which skips its own player's in first person, and the server's hit detection.

### Playback speed

A looping animation plays at the player's speed divided by the speed it was made for, as both retail modules (`game_mp` and `cgame_mp`, read by disassembly) do. The made-for speed is the whole distance `tag_origin` travels in the xanim's delta track, over the animation's length; nothing in the script sets it. The rate is at least 0.1 and at most 2 for animations made for more than 150 units a second, 3 under 20, and `3 - (speed - 20) / 130` between. An animation which does not travel plays at rate 1. Changing animation keeps the place in the cycle (`BG_PlayerAnimPace`). The client and the server each keep their own place, so the legs the server poses can be out of step with those drawn. A climb plays by the speed up or down alone, up to 4, as retail's does.

### Changing animation

Neither retail module plays a transition between stances in multiplayer; both crossfade (read by disassembly). A movement animation comes in over 120 ms, coming to a stop takes 250 and one standing pose to another 170; the stock script sets 100 for a jump and 50 for a landing. Going down or getting up stretches whatever changes to fill 400 ms. `BG_PlayerAnimBlend` does this for cgame and for hit detection. The animation left behind is held where it was, and a change during a crossfade starts from the animation, not from the mixed pose. Weapon actions start at once. Where the retail server advances its blend weights was not confirmed.

### Turning and aiming

The legs and the chest each swing after the view (`BG_PlayerAnimTurn`), and the bones `back_low`, `back_mid`, `back_up`, `neck` and `head` share the turn and the pitch between them (`BG_PlayerAnimBones`), with the numbers of the retail game module, read by disassembly. Standing still, the feet stay until the view is 40 degrees off; moving at an angle turns them toward it, and backing turns them away from it; a strafe has its own animation. The chest takes three tenths of that turn and three fifths of the pitch, 45 degrees at most. The server does the same for hit detection. The movement direction comes from the velocity, so nothing more is sent. How retail combines these angles with the animation's rotations was not confirmed: iocod turns each bone about its joint in model space. Not done: lean (iocod has none), the tilt of a prone body on a slope, retail's limit on how fast the bone angles change, and mounted guns.

**Ladders**: the server marks a climber with `EF_LADDER`, and the script's `climbup` and `climbdown` lists play while they are off the ground. The chest does not tilt. Retail turns the whole body to face the ladder; iocod sends no ladder direction, so the body faces the view.

### Third person camera

As the retail cgame places it, read by disassembly (`CG_ThirdPersonCamera`): 8 units above the eye, then `cg_thirdPersonRange` (120) back along half the view pitch, looking at a point 512 ahead with the pitch capped at 45 down. `cg_thirdPersonAngle` swings the camera right round the player. Leaning does not move it. Stances differ only by the eye height. Not ported: retail starts from the gun on a mounted gun, pushes the camera to the surface near water, and adds shake and weapon sway.

### Death

A dead player sees their body from behind, along the yaw toward the killer. The eyes it looks from are 8 units above the feet (`DEAD_VIEWHEIGHT`), read from the retail multiplayer game modules, which also show the follow camera and set its distance (`cg_thirdPersonRange`, 120 by default, which iocod now uses too). Retail lowers the eyes there at 180 units a second; iocod does it at once.

The server sets one of three death animation numbers and the time of death (`entityState.time2`) before `Callback_PlayerKilled`, so the body made by `cloneplayer` carries them and the stance. The animation runs from that time, so a body first seen later lies still. cgame picks the script's line from that number and the client number, using the movement the player had before the shot pushed them, and plays it once on the body (the dead player entity is hidden while a body shows the same death).

A body stays until eight newer ones have taken every place in the queue (`g_corpse.c`). That is what the retail modules do, read from `cloneplayer` in both the Call of Duty and United Offensive `game_mp`: a queue of eight, the oldest reused, and one think 250 ms later that only clears a flag. No timer removes a body. Quake 3's sinking after five seconds and gibbing of bodies are off in the standalone build.

Known gaps: pain is not played; nor are turning on the spot, turrets and vehicles. No chat icon; no shadow under players, as in retail, where `cg_shadows` is a cheat cvar that defaults to 0 (read from the retail executable and cgame; its optional blob is not ported, so `cg_shadows 1` still draws the Quake III one). Lit fullbright like other xmodels. Vertices follow one bone each (blend weights in the surface file are not used), so small seams open at the hips. Seen in the sandbox on `mp_carentan` with a test client.

## Default config and key bindings
- At startup the engine runs `default_mp.cfg` when the game data has one, else `default.cfg` (`qcommon/default_cfg.c`). In the stock data `default.cfg` holds the single player binds: F5/F9 saves, and no chat, vote or smoke, satchel and binocular keys. The retail multiplayer game runs `default_mp.cfg`, `language.cfg` (not in the stock packs), its saved `config_mp.cfg` (`uoconfig_mp.cfg` in UO), then `autoexec_mp.cfg`, as read from `CoDUOMP.exe`.
- The saved config runs after it, so settings and bindings a player already has are kept. An existing install therefore keeps the old binds until `exec_defaults` is entered in the console or the menu's reset to defaults is used, which run the same file.
- Not implemented, so their default keys do nothing: `weapalt`, `mp_QuickMessage` (V), `mp_quickmap` (G).

## HUD (`code/cgame`)
Menu-driven HUD from `ui_mp/hud.txt`, script HUD elements (up to 128), print and menu commands, lean camera, obituaries. Compass pointers are skipped.

## Use prompts
One prompt shows what `+activate` would do: a weapon or ammunition on the ground, a map machine gun, a vehicle or the Flak 88. Its icon is 40x40 at (300,325) in 640x480, or 80x40 for a long weapon, with the words centred just above it (scale 0.21, shadowed), and it fades over 100 ms when there is nothing left to use. A light machine gun at a mount surface (15 units ahead) shows "Press [key] to setup your weapon" with its own icon, and anything usable there takes its place. Read from the stock cgame, not compared on screen. Not done: the `cg_cursorHints` pulse styles (stock multiplayer uses the steady one).

## Script messages and loading screen

- The stock scripts pass a string reference and its values: `iprintln(&"MPSCRIPT_CONNECTED", self)`. A reference is `FILE_KEY`, looked up in `localizedstrings/english/file.str`; `mpscript.str` has `CONNECTED` as `%s Connected`.
- The game sends the arguments separated by `\x15`, a player as their name (`g_scr.c`); `cg_scrmsg.c` translates each and fills `%s` / `&&1`. The list of `.str` files loaded there was taken from the references in the stock gametype scripts; cgame cannot list a directory.
- Script HUD text (`settext`) is translated the same way, `[{+activate}]` naming the bound key (printable keys only; others show the command).
- Message position and size were chosen by eye, not measured against retail.
- CoD's data has neither Quake's `levelShotDetail` shader nor its menu fonts; drawing with them gave a white grid with garbled text while a map loaded. The detail layer is skipped when missing and `UI_DrawProportionalString` uses `fonts/fontImage`. The lines it writes are still Quake's and overlap the artwork; the stock loading screen has not been compared.

## HUD details

- The 2D pass runs after the viewmodel (`CG_DRAW_2D_ONLY`), so the weapon never covers the HUD.
- The client hands health, the ammo counts and the fire mode icon to `cgame` as one struct, `hudState_t` (`trap_GetHudState`). The stock drawer formats and places them.
- Before drawing a menu or the scoreboard, or giving a menu a key, the game asks the screen router whether an override takes it. Nothing registers one yet ([ui-api.md](ui-api.md)).
- The ammo counter is laid out as the retail cgame does it (`bg_ammo_hud.h`), inside the menu item's box, with the box's `y` as the text baseline: the magazine, two characters wide, from the left; `|` centred; the spare rounds against the right. A `clipOnly` weapon (grenades, Panzerfaust) shows one centred number. Both stop at 999. The numbers are in the 16 point font (`fontImage_16`), not the small one their scale would pick in a menu: in the 12 point font the `8` stands 3 pixels taller than stock's at 1280x720. The fire mode icon beside the counter is the weapon file's `modeIcon` (`hudState_t.modeIcon`). Retail also adds up the weapons of one `sharedAmmoCapName` group; iocod counts only the one in the hands.
- UO's `menudef.h` numbers the health bar, shader and tank items differently from CoD's; `fs_game uo` selects its numbers.
- Script HUD elements honour `alignX`, `alignY` and the `bigfixed` font, the match clock: the stock 30 point font (`fontImage_30`), each character centred in a 16 x 16 cell of the 640 x 480 screen, with a drop shadow.
- Not like retail yet: the reticle does not widen with movement or fire, the clock uses the console font, the health bar's colour below full health is a guess, and no weapon name shows on switching.

## Scoreboard

The scoreboard is drawn as the stock game draws it (`cg_codscoreboard.c`), over the weapon and with the HUD still up; the game sends deaths ahead of the scores and the gametype's name as `g_scriptGametype`. In team gametypes both teams show, the higher team score first (a tie keeps the order, Americans at the start), each banner with its score and average ping. Names, colours and banners are the ones the scripts set (`g_TeamName_*`, `g_TeamColor_*`, `g_ScoresBanner_*`), sent as `sbteams`; each player's `statusicon` (rank, dead, connecting) is sent as `sbicons`. A script's `sessionteam` also updates the player's configstring.

## Menus (`code/ui`)
Standalone builds use `code/ui` with `ui_mp/menus.txt`, localization (`ui_localize.c`, English only) and script menus. Several menu keywords are ignored.

- A string reference is `FILE_REFERENCE`: `MPMENU_TEAM` is `TEAM` in `localizedstrings/english/mpmenu.str`.
- CoD's `origin x y` is added to an item's `rect`; `execKey` binds the number keys of the team and weapon menus.
- Not like retail yet: script numbers show as `30.000000`, and strings printed by the server are not localised.

## Sound
Your own weapon plays its [sound aliases](sound.md). So do [script sounds](sound.md#script-sounds).

## UO needs

- **Seen on `mp_foy`:** localised strings print raw and HUD elements overlap.
- **Missing:** vehicle, binocular and artillery views; UO sounds, as all sound.
- **Unchecked:** UO's HUD and menu files.

## Missing Quake 3 media

The stock packs do not have Quake 3's `viewBloodBlend` or its mark shaders (`gfx/damage/*`). A shader that is not there is not drawn: drawn anyway it is a flat grey square, which for the damage blob 8 units from the eye covered everything but the gun and the HUD for half a second after any damage. No damage effect on screen is drawn in its place yet; the stock packs have `viewBloodBlend1` to `5`, and how retail uses them has not been looked at.

## Kill messages

The gametype scripts report a kill with `obituary(victim, attacker, weapon, meansOfDeath)`. The game picks the icon and sends `obit <victim> <attacker> <icon> <wide>`; cgame writes the killer, the icon and the dead in the game messages, and tells the killer "You killed ..." in the middle of the screen.

The icon, read from the retail cgame's obituary code (`BG_KillIcon`):

| Means of death | Icon |
|---|---|
| melee, head shot | `killIconMelee`, `killIconHeadShot` |
| falling, suicide, water | `killIconFalling`, `killIconSuicide`, `killIconDrown` |
| crushed, by a tank, by a jeep | `killIconCrush`, `killIconCrushTank`, `killIconCrushJeep` |
| artillery, binocular strike | `gfx/icons/hud@artillery`, `gfx/icons/hud@bino_owned` |
| anything else | the weapon file's `killIcon` (twice as wide with `wideKillIcon`), else `killIconDied` |

Not done: retail's exact sizes and placing, which have not been compared on screen. The engine's own `EV_OBITUARY` is no longer printed.
