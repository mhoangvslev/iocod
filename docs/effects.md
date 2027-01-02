# Effects

Retail's muzzle flashes, impacts, smoke, fire and explosions are described by `.efx` text files under `fx/`. `code/qcommon/bg_efx.c` reads them (`BG_ParseEfx`, tests in `tests/test_efx.c`). Script effects are drawn (see below); impacts and your own muzzle flash too (see below).

## File format

A file is a list of primitives: a type name and a block. The types are `Particle`, `Line`, `Tail`, `Cylinder`, `Emitter`, `OrientedParticle`, `Decal`, `Light`, `FxRunner`, `Sound` and `CameraShake`.

| In a block | Form |
|---|---|
| number (`count`, `life`, `gravity`, ...) | `a`, or `a b` for a value between the two |
| vector (`origin`, `velocity`, ...) | `x y z`, or six numbers for the two ends of a range |
| `flags`, `spawnFlags` | words |
| `rgb`, `alpha`, `size`, `size2`, `length` | a block with `start`, `end`, `parm` and `flags` (how to get from start to end); `rgb` takes colours |
| `shaders`, `models`, `sounds`, `playfx`, `emitfx`, `impactfx`, `deathfx` | a `[ ]` list of names; the last three name child effects |
| `name` | the editor's label, ignored |

Keys are matched without case. A key that the file does not give is left marked unset: **what retail uses then has not been established**, and the drawing code has to settle it.

All 2198 files in the stock packs (the low detail copies included) read with nothing skipped: 9209 primitives (2027-01-01). The most in one file is 22 primitives and 69 names, against limits of 32 and 96.

## How a particle behaves

`code/cgame/cg_fxsim.c` (tests in `tests/test_fxsim.c`). Apart from the two brightness rules, none of this has been compared with retail yet; each line is a reading of the file format that a side by side capture can correct.

