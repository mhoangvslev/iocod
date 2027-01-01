# Movement

Mainly `code/game/bg_pmove.c`. Source comments cite the CoD1 Linux game library, decompiled game code and CoD2 for the ladder; those claims have not been checked.

## What is added
- **Tuning:** acceleration 9, friction 5.5, crouch and prone speeds. Player heights 72, 48, 20; eyes 60, 40, 11; origin at the feet.
- **Stances:** stand, crouch, prone, with smoothed eye height.
- **Jump:** 39 units, 500 ms cooldown, slowdown on landing.
- **Ladders**, **lean**, **fall damage**, jump step-up (`bg_slidemove.c`), `ufo` mode.
- **Shellshock:** speed scaled to 0.4, set by script.
- New trajectory types in `bg_misc.c`, with no user found.

Most of it is standalone only. Tuning constants, player sizes and ladders are not gated.

## Gaps
- Prone limits pitch but not yaw.
- Fall damage heights are hard-coded.
- Ladder code writes values that do not fit the 4-bit `movementDir`.

## Decisions

- **Jolt physics (maintainer, 2026-12-31)** replaces retail physics for players, vehicles and projectiles (grenades, rockets). Bullet traces and hitboxes stay iocod's own. Players and projectiles first reach retail parity on iocod's own code, then move to Jolt before 1.0 ships. Vehicles go straight to Jolt, with retail numbers as targets. None of this is in the tree yet. The client will need Jolt too, to predict the player.

## UO needs

- **Missing:** sprint.
- **To do:** shellshock that honours its preset.
- **Unchecked:** whether UO's stance, jump and fall values differ from the CoD1 ones used here.
