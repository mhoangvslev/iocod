# Machine guns on maps

`misc_mg42` and `misc_turret` are machine guns fixed to a map. The stock multiplayer maps place 54, all `misc_mg42`: 44 standing, 9 prone and 1 crouched.

## How retail behaves
Read from the stock UO game and client modules and the stock assets. Nothing was watched in the running game.

**Map keys.** `weaponinfo` (required), `leftarc`, `rightarc`, `toparc`, `bottomarc` and `damage` (each defaults to the weapon file's), `health` (100). Arcs are degrees from the way the gun was placed. `yawconvergencetime` is not read. No gametype removes the guns.

**Weapon file** (`weapons/mp/mg42_bipod_stand_mp` and friends, `weaponClass turret`): `stance` (`stand`, `duck`, `prone`), the four arcs, `damage` with its falloff, `fireTime`, `fireHeat`, `cooldownRate`, `loopFireSound`, `stopFireSound`, `worldFlashEffect`, `viewFlashEffect`, `reticleCenter` and its size, `useHintString`, `animHorRotateInc`, `killIcon`. Spread, turn speeds, accuracy and convergence do not apply to a player.

**Getting on.** Use within 128 units of the eye, looking at the gun's `tag_aim` (dot at least 0.76) with nothing in the way, on the ground, behind the gun, and not while cooking a grenade. There is no team check. The use key again gets off, back to where and how the player stood. Damage alone does not; death does. The held weapon is not changed.

**On the gun.** No movement, jumping, stance change, weapon, grenade or melee. The view stops at the arcs and the gun follows it at once. The camera is the gun's `tag_player`, at a field of view of 55 degrees, with no view model, and shakes back along the gun by up to half a unit while firing. In third person (`cg_thirdperson 1`) you see yourself posed on the gun, and the camera starts from `tag_player` where it would start from your eye, as in retail; without that a prone gunner's camera sits in their own backpack. Which camera applies is `CG_GunCamera` (`cg_guncamera.c`, `tests/test_guncamera.c`).

**Firing.** Bullets start on the line of sight, as far out as `tag_flash`, with no spread and no limit of ammunition. Each adds `fireHeat`; `cooldownRate` comes off every 50 ms. At 1 the gun is overheated and fires again at 0.5: about 5 seconds of fire and 2.5 of waiting for the MG42. The heat stays with the gun. Kills and damage name the gun's weapon.

**Where bullets are seen to hit.** Retail has two lines. The server's bullet, which does the damage, starts high (18.9 units up on the `mp_foy` standing gun) and passes over the ground: on that gun it ends about 4200 units out. The client draws the impact from a trace of its own, from `tag_flash` (13.2 up) along `tag_flash`, 10000 units long, which on the same gun at level aim ends 350 to 590 units out in the snow. Seen end on, those impacts are the dark column at the crosshair. Measured on retail from its own traces, standing and prone guns, level, left, right, up and down. iocod traces the second line on the server (`g_turret_impact.c`) and draws no world impact at the first. Not ported: retail's line moves up to about 0.65 degrees with the fire clip's motion of `tag_flash`; iocod's follows the gun's aim. Hits on players are drawn where the damage is done. Tracers and whiz-by follow the same second line, from `tag_flash`.

**Empty gun.** It swings back at 200 degrees a second and tilts muzzle up, in 3 degree steps, until the butt rests on something.

**Script.** `getturretheat`, `getturretoverheating`, `setleftarc`, `setrightarc`, `setbottomarc`, `useby`; notifies `activated`, `deactivated`, `overheating`, `damage`, `death`. The overheating bar is drawn by `maps/mp/_turret_gmi.gsc`, and only updated while `isalive()` is true for the gun, so the gun has health.

**The gun's own clips** are the weapon file's `idleAnim` and `fireAnim` (`standMG42gun_aim_foward` and `_fire_foward`, spelled so; prone guns use the `_forward_medium` pair). The fire clip, a 6 frame loop at 30 fps, plays while the gun fires; otherwise, and always for your own gun in first person, the idle one. Only the clips' rotations are used: they key `tag_flash` some 13 units from where the model has it, which put the muzzle flash behind the muzzle. Retail's flash jitter of about half a unit from those keys is not done, nor is its 0.1 s blend at each switch.

**Damage.** Retail's `G_Damage` takes no health from `misc_mg42` or `misc_turret`, so nothing breaks one. No multiplayer script calls `setleftarc`, `setrightarc`, `setbottomarc` or `useby`.

**Overheating** also plays a sound at the gun (`mg_overheat_vehicle`: the client picks by entity type, and a map gun's falls on that side).

**Camera shake.** Each of the gunner's shots runs the `CameraShake` of `_global_hmg_v.efx` (`intensity 4`, `radius 1000`, `life 25 35`). The client takes 0.05 of the intensity, fades it over the life and with distance, keeps four, and turns the strongest into up to 0.8 units of jitter and a sine swing of 18, 16 and 10 degrees (pitch, yaw, roll) per unit of strength: about 0.7 degrees for the MG42.

**Gunner.** `playeranim.script` condition `mounted mg42` plays `standMG42_aim` or `_fire` (also crouched) or `proneMG42_aim` or `_fire`. Each is a node of `animtrees/multiplayer.atr` blending clips `pb_{stand|prone}MG42gunner_{aim|fire}_{column}_{row}`: rows 15up, level, 15down; columns 45right to 45left in 15s standing, 40right to 40left in 20s prone. The engine numbers a node's children from the last line of the file. The clips are mixed between two columns, by the gun's yaw, and two rows, by how high the gunner's feet are against `tag_weapon`. The server puts the gunner at `tag_weapon` plus the root (delta) movement of the clips, and the body faces the gun's yaw plus the clips' delta yaw.

## iocod
- `bg_turret.c` holds what server and client share: the arcs, who may get on, and heat. The state travels in four player stats, so pmove predicts the gunner and the network protocol is unchanged.
- `g_turret.c` runs the guns. Their muzzle effects are registered at spawn, in the same list as the scripts' `loadfx`, so that list is cleared before the map's entities spawn and not when the scripts start, or a gun's flash handle comes to name a map effect. `cg_turret.c` draws them, posed by turning `tag_aim`, and does the camera, crosshair and hint. `CS_TURRETS` tells the client each gun's weapon and arcs.
- `bg_gunner.c` picks the gunner's four clips and their weights. The clip names are fixed in it; `multiplayer.atr` is not read. The server uses them to place the gunner and for hit tests, cgame to draw the body, both from the gun's entity, so nothing more is sent. The gunner's own weapon is not drawn, as in retail.

## Not done
- The icon in the use hint, and the gun's kill icon (no weapon icons are drawn).
- The gunner's death on a gun is the usual one, and there is no blend into or out of the gunner pose.
- The 0.1 s blend between the gun's clips, tracers (retail draws them for the MG42; the bullet tracer code covers them when it lands), and bullets going through things.
- `setleftarc`, `setrightarc`, `setbottomarc`, `useby` and the `damage` notify.
- The gun is not solid.
