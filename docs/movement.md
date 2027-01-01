# Movement

Mainly `code/game/bg_pmove.c`. Source comments cite the CoD1 Linux game library, decompiled game code and CoD2 for the ladder; those claims have not been checked.

## What is added
- **Tuning:** acceleration 9, friction 5.5, crouch and prone speeds. Player heights 72, 48, 20; eyes 60, 40, 11; origin at the feet.
- **Stances:** stand, crouch, prone, with smoothed eye height.
- **Stairs** (retail UO 1.51, from the binaries): a move on the ground that changes height raises one step event, up or down. The view catches up in 100 ms, the player loses speed on the step and the walk cycle is hurried.
- **Walk cycle and view bob** (retail UO 1.51): the cycle follows speed, stance and direction. The camera moves up, down and sideways and does not tilt.
  Numbers and source: [stairs-and-view-bob.md](stairs-and-view-bob.md).
- **Sprint** (UO): see [Sprint](#sprint).
- **Jump:** 39 units, 500 ms cooldown, slowdown on landing.
- **Ladders**, **lean**, **fall damage**, jump step-up (`bg_slidemove.c`), `ufo` mode.
- **Shellshock:** speed scaled to 0.4, set by script.
- New trajectory types in `bg_misc.c`, with no user found.

Most of it is standalone only. Tuning constants, player sizes and ladders are not gated.

## Sprint

Hold `+sprint` (`BUTTON_SPRINT`, `PM_Sprint`). `PMF_SPRINTING` in `pm_flags` says a player is sprinting, which the weapon code can read.

Retail UO, from `uo_game_mp_x86.dll` and from runs of the stock game on a flat test map (position sampled every 0.22 s). It has no sprint cvars; the values are constants.

| | Retail | Seen in a run |
|---|---|---|
| Speed | run speed x 1.6 = 304; the weapon's `moveSpeedScale` is not applied | about 302 |
| Backwards, sideways | x 0.7, x 0.8 | 213, 244 |
| Fatigue | drains 1/3 a second | 3.0 s of sprint |
| Recovery | 1/7 a second, from 1 s after the last sprinting frame, not while the key is held | held 7 s after draining: no sprint |
| To start | more than a quarter left; then it runs to empty | yes |
| Not when | crouched, prone, aiming, standing still, in the air (a running sprint can jump) | yes |
| Leaning | slow speed, fatigue still drains | yes |

`tests/test_sprint.c` holds these within 4 units of speed.

Choices made where nothing was measured: diagonal speeds combine the backwards and sideways factors per axis, and ladders and water deeper than the waist stop a sprint.

### Seen and heard

From stock `ui_mp/hud.menu`, the sound aliases and `uo_cgame_mp_x86.dll`, read and not run. The HUD has no separate stamina bar: the stance item (`CG_PLAYER_STANCE`) is both.

- The figure is the shader `hudStance<Stand|Crouch|Prone|Sprint>` (no folder; `scripts/gmi_hud.shader`), the running man while sprinting.
- Over it the white `hudFatigue<...>` of the same pose shows the stamina left, cut off from the top down.
- A sprinting step plays `step_sprint_<surface>` and `gear_rattle_sprint` together. The stride is longer, so steps come about as often as running (retail about every 382 ms, inferred).
- Spending more than half while sprinting leaves the player winded until fully rested: `fatigue_breath` every 1.7 s. This is worked out in cgame (`cg_sprint.c`), so the protocol does not carry it.

Only your own sprint sounds different: other players' entity states do not say they sprint. Retail also asks for a breath on each step below half, with an effect that was not worked out, and names a `sprint_breath_last` that has no alias and is never played.

Not done: the weapon's side (lowering it with `sprintMove*`, no firing or reload, widest spread), the 1 s flash of the stance figure on crouching and going prone, `gear_rattle` when walking and running, the script methods `setFatigue` and `getFatigue`, `bg_nofatigue`, and retail's refusal to start while firing a grenade. The brief slowdown retail showed around a sprinting jump was not traced.

## Gaps
- Prone limits pitch but not yaw.
- Fall damage heights are hard-coded.
- The weapon swings by angles against the view while walking. Not ported from retail: the speed ramp of the weapon's move offsets, the view kick of `adsViewBobMult` on the sights, and the landing dip. Retail CoD1 was not checked for stairs or bob.
- Ladder code writes values that do not fit the 4-bit `movementDir`.

## Decisions

- **Jolt physics (maintainer, 2026-12-31)** replaces retail physics for players, vehicles and projectiles (grenades, rockets). Bullet traces and hitboxes stay iocod's own. Players and projectiles first reach retail parity on iocod's own code, then move to Jolt before 1.0 ships. Vehicles go straight to Jolt, with retail numbers as targets. None of this is in the tree yet. The client will need Jolt too, to predict the player.

## UO needs

- **To do:** shellshock that honours its preset.
- **Unchecked:** whether UO's stance, jump and fall values differ from the CoD1 ones used here.
