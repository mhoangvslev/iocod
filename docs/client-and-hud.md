# Client, HUD, menus and sound

## Client (`code/client`)
- **Viewmodel and weapon** (`cl_weapon_cod1.c`): animation states, sights, bob, ammo counts, and the hip fire reticle from the weapon file's `reticle*` keys.
- **Third-person character** (`cl_character_cod1.c`): a local test path, drawn only with `cg_thirdPerson`. Other players have no CoD model.
- Reload, melee, sights, lean and stance commands; CoD console font.

## HUD (`code/cgame`)
Menu-driven HUD from `ui_mp/hud.txt`, script HUD elements (up to 128), print and menu commands, lean camera, obituaries. Compass pointers and the cursor hint are skipped.

- The 2D pass runs after the viewmodel (`CG_DRAW_2D_ONLY`), so the weapon never covers the HUD.
- The ammo counts reach the HUD menu through the `cg_weaponClip` and `cg_weaponReserve` cvars.
- UO's `menudef.h` numbers the health bar, shader and tank items differently from CoD's; `fs_game uo` selects its numbers.
- Script HUD elements honour `alignX`, `alignY` and the `bigfixed` font (match clock).
- Not like retail yet: the reticle does not widen with movement or fire, the clock uses the console font, the health bar's colour below full health is a guess, and no weapon name shows on switching.

## Menus (`code/ui`)
Standalone builds use `code/ui` with `ui_mp/menus.txt`, localization (`ui_localize.c`, English only) and script menus. Several menu keywords are ignored. Some strings show raw.

## Sound
Essentially absent: script sounds are no-ops, and no sound alias loader or weapon sounds were found. The one engine change is a silent fallback for a missing default sound.

## UO needs

- **Seen on `mp_foy`:** localised strings print raw and HUD elements overlap.
- **Missing:** vehicle, binocular and artillery views; UO sounds, as all sound.
- **Unchecked:** UO's HUD and menu files.
