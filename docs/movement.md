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

Not done: the weapon's side (no firing or reload, widest spread; the gun's lowered pose is done, see `stairs-and-view-bob.md`), the 1 s flash of the stance figure on crouching and going prone, `gear_rattle` when walking and running, the script methods `setFatigue` and `getFatigue`, `bg_nofatigue`, and retail's refusal to start while firing a grenade. The brief slowdown retail showed around a sprinting jump was not traced.

## Steep banks

A slope with a normal below 0.7 (steeper than about 45 degrees) cannot be stood on. Walking into one stops the player at its foot: on the ground, `PM_SlideMove` treats it as a wall, and `PM_StepSlideMove` does not leave the player higher up on it after a step. A push at a slant slides along the foot. Resting against a bank, the trace straight down hits the bank and not the floor, which made the player land again and again with a footstep sound each time; `PM_GroundTrace` then looks for the floor just off the bank and settles there. The clamp that cuts velocity down to what the move really covered runs before the footsteps, so a blocked player makes none. Standalone build only, tested by `tests/test_steep_bank.c`.

Retail UO 1.51 was run on `mp_foy` dm, pushing for 5 s into a snow bank at `setviewpos 4385 -2106 -20` with yaws 146, 131 and 161, sampling `viewpos` every 0.22 s. The eye stayed at height 30 to 32, with at most one footstep. Before this change iocod's eye went between 32 and 49 in the same place, with 12 to 23 footsteps and some short landings.

Read from the retail UO 1.51 game module (`uo_game_mp_x86.dll`), and taken over:

- On a slope too steep to stand on, the player counts as in the air and slides along it, with no walk cycle.
- In the air there is no step up, except during a jump or going up a ladder.
- A step is kept only when it gets further horizontally than the slide, by more than 0.001.
- A landing that does no damage is silent up to 4 units of fall, a footstep up to 12, and a hard landing above.

The rules above that treat a steep bank as a wall have no counterpart in what was read of retail. They are kept because the tests still need them.

## Gaps

- Creeping out of a narrow steep spot depends on frame rate. On `mp_foy` at `setviewpos 4021 -973 45`, a player clip brush about 29 units wide holds the player until they have crept sideways past it. The creep is what one move's acceleration leaves after friction, so it is slower with shorter moves. A headless replay of iocod gave 12 units/s at 50 ms moves and 4 units/s at 16 ms (not free within 5 s). At 20 fps retail and iocod both creep at 13 to 15 units/s. At 56 fps retail crept at 9 units/s and got free after 3.3 to 3.6 s; iocod could not be run that fast in the same setup, so the difference at high frame rates is open. No movement rule was found to cause it.
- Drift along a wall while pushing into it grows with the length of a move. It matches retail at like frame rates.
- Retail slows friction's stop speed by 0.3 after a hard landing. iocod does so when prone instead.

- A low steep lip (8 units high, 60 degrees) is not stepped over when moves are 16 ms or shorter. Retail was not checked.
- Prone limits pitch but not yaw.
- Fall damage heights are hard-coded.
- The weapon swings by angles against the view while walking. Not ported from retail: the speed ramp of the weapon's move offsets, the view kick of `adsViewBobMult` on the sights, and the landing dip. Retail CoD1 was not checked for stairs or bob.
- Ladder code writes values that do not fit the 4-bit `movementDir`.
- On a ladder retail climbs 1.6 times as fast while sprinting and 0.4 times while aiming or leaning; not ported.

## Ladders

Retail rules, read from the multiplayer game module by disassembly (`PM_CheckLadderMove`, `PM_LadderMove`):

- A short probe (8 units on the ground, 30 in the air), narrower than the player and starting 8 above the feet, must hit `SURF_LADDER` (`textures/common/ladder`). On the ground forward must be held; in the air no key is needed. Prone does not grab.
- The view steers the climb only while forward or back is held: (view's upward part + 0.25) x 2.5, limited to -1..1. With no key the player hangs.
- Once on, the probe goes toward the ladder, so looking away keeps hold. The view turns at most 100 degrees to either side (`bg_ladder_yawcap`).
- A jump leaves at 128 units/s the way one faces (mirrored if that is into the ladder) and 187 upward.
- While airborne the player is pushed into the ladder, at 500 units/s going up and 250 otherwise.

iocod keeps the ladder's normal in `playerState_t.grapplePoint`, which nothing else uses in the standalone build, so that prediction has it too.

## Decisions

- **Jolt physics (maintainer, 2026-12-31)** replaces retail physics for players, vehicles and projectiles (grenades, rockets). Bullet traces and hitboxes stay iocod's own. Players and projectiles first reach retail parity on iocod's own code, then move to Jolt before 1.0 ships. Vehicles go straight to Jolt, with retail numbers as targets. None of this is in the tree yet. The client will need Jolt too, to predict the player.

## UO needs

- **To do:** shellshock that honours its preset.
- **Unchecked:** whether UO's stance, jump and fall values differ from the CoD1 ones used here.
