# Effects

Retail's muzzle flashes, impacts, smoke, fire and explosions are described by `.efx` text files under `fx/`. `code/qcommon/bg_efx.c` reads them (`BG_ParseEfx`, tests in `tests/test_efx.c`). **Nothing draws them yet.**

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

`code/cgame/cg_fxsim.c` (tests in `tests/test_fxsim.c`). None of this has been compared with retail yet; each line is a reading of the file format that a side by side capture can correct.

- `origin`, `velocity` and `acceleration` are in effect space, x along the effect's direction. `absoluteVel` and `absoluteAccel` put them in world space.
- `gravity` is added to the acceleration along world z, so negative values fall.
- `orgOnSphere` and `orgOnCylinder` move the start by `radius` (and `height`) at random.
- `linear` goes from `start` to `end` over the life. `nonlinear` holds `start` until `parm` percent of the life. `clamp` reaches `end` at `parm` percent and holds it. `wave` and `random` are treated as `linear`. Without a flag the value stays at `start`.
- Defaults when a key is missing: one particle, 50 ms, white, opaque, size 1, `end` equal to `start`.

## What else points at effects

- Scripts: `loadfx`, `playfx`, `playfxontag`, `playloopedfx`, mostly through `maps/mp/<map>_fx.gsc` and `maps/mp/_fx.gsc`.
- Weapon files: `viewFlashEffect`, `worldFlashEffect`, `shellEjectEffect` and the projectile effect keys.
- `fx/*impacts.csv`: impact type and surface type to effect.

## Not done

Drawing the primitives, the script builtins, muzzle flashes, and bullet and explosion impacts (these need the surface that was hit).
