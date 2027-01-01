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

- The 2D pass runs after the viewmodel (`CG_DRAW_2D_ONLY`), so the weapon never covers the HUD.
- The ammo counts reach the HUD menu through the `cg_weaponClip` and `cg_weaponReserve` cvars.
- UO's `menudef.h` numbers the health bar, shader and tank items differently from CoD's; `fs_game uo` selects its numbers.
- Script HUD elements honour `alignX`, `alignY` and the `bigfixed` font (match clock).
- Not like retail yet: the reticle does not widen with movement or fire, the clock uses the console font, the health bar's colour below full health is a guess, and no weapon name shows on switching.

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
