# Weapons and damage

Standalone builds only, unless noted.

## Weapons
- Definitions: `code/qcommon/bg_weapon_cod1.c` reads `weapons/sp`, then `weapons/mp`; unknown keys are ignored. Each attribute is listed in [weapon-files.md](weapon-files.md).
- Server fire: `code/game/g_weapon_cod1.c` (hitscan, grenade, rocket, melee). Slots, pickup and drop are there too.
- Quake 3 ammo, default weapons, grapple, plasma and BFG are removed.
- Client weapon state is in [client-and-hud.md](client-and-hud.md). Reloading runs on both, see [Reloading](#reloading).

## Hip fire spread
- `code/qcommon/bg_spread_cod1.c`, following the stock UO game: a scale of 0 to 255 runs from the stance's `hipSpread*Min` to `hipSpreadMax`.
- Per usercmd it recovers by `hipSpreadDecayRate` a second (times the ducked or prone factor; half in the air) and grows with `hipSpreadMoveAdd` while a move key is held, 2.56 a second in the air, and `hipSpreadTurnAdd` / 100 per degree turned. A shot adds `hipSpreadFireAdd` after it leaves.
- Down the sights nothing adds and the minimum is `adsSpread` (`Ducked`, `Prone`).
- The server owns it and sends it in `ps.stats[STAT_AIM_SPREAD]`; the reticle gap is `degrees * 640 / fov_x` (480 / fov_y down) and fades to 0.7 as it opens. The reticle pictures keep their size in pixels at every resolution, visible end toward the centre, as in the stock game.
- Not done: the stance minimum is not blended while changing stance, and the sights count as fully up as soon as the button is held.

## Fire timing
- `BG_WeaponStep` (`bg_weapon_cod1.c`) runs the trigger for server and client, once per usercmd or client frame: the time left until the next shot counts down by its msec, not by server frames.
- `semiAuto` in the weapon file sets the fire mode; `weaponClass` does not. Read from the stock UO `PM_Weapon`: when a `semiAuto` weapon's time runs out with the trigger still held, it stays at 1 msec until the trigger is let go. A press made during the fire time and held past it fires nothing.
- A weapon with `rechamberTime` fires again after the longer of it and `fireTime`. Whether the stock game adds the two instead is not yet checked.
- The client and the server still keep their own timer, ammo and reload state. The stock game has one state machine in the player state.

## Aiming down sights
- The sights go up over `adsTransInTime` and down over `adsTransOutTime` (`BG_WeaponAdsStep`). Reloading and meleeing lower them; firing does not.
- The zoom (`BG_WeaponZoomFov`), read from the stock UO cgame, covers only the last `adsZoomInFrac` of the way up, and is gone over the first `adsZoomOutFrac` of the way down. World and weapon use the same field of view, worked out before either is drawn.
- Not done: `rechamberWhileAds`, `adsReloadTransTime` and the overlay's own timing.

## Recoil
`bg_kick_cod1.c`, read from the stock UO modules and executable.

- A shot sets the view kick velocity to (-pitch, yaw, -yaw/2), each a random value between the `ViewKick...Min` and `Max` of the weapon file: the `ads` values with the sights fully up, else the `hip` ones. It adds to the gun kick velocity from `GunKick...`, `ads` as soon as the sights start up.
- View kick runs in steps of at most 5 msec. The velocity is pulled towards the centre by `ViewKickCenterSpeed` (`ads` past half way up). On the way back the movement is 0.06 of the velocity, so the return is slow. Crossing the centre stops it. Each axis stops at 10 degrees.
- Like the stock engine, iocod adds the view kick to the angles of each user command, so it moves the aim as well as the view. The server needs nothing.
- Gun kick turns only the weapon model: a spring with `GunKickAccel`, `SpeedDecay`, `StaticDecay`, `SpeedMax` (blended by how far the sights are up), held within `gunMaxPitch` and `gunMaxYaw`, and only for weapons with `aimDownSight`.
- Unchecked: whether the stock server also bends shots by the gun kick, and recoil with no weapon or on a deployed machine gun. Not compared side by side in the running game.

## Reloading
`BG_ReloadStep` (`bg_reload_cod1.c`) follows the stock UO `PM_Weapon` and runs on the server (per usercmd) and the client (per frame). The client no longer tells the server how much it loaded (`rld` is gone).

- A reload takes `reloadTime`, or `reloadEmptyTime` for an empty bullet weapon. The rounds go in at `reloadAddTime` in both cases.
- `segmentedReload`: `reloadStartTime`, then one `reloadTime` per group of `reloadAmmoAdd` rounds, then `reloadEndTime`. `reloadStartAdd` rounds go in at `reloadStartAddTime`. A new press of the trigger lets the group in hand finish and ends the reload.
- `noPartialReload` needs room for a whole group, or an empty weapon.
- An empty weapon reloads by itself once its fire time is over.
- Not done: `rechamberBoltTime`. The server does not know about dropping a weapon yet, so it can start a reload before the client does.

## Melee and switching
- `BG_MeleeStep`, from the stock `PM_Weapon`: one attack per press; the blow lands after `meleeDelay`, the weapon is busy for `meleeTime`, and it cuts a reload short. Damage is the weapon's `meleeDamage` plus 0 to 4; a weapon without it cannot melee.
- After a switch the server holds fire for `raiseTime`.
- Not done: the server does not add the old weapon's `dropTime`; bolt cycling still takes the longer of `fireTime` and `rechamberTime`.

## What other players are told
The server raises one entity event on the player for each weapon action: `EV_FIRE_WEAPON`, `EV_RELOAD_START`, `EV_RELOAD_END` (finished or cancelled), `EV_MELEE` (the swing begins) and `EV_CHANGE_WEAPON`. The event does not name the weapon. A player's own client gets them too, and should ignore them, since it runs the weapon itself. When two happen in one command, the order is switch, melee, shot, reload (`BG_WeaponAction`). Nothing plays a sound or animation for them yet.

## Damage
- No armour or knockback. For players the gametype script decides, friendly fire included, and applies the damage with `finishPlayerDamage` ([scripting.md](scripting.md#player-damage)). Other entities are damaged directly and keep the `g_friendlyFire` rule.
- Hit locations (`g_hitloc.c`): 19 slots from `info/mp_lochit_dmgtable`.
- Death: CoD means of death, weapon drop, no gibs, no engine scoring.
- Use key: 128 units, facing dot 0.76.

## Gaps
- Hit location is guessed from impact height for a standing player; no arms or hands, right leg only.
- Explosions appear to be scaled by a hit location taken from the blast height.
- Rocket and grenade speeds are hard-coded.
- `give <weapon>` fills no server slot.
- `g_weapon.c` holds a second fire path that appears unused.

## UO needs

- **Missing:** vehicles and mounted turrets, binoculars, artillery.
- **Unchecked:** whether all UO weapon files parse, since unknown keys are silently ignored, and whether UO damage rules differ.
