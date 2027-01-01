# Client, HUD, menus and sound

## Client (`code/client`)
- **Viewmodel and weapon** (`cl_weapon_cod1.c`): animation states, sights, bob, ammo counts, and the hip fire reticle from the weapon file's `reticle*` keys.
  - The hands are the ones the character script picks with `setViewmodel`; the weapon file's `handModel` is only the fallback.
  - `adsUp`/`adsDown` are layered over the current animation and move `tag_torso` between the hip pose and the sights, so they apply at the hip too.
  - World and weapon are drawn at `cg_fov` (80, as in Call of Duty), zooming to the weapon's `adsZoomFov` on the sights. `cl_viewmodelFov` overrides the weapon's.
- **Third-person character** (`cl_character_cod1.c`): a local test path, drawn only with `cg_thirdPerson`. Other players have no CoD model.
- Reload, melee, sights, lean and stance commands; CoD console font.
- The compass turns with the map's `northyaw` key (server info `g_northYaw`). The dial is a damped spring as in the stock game (`cg_compass.c`, checked against United Offensive's cgame in `tests/test_compass.c`): it lags a turn, swings past and settles. It is rotated before it is stretched to the screen, so it keeps its shape on a wide screen; stock rotates screen pixels, which is the same at 4:3.

## HUD (`code/cgame`)
Menu-driven HUD from `ui_mp/hud.txt`, script HUD elements (up to 128), print and menu commands, lean camera, obituaries. Compass pointers and the cursor hint are skipped.

## Script messages and loading screen

- The stock scripts pass a string reference and its values: `iprintln(&"MPSCRIPT_CONNECTED", self)`. A reference is `FILE_KEY`, looked up in `localizedstrings/english/file.str`; `mpscript.str` has `CONNECTED` as `%s Connected`.
- The game sends the arguments separated by `\x15`, a player as their name (`g_scr.c`); `cg_scrmsg.c` translates each and fills `%s` / `&&1`. The list of `.str` files loaded there was taken from the references in the stock gametype scripts; cgame cannot list a directory.
- Script HUD text (`settext`) is translated the same way, `[{+activate}]` naming the bound key (printable keys only; others show the command).
- Message position and size were chosen by eye, not measured against retail.
- CoD's data has neither Quake's `levelShotDetail` shader nor its menu fonts; drawing with them gave a white grid with garbled text while a map loaded. The detail layer is skipped when missing and `UI_DrawProportionalString` uses `fonts/fontImage`. The lines it writes are still Quake's and overlap the artwork; the stock loading screen has not been compared.

## HUD details

- The 2D pass runs after the viewmodel (`CG_DRAW_2D_ONLY`), so the weapon never covers the HUD.
- The ammo counts reach the HUD menu through the `cg_weaponClip` and `cg_weaponReserve` cvars.
- UO's `menudef.h` numbers the health bar, shader and tank items differently from CoD's; `fs_game uo` selects its numbers.
- Script HUD elements honour `alignX`, `alignY` and the `bigfixed` font (match clock).
- Not like retail yet: the reticle does not widen with movement or fire, the clock uses the console font, the health bar's colour below full health is a guess, and no weapon name shows on switching.

## Scoreboard

The scoreboard is drawn as the stock game draws it (`cg_codscoreboard.c`), over the weapon and with the HUD still up; the game sends deaths ahead of the scores and the gametype's name as `g_scriptGametype`. In team gametypes both teams show, the higher team score first (a tie keeps the order, Americans at the start), each banner with its score and average ping. Names, colours and banners are the ones the scripts set (`g_TeamName_*`, `g_TeamColor_*`, `g_ScoresBanner_*`), sent as `sbteams`; each player's `statusicon` (rank, dead, connecting) is sent as `sbicons`. A script's `sessionteam` also updates the player's configstring.

## Menus (`code/ui`)
Standalone builds use `code/ui` with `ui_mp/menus.txt`, localization (`ui_localize.c`, English only) and script menus. Several menu keywords are ignored.

- A string reference is `FILE_REFERENCE`: `MPMENU_TEAM` is `TEAM` in `localizedstrings/english/mpmenu.str`.
- CoD's `origin x y` is added to an item's `rect`; `execKey` binds the number keys of the team and weapon menus.
- Not like retail yet: script numbers show as `30.000000`, and strings printed by the server are not localised.

## Sound
Essentially absent: script sounds are no-ops, and no sound alias loader or weapon sounds were found. The one engine change is a silent fallback for a missing default sound.

## UO needs

- **Seen on `mp_foy`:** localised strings print raw and HUD elements overlap.
- **Missing:** vehicle, binocular and artillery views; UO sounds, as all sound.
- **Unchecked:** UO's HUD and menu files.
