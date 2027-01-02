# Stairs and view bob

How retail United Offensive moves the camera on stairs and while walking, and what iocod takes from it. Standalone build only.

## How it was found

Static reading of the stock UO 1.51 multiplayer modules, `uo_game_mp_x86.dll` (game) and `uo_cgame_mp_x86.dll` (cgame). Addresses below are for that version. Nothing was measured in a running retail game. The test numbers are computed from the formulas. CoD1 was not looked at.

## Stair step (game `0x2000EFD0`)

- Step size is 18, or 10 when prone. A move that started on the ground also traces 9 units further down, so walking down stairs stays on them. A 16 unit drop is a fall.
- If the height differs from where a plain slide would have ended by more than 0.5, and the move started on the ground: `d = clamp(round(difference), -16, 24)`, and one event carries `d + 128`. Up and down alike.
- Velocity is scaled by `0.2 + 0.8 * (1 - |z - start z| / stepSize)`. An 8 unit step leaves 0.64.
- If `|d| > 3` while standing and running: `h = min(|d| / 2, 4)` (integer), and the walk cycle becomes `int(h * 1.25 + 7 + bobCycle) & 255`.

## Camera smoothing (cgame `0x30022810`, `0x3003F9A0`)

- On an event: `left = msec < 100 ? (100 - msec) * step * 0.01 * 0.9 : 0`, then `step = clamp(d + left, -16, 24)`. `msec` is the time since the last step.
- Each frame within 100 ms: `viewZ -= (100 - msec) * step * 0.01`.
- The weapon is placed from the smoothed view, so it has no offset of its own.

## Walk cycle (game `0x2000B960`)

`bobCycle += xyspeed / wanted * rate * msec`, truncated each move, modulo 256. Frozen in the air. Below speed 10 it stops, and below 1 it resets. 256 is two footsteps.

`wanted = speed * direction * stance * mode`

| Factor | Values |
|---|---|
| direction | forward 1, back 0.7, strafe 0.85, forward and strafe 0.925, back and strafe 0.786 |
| stance | stand 1, crouch 0.65, prone 0.15 |
| mode | run 1, walk 0.4, sprint 1.6 |

| `rate` per ms | run | walk |
|---|---|---|
| standing, forward | 0.335 | 0.305 |
| standing, back | 0.36 | 0.325 |
| crouched | 0.34 | 0.315 |
| prone | 0.25 | 0.24 |

## Camera bob (cgame `0x3003FB60`)

```
c    = (bobCycle & 255) / 255 * 2pi + 2pi
A    = min(speed * amplitude, cg_bobMax)        speed is vertical on a ladder
up   = (0.2 * sin(4c + pi/2) + sin(2c)) * A * 0.75
side = sin(c) * A                               along the view's right
```

`cg_bobAmplitudeStanding` 0.007, `cg_bobAmplitudeDucked` 0.0075, `cg_bobAmplitudeProne` 0.03, `cg_bobMax` 8. At a standing run (190) that is 1.2 units down, 0.8 up and 1.33 to each side. The camera does not pitch or roll.

## Weapon swing (cgame `0x300152F0`)

Angles in degrees, added to the weapon only. `c` is the camera's `c` plus pi/4.

```
s     = speed * 0.16
A     = min(s * amplitude, 10)
pitch = -(0.2 * sin(4c + pi/2) + sin(2c)) * A * 0.75
yaw   = -sin(c) * A
roll  = min(0, sin(c - 0.15pi) * min(1.5 * s * amplitude, 10))
all  *= 1 - (1 - adsBobFactor) * adsFrac
```

At a run this is about a fifth of a degree in pitch and yaw and a third in roll, only a few pixels.

Retail also moves and turns the weapon by stance (cgame `0x30044CE0`), ported in `bg_gunsway_cod1.c`:

- f = (speed − `<stance>MoveMinSpeed`) / (`ps.speed` − it), held to 0..1. `ps.speed` is the raw run speed, with no stance or `moveSpeedScale` factor, so a crawl gives a small f and the large prone values stay small.
- Position (forward, **left**, up): `<stance>Move*` × f, plus `duckedOfs*` or `proneOfs*`, which apply at rest. Angles: `<stance>Rot*` × f, from `<stance>RotMinSpeed` (sprinting has none). The sprint set wins over the stance's.
- During the main reload states the `Move` and `Rot` parts are zero.
- Each axis eases by difference × `posMoveRate`/`posRotRate` (`posProne*` when prone) a second, no slower than 0.1 a second.
- The sights take all of it away by half way up (× 1 − 2a). The server adds the angles, not the offsets, to shots on the sights.

## In iocod

- `BG_StepViewAdd`, `BG_StepViewOffset`, `BG_AdvanceBobCycle` and `BG_ViewBob` in `code/game/bg_misc.c`; the step event is `EV_STEP_VIEW`, raised in `bg_slidemove.c`.
- `BG_GunBob` computes the swing; the cgame hands it to the client in `cg_gunBob`, and `cl_weapon_cod1.c` turns the weapon by it.
- Client and server must be built alike, because the event is new.
- Tests: `tests/test_stairs.c`, `tests/test_view_bob.c`.

## Known gaps

- Sprint does not exist, so its factor is unused.
- The stance factor is not blended while changing stance.
- Not ported: the landing dip (under 150 ms down, 300 ms back), and the view kick of a weapon's `adsViewBobMult` on the sights.
- No side-by-side comparison with retail while walking.
