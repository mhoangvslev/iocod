# Client, HUD, menus and sound

## Client (`code/client`)
- **Viewmodel and weapon** (`cl_weapon_cod1.c`): animation states, sights, bob, crosshair, ammo.
- **Third-person character** (`cl_character_cod1.c`): a local test path, drawn only with `cg_thirdPerson`. Other players have no CoD model.
- Reload, melee, sights, lean and stance commands; CoD console font.

## HUD (`code/cgame`)
Menu-driven HUD from `ui_mp/hud.txt`, script HUD elements (up to 128), print and menu commands, lean camera, obituaries. Compass pointers and the cursor hint are skipped.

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