- `origin`, `velocity` and `acceleration` are in effect space, x along the effect's direction. `absoluteVel` and `absoluteAccel` put them in world space.
- `gravity` is added to the acceleration along world z, so negative values fall.
- `orgOnSphere` and `orgOnCylinder` move the start by `radius` (and `height`) at random.
- `linear` goes from `start` to `end` over the life. `nonlinear` holds `start` until `parm` percent of the life. `clamp` reaches `end` at `parm` percent and holds it. `wave` and `random` are treated as `linear`. Without a flag the value stays at `start`.
- `evenDistribution` spaces the delays of one play evenly over the `delay` range, the first at its start.
- A `Tail`'s strip has to be wound the same way as a sprite. The stock shaders draw one side only, and until this was fixed every tail on a script or impact effect was culled (your own muzzle flash, `cl_flash.c`, was not affected). It showed on the `mp_foy` MG42: the dark column seen at the crosshair while firing is not smoke from the gun but the bullets' snow impacts (`fx/weapon/impacts/impact_hmg_snow.efx`) seen end on, and its dark part is a `Tail` of debris (found by recolouring effects in retail). **Still open:** retail's bullets from that gun land about 450 to 700 units out, iocod's about 4200, so the column is much smaller in iocod until that is understood.
- Without the `useAlpha` flag a sprite or tail's colour is multiplied by its `alpha`. Most such shaders are added to the picture (`blendfunc add`), where vertex alpha does nothing, so the flash sprites would otherwise never fade.
- A `Light` goes to the renderer as it is: origin, `size` as the radius, and colour. How it then lights the world and models is in [rendering.md](rendering.md#dynamic-lights). A `Light` was drawn at a quarter until the renderer's light matched retail's; with the sprites fading it then read 189 to 212 beside the `mp_foy` MG42 over snow against retail's 180 to 205 (brightness 0 to 255, same spot and view). That spot has not been measured again since.
- Defaults when a key is missing: one particle, 50 ms, white, opaque, size 1, `end` equal to `start`.

## From a script to the screen

1. `loadfx` puts the file's name in a configstring (`CS_EFFECTS`, 128 names) and returns its handle (`code/game/g_fx.c`).
2. `playfx(handle, origin [, forward])` raises the event `EV_PLAY_FX`, with the handle and the direction (up if none). The position is rounded to whole units.
3. The client reads the file the first time it is played and draws it (`code/cgame/cg_fx.c`): `Particle` and `OrientedParticle` as sprites facing the viewer, `Tail` as a strip behind the movement, `Light` as a dynamic light, `CameraShake` as a shake of the view (`cg_shake.c`, as the stock client does it), `FxRunner` by playing its `playfx` files. `Sound` plays one alias of its `sounds` list where the effect is, after its `delay` (`code/cgame/cg_fxsound.c`, `tests/test_fxsound.c`). Of the stock effects, 46 have one; none is reached by a grenade, rocket or bullet impact row, so those blasts and hits are not heard twice.

A shader name is the name of a shader script in `fxshaders/*.shader`, which may draw an image of another name (`debree/debree_gib_brick_a` draws the concrete chunk). Every name in the stock impact and grenade effects has one (153 names over 37 effects). For a name without a script the client takes the image, relative to `gfx/efx_assets/` unless it starts with `gfx/`, as `$b/<image>` (blended by alpha, for `useAlpha`) or `$a/<image>` (added).

At most 1024 particles live at once; a new one then replaces the oldest.

## Compared with retail

The script fire and smoke of `mp_foy`, side by side with retail (2027-01-01, before even spacing). Fire is close in size and look. Fireplace smoke is bigger, lower and more distinct than retail's. **Chimney smoke differs most:** retail's is a dark compact column, iocod's pale, yellowish, thinner and drifting more. The cause is not known; the file's colours and the particle colour both reach the screen.

## What else points at effects

- Scripts: `loadfx`, `playfx`, `playfxontag`, `playloopedfx`, mostly through `maps/mp/<map>_fx.gsc` and `maps/mp/_fx.gsc`.
- Weapon files: `viewFlashEffect`, `worldFlashEffect`, `shellEjectEffect` and the projectile effect keys.
- `fx/*impacts.csv`: impact type and surface type to effect.

## Not done

- `Line`, `Cylinder`, `Emitter` (and `emitfx`), models, physics and child effects on death or impact. `OrientedParticle` does not yet lie along its direction.
- `playfxontag` and `playloopedfx`.
- Muzzle flashes, and bullet and explosion impacts (these need the surface that was hit).

## Explosions

- Stock grenade and rocket weapon files leave `projExplosionEffect` empty. The effect comes from `fx/iw_impacts.csv`: lines of `type,surface,effect`, no header, `#` lines are comments (often quoted), a blank effect plays nothing. UO adds `fx/gmi_impacts.csv` with the same columns for mortars, smoke grenades and its own bullet types.
- The row is `<projExplosionType>_explode` for the surface hit, or `default` when there is none. Two types are named differently: `smoke` plays `smoke_grenade_explode` (so UO's smoke grenade, whose rows are only in `gmi_impacts.csv`) and `molotov` plays `molotov_explode_normal`. The pairing follows the order of the two name lists in the retail modules. Surfaces are bits 20 to 24 of the map's surface flags (`code/qcommon/bg_impacts.c`, `tests/test_impacts.c`).
- A weapon file that does name a `projExplosionEffect` uses it instead.
- The smoke grenade's effect is `grenadesmoke_generic.efx`: embers, a `Sound` primitive 2.2 s in (the hiss) and six `FxRunner`s whose particles keep the cloud up for about 30 s. It has not been compared with retail.
- The server plays it with the same event as `playfx` (`tests/test_script_fx.c`). When a fuse runs out, the effect faces up.
- Gaps: other `fx/*.csv` files that override rows are not read; only `explode` rows are used, not bounce or bullet ones.
- Effects name shaders that are defined in `fxshaders/*.shader`, next to `scripts/*.shader`. The renderer reads both (the OpenGL 2 renderer). Without that, scorch and rock debris images are reported missing.
- Which surface was hit on terrain and curves depends on the collision loader giving patches their surface flags; without it every ground blast is the generic one.
- A blast at rest takes the surface under the missile, traced from just above it: snapping its origin to whole units can leave it level with or inside the ground, and a trace from there finds no surface (`G_FxExplodeAtRest`, `tests/test_script_fx.c`).

## Bullet impacts

- A bullet plays `bullet_<weaponClass>_normal` from the impact tables where it hits (`G_FxBulletImpact`, `tests/test_script_fx.c`), through the same event as `playfx`. Multiplayer weapon files have no key that names the type: the mapping from class is inferred from the names, and `turret` is taken as `hmg` without evidence.
- Not done: the `_reflect` rows (empty for most surfaces).

## Lit smoke

`cg_volumetricSmoke 1` draws the cloud of a smoke grenade lit and soft edged. It is off by default, and retail has nothing like it.

- The puffs are the same particles with the same pictures, so the billows and what the cloud hides are those of the sprites. The puffs are the alpha blended particles, 16 units or more, of an effect whose file name holds `grenadesmoke` (`FX_IsSmokeCloudPuff`).
- Each frame the renderer pours the puffs of a cloud into a 32x32x24 grid (`renderercommon/tr_smokegrid.c`, `tests/test_smoke_grid.c`). Each pixel of a puff is shaded by how much of the grid lies between it and the sun, and by its height in the cloud (`renderergl2/tr_smoke.c`). There is no shadow from buildings and no light from lamps.
- A puff fades out over the last 24 units (half its radius if less) before a surface or the eye, where a sprite is cut off straight. So it hides less than a sprite just there. It never shows through a wall.
- A ray marched volume with noise was tried first and dropped: it read as smooth fog without the billows, and hid much less than the sprites in the first seconds.
- Needs OpenGL 3.0. It falls back to the sprites on OpenGL ES, without framebuffer objects, with a multisampled window drawn into directly, for a puff whose shader has no picture, and for a ninth cloud in one view.
- Clouds are drawn after everything else in the world, so a sprite effect inside or in front of a cloud is covered by it. Map fog is not applied to them. Only the first stage of a puff's shader is drawn.
- The stock puff pictures (`smk_p_*_wht_*`), middle half: alpha 0.82 to 0.90 (`top`) and 0.58 to 0.65 (`none`), grey 0.48 to 0.57. The grid takes 0.6 of a particle's alpha.
- The grenade's effect (`grenadesmoke_generic.efx`): embers (no `useAlpha`), one sound and six `FxRunner`s whose 62 alpha blended particles are the puffs. The largest grow to 400 units and live 20 s.

## Smoke that fills the space

`g_smokeFill 1` on the server makes the cloud of a smoke grenade take up the open space around it, like the smoke of Counter-Strike 2: walls shape it, it flows through doorways and along corridors, and its billows shade each other. It is off by default, retail has nothing like it, and it changes what the smoke hides, so the setting travels in the server info and is the same for everyone in a match.

- The shape is `qcommon/bg_smokefill.c` (`tests/test_smoke_fill.c`): a grid of 24 unit cubes, filled from the grenade's cube outward, a cube at a time and nearest first, height counting 1.8 times. A step between two cubes needs a free line against the map's solid brushes. It stops at 900 cubes, a dome of about 220 radius in the open; a small room holds fewer. It spreads over 3.5 s, thins from 26 s and is gone at 34 s.
- The shape needs no network message: each client runs the fill itself from the grenade's position, which the effect event already carries, on the map it has loaded. A game module could run the same function.
- The client takes the place of the effect's alpha blended puffs with it; embers and sound stay. A ninth fill replaces the oldest.
- The renderer marches a ray through the cubes at half the view's size (`renderergl2/tr_smoke.c`), cuts billows out of them with tiling noise (`SmokeNoise_Build`) and shades each step by the smoke between it and the sun. Billows are only cut inwards, so the cloud stays in the open cubes; the smoothing between cubes can reach up to half a cube into a thinner wall.
- Needs what the lit smoke needs (OpenGL 3.0 and so on); otherwise the stock puffs are drawn.
- Bullets open it. When a bullet's way crosses the box of a cloud the server sends `EV_SMOKE_SHOT` with its two ends, and each client clears the cubes whose middle is within 20 units of it (`BG_SmokeFillShoot`). They fill again after 1.5 s, over 0.8 s. Players' weapons, turrets and vehicle guns count.
- `cg_smokeFillDebug` (cheat protected) draws the outside of the cubes that hold smoke: 1 over the smoke, 2 without the smoke, 0 off.
- Not done: holes from blasts; a player who joins or first comes in range after the grenade went off does not see the cloud, as with the stock effect; moving doors and other brush models do not stop it; bots see through it as they do the stock one; no shadow from buildings, no light from lamps.

## Marks

A `Decal` primitive leaves a mark on the surface the effect was played on, facing the effect's direction: bullet holes come from the bullet impact effects, scorch marks from the explosion effects. Its `size` is the mark's radius, its `life` how long it stays (20 to 30 seconds in the stock effects), and `rotation` and `alpha` apply once. The stock scripts for them (`fxshaders/impact.shader`) use `polygonOffset2`, which iocod treats as `polygonOffset`; their `perlight` stage (dynamic lights) is skipped, and `cullRange` is not applied. The mark list holds 256 polygons, after which the oldest go; how many marks retail keeps has not been measured.

Marks need the renderer to find the surfaces under them. In a CoD map every surface is a triangle soup and every leaf of the tree lists every surface, so the renderer checks each surface's bounds against the mark and marks triangles whatever `r_marksOnTriangleMeshes` says (`tests/test_marks.c`).

## Muzzle flash

Your own weapon's `viewFlashEffect` is played at the gun's `tag_flash` each time it fires, in the view model's scene (`code/client/cl_flash.c`), with the same parser and particle motion as the other effects. The particles are kept in the bone's frame, so the flash stays on the muzzle as the gun moves. Sprites and tails are drawn, also those of effects the file runs (many stock flash files, the M1 Garand's among them, only name another one). The file's `Light` primitives light the world, models and your own gun and hands: the muzzle is remembered in view space for up to 250 ms (`CL_FlashMuzzle`, `CL_FlashLights`, `tests/test_flash_light.c`), so the world scene, drawn before the view model, uses the last one. Measured on `mp_carentan` looking straight down and firing the Thompson: retail and iocod brighten the ground in the same place, by about 1.5 to 2 times at the brightest (the radius and colour are random per shot, so single frames differ). Not yet drawn: a flash on vehicle and mounted guns.

Other players' weapons play `worldFlashEffect` at the `tag_flash` of the weapon on their body (`code/cgame/cg_character.c`, `FX_TagPlace` in `tests/test_fxsim.c`). These particles are world effects: they stay where the shot was fired and do not follow the muzzle. Their lights are drawn like any effect's. Not compared with retail.

## Shell casings

`shellEjectEffect` is played at the weapon's `tag_brass` on each shot. The stock files (`fx/shellejects/rifle.efx`, `pistol.efx`, UO's `fx/weapon/brass/brass_9mm.efx`) hold two `Emitter` primitives: one with `useModel` throws the casing model (`xmodel/shellcasing`, `xmodel/m_gib_9mm`) with gravity and tumbling, and an invisible one plays a sound effect where it lands. `lastShotEjectEffect` is empty in every stock multiplayer file.

- Your own casing is drawn with the view model, relative to the camera, and does not collide (`code/client/cl_flash.c`).
- Other players' casings are world effects that bounce by the file's `bounce` and come to lie (`FX_Bounce`, `tests/test_fxsim.c`).
- Not done: the landing sound (the `Sound` primitive is not played). The emitter's `size` scales the model (0.15 for a rifle casing). Third-person casings looked dark and small in a first check and have not been compared with retail.
