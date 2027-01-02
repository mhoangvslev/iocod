# Weapons and damage

Standalone builds only, unless noted.

## Weapons
- Definitions: `code/qcommon/bg_weapon_cod1.c` reads `weapons/sp`, then `weapons/mp`; unknown keys are ignored. Each attribute is listed in [weapon-files.md](weapon-files.md).
- Server fire: `code/game/g_weapon_cod1.c` (hitscan, grenade, rocket, melee). Slots, pickup and drop are there too. `weaponslot <name or number>` takes the seven names in `g_weaponslot.c` and ignores any other. As in retail, asking for the weapon already selected, or an empty slot, does nothing.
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
- A `boltAction` weapon fires again after `fireTime` plus `rechamberTime` (1.33 s for the Kar98k). Read from the stock UO `PM_Weapon`: every shot marks the weapon, and working the bolt is a state of its own that starts once the fire time is over and holds the weapon for `rechamberTime`.
- With `rechamberWhileAds` 0 the sights come down while the bolt is worked, as the stock game does.
- A `clipOnly` weapon with nothing left (a fired Panzerfaust, the last grenade) is taken from the player once the last shot's fire time is over, and the first weapon left comes up. Read from the stock UO game module, which does it as soon as the shot is made.
- A `clipOnly` weapon keeps all its ammo in the clip, with no reserve, as the stock ammo count does: one Panzerfaust is one shot, and three frag grenades are three.
- The Panzerfaust has no `emptyIdleAnim`; the view holds its last frame until the next weapon comes up, since a missing animation leaves the hands in their bind pose.
- The case leaves `rechamberBoltTime` into the bolt (0.4 s for stock rifles; at once if the file gives none). A switch before that keeps it in, and the whole bolt is worked again, sound included, once the rifle is back up; until the case is out it cannot fire or melee. The last round leaves nothing to work. Read from the stock game module, not watched in the running game.
- Not done: a reload that cuts into the bolt (here the bolt is worked first), and the ejected case itself.
- The client and the server still keep their own timer, ammo and reload state. The stock game has one state machine in the player state.
- Pulling the trigger of an empty gun with no rounds left clicks and brings up the first weapon that has any, in slot order; with none it stays. Read from the stock game modules.

## Aiming down sights
- The sights go up over `adsTransInTime` and down over `adsTransOutTime` (`BG_WeaponAdsStep`). Reloading and meleeing lower them; firing does not. A light machine gun differs, see below.
- The zoom (`BG_WeaponZoomFov`), read from the stock UO cgame, covers only the last `adsZoomInFrac` of the way up, and is gone over the first `adsZoomOutFrac` of the way down. World and weapon use the same field of view, worked out before either is drawn.
- The sights come down for a reload and back `adsReloadTransTime` before it ends (before the end of the closing move, when loading round by round). Players nearby hear `reloadEndSound` as that closing move starts. Read from the stock game module.
- Not done: the overlay's own timing.

## Light machine guns
Weapons of class `lmg` (the MG34) are set down before they can be used. Read from the stock UO game and client modules, not watched in the running game.

Stock behaviour:
- The sights input (`+ads`, or `toggle cl_run`) deploys; there is no key of its own. Undeployed it cannot fire or reload.
- With a mount surface 15 units ahead (contents 0x4000, `textures/common/hmgstanding`, or 0x400000, `hmgcrouching`, checked at the feet plus 1) the player stays standing or crouched; anywhere else on the ground they are put prone.
- Setting down takes `adsTransInTime` with `lmgDeployAnim` stretched to it, picking up `adsTransOutTime` with `lmgBreakdownAnim`; `lmgDeployedAnim` is the idle pose. `deploySound` and `breakdownSound` go with them. It fires once the sights fraction reaches 0.99.
- Deployed, the player cannot move, jump, lean, change stance, melee or use. Yaw is held within 55 degrees (`bg_lmg_yawcap`) and pitch within 45.
- Letting go of the sights, another weapon, leaving the ground or death end it.

iocod: pmove sets it down (`PM_Deploy`, so the client predicts it) and keeps it in two new player stats, `STAT_DEPLOY` and `STAT_DEPLOY_YAW`; the server weapon code sets `DEPLOY_LMG` when the held weapon may be set down, and both sides gate firing and reloading with `BG_WeaponReady`.

Not done:
- `trigger_mount` entities, the "setup your weapon" hint and icon, and the refusal message when lying down does not fit (iocod does not check that going prone fits).
- The stock camera moves 19 units back while deployed, and its shots start 19 units ahead of the eye.
- The yaw is centred on the view at deploy time, also when already prone (stock uses the body's direction), and pitch on level.
- Walking speed and no melee while picking the gun up.
- Bots do not know to deploy, and other players are not shown doing it.
- Map machine guns (`misc_mg42`) are a separate system: [map-guns.md](map-guns.md).

## Sway
`bg_gunsway_cod1.c`, read from the code of the stock UO game (not measured in the running game). It turns the gun against the view, never the camera or the user command.

- **Idle:** amount A is `hipIdleAmount` to `adsIdleAmount` by how far the sights are up (a weapon without sights: `hipIdleAmount`, or 80). The stance factor k is 1, `idleCrouchFactor` or `idleProneFactor`, reached at 0.5 a second. With t in ms: pitch `0.01·A·k·sin(0.001t)`, yaw `0.01·A·k·sin(0.0007t)`, roll `0.04·A·k·sin(0.0005t)` degrees.
- **Turn lag:** the `sway*` values, blended to the `adsSway*` ones. The view's change since the last frame, held within `swayMaxAngle`, times `PitchScale`/`YawScale` is the angle the gun trails by, and times `HorizScale`/`VertScale` how far it moves. Both approach by `swayLerpSpeed`. A weapon with an `adsOverlayReticle` does not lag on the sights. The side of the shift is inferred.
- **Shots:** from the hip they go along the view. Once the sights are on their way up they go where the gun points: view plus idle, turn lag and gun kick (a shot's own kick counts from the next one). Server and client each roll their own kick and step the lag at their own rate, as stock's do, so the drawn gun and the shot can differ a little. A scope's picture is drawn at that point. Melee follows the view.
- Not done: shellshock scaling.

## Fire modes
The BAR, FG42, MP44, PPSh and Thompson are two weapon files each, naming one another in `altWeapon`. Read from the stock UO code; not watched in the running game.

- `weapalt` (bound to `m` by the stock defaults) puts the other file in the same slot, which keeps its ammo. It takes `altDropTime` plus the new file's `altRaiseTime`, cancels a reload, and is refused during a shot, a raise or a melee. The slot remembers the mode, so a drop and `getWeaponSlotWeapon` give its name, and `hasWeapon` and pickups know both.
- The view model plays `altDropAnim` fitted to `altDropTime`, with `altSwitchSound`.
- Not done: other players do not hear the switch (that needs a new entity event), the `modeName` and `modeIcon` HUD, and `weapnext` between modes was not traced in stock.

## Recoil
`bg_kick_cod1.c`, read from the stock UO modules and executable.

- A shot sets the view kick velocity to (-pitch, yaw, -yaw/2), each a random value between the `ViewKick...Min` and `Max` of the weapon file: the `ads` values with the sights fully up, else the `hip` ones. It adds to the gun kick velocity from `GunKick...`, `ads` as soon as the sights start up.
- View kick runs in steps of at most 5 msec. The velocity is pulled towards the centre by `ViewKickCenterSpeed` (`ads` past half way up). On the way back the movement is 0.06 of the velocity, so the return is slow. Crossing the centre stops it. Each axis stops at 10 degrees.
- Like the stock engine, iocod adds the view kick to the angles of each user command, so it moves the aim as well as the view. The server needs nothing.
- Gun kick turns only the weapon model: a spring with `GunKickAccel`, `SpeedDecay`, `StaticDecay`, `SpeedMax` (blended by how far the sights are up), held within `gunMaxPitch` and `gunMaxYaw`, and only for weapons with `aimDownSight`.
- The stock server also bends shots by the gun kick on the sights (see Sway). Unchecked: recoil with no weapon or on a deployed machine gun. Not compared side by side in the running game.

## Reloading
`BG_ReloadStep` (`bg_reload_cod1.c`) follows the stock UO `PM_Weapon` and runs on the server (per usercmd) and the client (per frame). The client no longer tells the server how much it loaded (`rld` is gone).

- A reload takes `reloadTime`, or `reloadEmptyTime` for an empty bullet weapon. The rounds go in at `reloadAddTime` in both cases.
- `segmentedReload`: `reloadStartTime`, then one `reloadTime` per group of `reloadAmmoAdd` rounds, then `reloadEndTime`. `reloadStartAdd` rounds go in at `reloadStartAddTime`. A new press of the trigger lets the group in hand finish and ends the reload.
- `noPartialReload` needs room for a whole group, or an empty weapon.
- An empty weapon reloads by itself once its fire time is over.

## Melee and switching
- `BG_MeleeStep`, from the stock `PM_Weapon`: one attack per press; the blow lands after `meleeDelay`, the weapon is busy for `meleeTime`, and it cuts a reload short. Damage is the weapon's `meleeDamage` plus 0 to 4; a weapon without it cannot melee.
- After a switch the server holds fire for the old weapon's `dropTime` plus the new one's `raiseTime`. The client plays the drop and raise animations for those times.

## What other players are told
The server raises one entity event on the player for each weapon action: `EV_FIRE_WEAPON`, `EV_RELOAD_START`, `EV_RELOAD_END` (finished or cancelled), `EV_MELEE` (the swing begins) and `EV_CHANGE_WEAPON`. The event does not name the weapon. A player's own client gets them too, and should ignore them, since it runs the weapon itself. When two happen in one command, the order is switch, melee, shot, reload (`BG_WeaponAction`). cgame plays the shot, reload and raise sounds from the weapon file of the weapon in that player's hand ([sound.md](sound.md)); the melee and the end of a reload are silent.

## Dead and spectating
Neither the server nor the client runs the weapon unless the player is in the normal movement state.

## Movement speed
The weapon in hand multiplies the player's speed by its `moveSpeedScale` (ignored when not above zero), as the stock `PM_CmdScale` does. The server puts it into `ps.speed`, which the client predicts with. The stock game leaves the scale out while sprinting, and so does the server, going by `PMF_SPRINTING` from the move before, so the speed changes one frame after the sprint starts or ends.

## Grenades and rockets
Read from the stock UO game module, with the numbers taken from the weapon file:
- A grenade leaves at `projectileSpeed` along the aim, plus `projectileSpeedUp` upwards, plus the thrower's speed along that line. A rocket flies straight at `projectileSpeed`.
- A grenade explodes after `fuseTime` and bounces off players. A rocket explodes on what it hits, and a direct hit does `damage`.
- The blast falls in a straight line from `explosionInnerDamage` at the centre to `explosionOuterDamage` at `explosionRadius`, measured to the nearest point of the target's box. No radius means no damage (smoke). A blast has no hit location, so no multiplier applies to it.
- The missile entity and its events carry `WP_GRENADE_LAUNCHER` or `WP_ROCKET_LAUNCHER`, so the client can tell the two blasts apart.
- In flight the missile is drawn with the weapon file's `projectileModel` (the entity's `modelindex`), until it blows up. Not done: `projectileTrail`.

Not done: the stock blast is scaled by how much of the target is in sight, iocod's is all or nothing.

## Damage
A bullet does the weapon's `damage` up to `damageInnerRadius`, falls in a straight line to `minDamagePercent` of it at `damageOuterRadius`, and stays there. The result is truncated, then the hit location multiplier applies. Read from the bullet code of the stock UO game module.
- No armour or knockback. For players the gametype script decides, friendly fire included, and applies the damage with `finishPlayerDamage` ([scripting.md](scripting.md#player-damage)). Other entities are damaged directly and keep the `g_friendlyFire` rule.
- Hit locations (`g_hitloc.c`): 19 slots from `info/mp_lochit_dmgtable`. Bullets take theirs from the bone they hit ([below](#bullets-against-players)); the script gets it as `sHitLoc`.
- Death: CoD means of death, weapon drop, no gibs, no engine scoring. The killed callback gets the `sHitLoc` that the killing damage was applied with: what the damage callback passed to `finishPlayerDamage`, or the engine's own when no script decides. A suicide or telefrag reports `none`.
- Use key: 128 units, facing dot 0.76.

## Bullets against players

### Retail
Read from the Call of Duty 1 `game_mp` module and the multiplayer executable on 2027-01-01, by disassembly; not measured in a running game.

- `Bullet_Fire` calls `trap_LocationalTrace` with a priority for each of the 19 hit locations. Bullets of weapons with `rifleBullet` use one map, all others another:

  | | none | helmet, head, neck | torso upper / lower | upper arms, lower arms, hands | upper, lower legs, feet | gun |
  |---|---|---|---|---|---|---|
  | `rifleBullet` | 1 | 9 | 8 / 7 | 6, 6, 5 | 4, 4, 3 | 0 |
  | other | 1 | 3 | 3 / 3 | 3 | 3 | 0 |

- The engine tests the box of each bone of the posed models. The higher priority wins even if it is farther along; with equal priority the nearer wins. Priorities below 2 are never hit. A bone with no part of its own takes its parent's. A bullet that touches no box passes the player.
- The boxes are in `xmodelparts`: after each bone's name come its mins and maxs (6 floats, in the bone's space), and after the last bone one byte per bone, the hit location. The multiplayer player bodies carry boxes on 19 bones or so, including the added `back_*`, `neck` and `head`.

### iocod (`g_hitbox.c`)
- The game module reads the same models (CS_CHARACTERS), `mp/playeranim.script` and animations as cgame, through `qcommon/xmodel_file.c`, `xanim_file.c` and `xpose.c`, and poses a player only when a bullet passes within 96 units.
- The weapon in hand is left out. A player whose skeleton cannot be read keeps the box and the height guess.
- `g_debugDamage 1` prints each bone hit.
- Cost, measured with seven test clients firing submachine guns into one another on `mp_carentan` (container on a desktop PC, Release build): 156 µs a bullet on average, 327 µs at most, and 6 µs a frame to follow movement. The first use of each model and animation reads it from disk; that was not timed.

Not done:
- Clients draw a snapshot behind the server, and there is no lag compensation.
- Weapon actions (fire, reload, melee, switch) are posed on the server from the same events clients get. A melee block with several animations takes them in turn, counted separately by each client and the server, so a swing can be posed with a different one from the one drawn.
- Melee still uses the box and the height guess.
- Nothing was compared shot for shot with the retail game.

## What a bullet goes through

`g_penetrate.c` decides, `G_FireBullet` traces on. Each impact draws its effect, range falloff counts from the gun, and one bullet makes at most 13 hits.

### As the stock game does
Read from the bullet code of the stock UO game module by disassembly, not measured in a running game.

- **Glass** (contents `0x10`): every bullet goes on, at full damage, from 0.25 units further along the pane's normal.
- **Players:** a `rifleBullet` weapon's bullet goes on with half of what it dealt before the hit location multiplier. Range falloff then applies again to that half.
- **Walls** stop every bullet.

In the CoD maps breakable glass is contents `0x10` without `solid`, so ordinary traces pass it and only the bullet trace asks for it. Windows with `solid` are unbreakable and stop bullets.

Not done: breaking the glass, water (the stock bullet trace also hits it), and stock's other bits in that trace mask.

### Through walls (`g_wallPenetration`, off by default)
Not in the stock game. With `g_wallPenetration 1`, a bullet leaves the far side of a thin enough wall with `damage * (1 - depth * resistance / power) * 0.7`, through at most two walls, with an impact on both sides.

| Material | Resistance per unit | Deepest |
|---|---|---|
| paper, cloth | 0.2 | 40 |
| carpet | 0.5 | 12 |
| none given | 1 | 12 |
| wood, bark | 1 | 24 |
| plaster | 1.5 | 24 |
| brick | 3 | 18 |
| dirt, mud, sand, snow | 3 | 30 |
| gravel | 3 | 24 |
| metal | 5 | 8 |
| concrete, rock | 6 | 12 |

| Weapon (`weaponClass`) | Power |
|---|---|
| pistol | 5 |
| smg | 6 |
| rifle without `rifleBullet` | 14 |
| lmg, mg, turret | 18 |
| rifle | 21 |
| rifle with a scope | 28 |

- A bullet stops if `depth * resistance` reaches the power. Other weapons and other surfaces never pass.
- The material is the surface type of the face hit. The depth is found by testing points along the shot, to an eighth of a unit.
- Only the world's brushes count: ground, patches and entities (doors, vehicles) are never passed.
- `g_debugDamage 1` prints each thing a bullet goes through.
- The numbers are a first guess and have not been tuned by play. Bots do not know about thin cover.

## Gaps
- Hits that are not bullets (melee, and blasts) still guess the location from impact height, for a standing player.
- Explosions appear to be scaled by a hit location taken from the blast height.
- `g_weapon.c` holds a second fire path that appears unused.

## UO needs

- **Missing:** vehicles and mounted turrets, binoculars, artillery.
- **Unchecked:** whether all UO weapon files parse, since unknown keys are silently ignored, and whether UO damage rules differ.

## Grenades

Read from the stock UO `PM_Weapon`, and timed the same on server and client.

- Pressing the trigger pulls the pin (`holdFireTime`). The grenade stays in the hand while the trigger is held and is thrown when it is let go, leaving the hand `fireDelay` later.
- With `cookOffHold` (every MP grenade) the fuse runs only from the throw, unless the sights button is pressed or released while the grenade is held: that starts the cooking. A cooked grenade flies with what is left of `fuseTime`, and one held to the end goes off in the hand.
- The grenade is not drawn once the last one has left the hand, and the putaway of a spent grenade or launcher before the next weapon takes its time unseen.
- A semi-automatic that comes up with the trigger still held does not fire until it is pulled again.
- A bounce keeps 0.4 of the speed. The grenade rests once it is under 20 units a second on ground with a normal above 0.7 (`BG_GrenadeBounce`), read from the stock UO game module. With Quake III's bounce, a grenade thrown straight down on a slope of `mp_foy` ended 720 to 800 units away, so it seemed never to go off.
- Not done: the stock game keeps only 0.1 in water and on one kind of surface, and pushes the grenade 0.1 unit off what it hit where iocod pushes 1.
- Not done: a player who dies or switches weapons with the pin out keeps the grenade; the stock game's cooking sound and the fuse on the HUD.

## Picking up
Looking at a weapon within use range shows what `+activate` would do, with the weapon's icon: "pick up" when its slot is free, "swap X for Y" when not, or its ammo when it is already carried and there is room. Stock picks this in `G_CheckForCursorHints` and carries it in the player state; iocod's server sends a `hint` command to the player when it changes, so the protocol is unchanged. Read from the game code; the icon's size and the text's place are not yet compared with stock, and stock's other hints (health, doors, ladders) and its fade are not done.

Taking ammunition says "Picked up ammo for the …" ("Picked up … ammo" for grenades and other weapons that are their own ammunition), walking or by use. When none fits, only the use key is answered, with "Can't carry any more … ammo". A new weapon says nothing. The strings are the stock game's (`game.str`). 
## Health packs
Every stock UO gametype script drops an `item_health` where a player dies (`scr_drophealth`, on by default) and keeps the last 16. A pack heals 25% of full health (small 10, large 50; a `count` key overrides), is taken by walking over it or by the use key, only by somebody hurt, says "Picked up 25 health." even when less was needed, and plays `health_pickup_medium`. The use prompt shows only to somebody who could take it. A taken pack is hidden until the script deletes it. Read from the stock scripts and game code, not run. Not done: the pack settling tilted to a slope, and no-drop volumes.

Frag grenades of every side share one limit, as do smoke and flash grenades (`sharedAmmoCapName` and `sharedAmmoCap` in the weapon file). It applies to pickups, `giveWeapon`, `giveStartAmmo` and `giveMaxAmmo`; the scripts' `setWeaponSlotAmmo` and `setWeaponSlotClipAmmo` ignore it, which is how stock hands out spawn grenades. Read from the stock game module. The `give <weapon>` console command (cheats on) goes the same way, into the slot the weapon file names and into the hand.

A weapon placed in a map is an entity of class `mpweapon_<name>`, and stock maps can leave off the `_mp` that the weapon file has (`mpweapon_bazooka` is `weapons/mp/bazooka_mp`). iocod takes the `_mp` file when there is one, and the name as written otherwise: a single player file of the short name would give other ammo, damage and model.


From the stock UO game module (`Touch_Item`, `BG_CanItemBeGrabbed`, `Pickup_Weapon`), by disassembly.

| Lying there | Walking over it | Use key |
|---|---|---|
| a weapon not carried | nothing | takes it |
| a weapon or grenade already carried | takes its ammunition, if there is room | the same |
| health | taken if hurt | taken if hurt |

- The ammunition taken is the item's clip and reserve together, up to the weapon file's maximum. The item is then gone even if only part fitted.
- A new weapon goes into its own slot. Primary weapons have two; with both full, the one in hand is dropped for it. With both full and something else in hand, neither is given up. A full pistol or grenade slot gives up what is in it.
- Use takes, of what is within 128 units of the eye with dot at least 0.76 to the thing (a brush's middle, otherwise just above where it stands), the one with the lowest distance plus an off-centre cost of 0 to 256, and never through the map's walls. Read from the stock game code; the cost is taken as linear in the dot.
- Not done: weapons sharing one kind of ammunition; `slotStackable`; a grenade thrown away to nothing is not given back by walking over more.

Scripts give a use trigger its own words with `setHintString` (stock Retrieval: picking up the objective), shown with the hand icon. `setCursorHint` is accepted and changes nothing: the hand is the only icon for a trigger. Stock multiplayer maps have no doors or ladder hints, so there are none to show.

## The use key

`+activate` is sent as the Quake III holdable-item button. CoD has no holdable items, so movement does not act on it; only the server does, to use what the player faces.
## A spent launcher

From the stock UO game and cgame modules and `panzerfaust_mp`, by disassembly; not watched in the running game.

- The Panzerfaust leaves the inventory in the move that fires it, but stays drawn for `fireTime` (1 s). Its fire animation throws the tube away, and the last frame stays.
- Then `dropTime` (0.33 s) passes with no putaway animation or sound, and the next weapon is raised: the first with ammunition in slot order.
- No tube lands on the ground, also when the player dies in that second.
- iocod takes it from the inventory at the end of that second, or at once when the player switches or dies. Not done: the stock game holds a switch until `fireTime` is over, and other players play a throwing animation.

## Dropped weapons

- A weapon dropped on death is thrown forward, falls, bounces and comes to rest on the ground. It is gone after 30 s or once picked up, and its owner cannot take it back for the first second.
- Not measured on retail: the throw speed, the bounce and the two times.

## Tracers and whiz-by

The server sends every player's bullet that hits something to all players (`EV_BULLET`: muzzle, end, shooter, and whether a machine gun fired it or it hit a player). Each client then decides for itself, as the retail cgame does (read by disassembly):

- Whiz-by (`whizby`): if the bullet's line passes within 140 units of the camera, at least 64 units from each end, it is heard from 16 units back along the line. The shooter never hears it.
- Tracer, by chance per bullet (`gfx/misc/tracer`): a streak flying from the muzzle at `cg_tracerSpeed` 4500 that stops one length short of the impact; shorter shots have none. A hit on a player draws one still streak somewhere along the shot instead, if it is 100 units or more.

| Cvar (cheat) | Rifle, pistol, SMG | Machine guns (`...lmg`) |
|---|---|---|
| `cg_tracerchance` | 0.4 | 0.7 |
| `cg_tracerwidth` | 0.8 | 1.6 |
| `cg_tracerlength` | 160 | 220 |

`cg_tracerchance 0` turns off whiz-by too for the guns it covers. Not done: the muzzle is taken a little below the eye rather than at the weapon's flash tag, the still streak lasts one frame, retail's night scaling (`cg_tracernightscale`), and vehicle guns.
