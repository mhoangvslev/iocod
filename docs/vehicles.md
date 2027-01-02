# Vehicles

What UO's vehicle definitions hold, how retail uses them, and what iocod does with each.

**Source:** the stock data and scripts, and a static reading of the retail UO game. Nothing here was measured in the running game. "Unverified" marks an inference. Stock values are not recorded; read them from the player's own files at run time.

## iocod today
- `precacheVehicle` reads the named definition (`g_vehicle_def.c`) and warns if the data has none. Nothing uses the values yet. A `script_vehicle` is a static model, moved to the ground at spawn unless it is artillery.
- There are no seats, turrets, movement, vehicle damage or vehicle HUD.
- `isinvehicle` and `getvehicleowner` are stand-ins. `spawnvehicle`, `fireturret`, `firealtturret`, `firegunner`, `linkto`, `dodamage` and `setcontents` do not exist.

So every attribute below is read but **not implemented**.

Players are stopped by a parked vehicle: `G_SolidVehicles` puts the brushes of the `script_vehicle_collmap` named after the vehicle's model on an unseen entity at the vehicle's origin and angles. Bullets pass through; what stops them in retail multiplayer is unverified. On `mp_foy` the collmaps are clip brushes around their own origin, with player and monster clip and no solid bit.

## Definition files
One key and value text file for each vehicle in `vehicles/`, with a `VEHICLEFILE` header. The file name is the `vehicletype` that a map or `spawnVehicle` names. Retail ignores unknown keys, leaves missing ones at zero, and takes at most 64 files of under 8 KB each. The files ending `_mp` carry the full multiplayer set; multiplayer knows more keys (marked MP) than single player.

`maxSpeed`, `accel`, `collisionSpeed` and `engineSndSpeed` are written in miles per hour and turned into inches per second on load.

Types: W four wheels, T tank, A artillery, P plane, B boat. Retail's code has behaviour for W, T and A. Planes and boats only follow paths.

### Identity and seats
| Key | Meaning | Types | Used for |
|---|---|---|---|
| `type` | vehicle class | all | movement model, ground conform, seat animations, camera |
| `steerWheels` | front wheels visibly steer | W, one T | steer angle sent to clients |
| `texureScroll` (stock spelling) | tracks or tyres scroll | W T | client drawing, unverified |
| `texureScrollScale` | scroll rate factor | W T | unverified |
| `quadBarrel` | four barrels | one A | turret firing, unverified |
| `hasGunner` | has a gunner seat | W T B | seat choice; in single player such a vehicle cannot be driven |
| `numPassengers` MP | passenger seats | W | seat choice |
| `useHintString` MP | localized use prompt | W T A | hint on looking at it |

### Movement
| Key | Meaning | Types | Used for |
|---|---|---|---|
| `maxSpeed` | mph | P W T B | speed cap, scaled down in multiplayer, halved in reverse |
| `accel` | mph per second | P W T B | throttle |
| `rotRate` | degrees per second | W T B | yaw rate limit |
| `rotAccel` | degrees per second squared | W T B | yaw acceleration |
| `maxBodyPitch`, `maxBodyRoll` | degrees | W T A B | body lean limits; where clamped is unverified |
| `suspensionTravel` | inches | W T, some P B | ground trace depth; also sent to clients for the wheels |
| `accelFwdRollDegrees` MP | pitch lean from acceleration | W T A | body pitch spring |
| `accelSideRollDegrees` MP | roll lean | W T A | body roll spring |
| `accelSpringTension` MP | stiffness of those springs | W T A | same |
| `stepsize` MP | height it can climb, inches | W T A | step and slide movement |

### Collision and damage
| Key | Meaning | Types | Used for |
|---|---|---|---|
| `minsX/Y/Z`, `maxsX/Y/Z` MP | box in inches (`minsZ` is never set) | W T A | half of it is the movement trace box; single player uses a fixed box |
| `collisionFrontDist`, `collisionBackDist` MP | reach ahead and behind | W T A | collision probes |
| `collisionDamage` | crush damage factor, unit unverified | W T P | running over and ramming |
| `collisionSpeed` | mph threshold | W T P | same |
| `bulletDamage`, `grenadeDamage`, `projectileDamage` | on or off | W T A P B | that damage type hurts it, unverified |
| `dmgScaleFront`, `dmgScaleSide`, `dmgScaleBehind`, `dmgScaleUnder`, `dmgScaleBullet` MP | percent, by side hit or for bullets | W T A | formula not traced |

### Driver's and gunner's guns
| Key | Meaning | Types | Used for |
|---|---|---|---|
| `turretWeapon` | main gun's weapon file | T A B, one W | attack raises `turret_fire`; the script calls `FireTurret`; reload is the weapon's fire time |
| `turretAltWeapon` MP | coaxial machine gun | T | raises `turret_alt_fire`; script calls `FireAltTurret`; reload and heat not traced |
| `turretHorizSpanLeft/Right`, `turretVertSpanUp/Down` | degrees | A T W B | aim limits; with no horizontal span, aiming turns the hull |
| `turretRotRate` | degrees per second | A T W B | turret speed; at zero on a jeep, attack sounds the horn (medium confidence) |
| `turretGunnerWeapon` MP | top machine gun | W T | raises `turret_gunner_fire`; script calls `FireGunner` |
| `turretGunnerHorizSpanLeft/Right`, `turretGunnerVertSpanUp/Down`, `turretGunnerRotRate` MP | degrees, degrees per second | W T | gunner's aim limits and speed |

### Sound
| Key | Meaning | Types | Used for |
|---|---|---|---|
| `lowIdleSnd`, `highIdleSnd`, `lowEngineSnd`, `highEngineSnd` | sound aliases | P W T B | looping engine sound, blended between idle and driving |
| `engineSndSpeed` | mph where the blend tops out | all | curve unverified |
| `turretSpinSnd`, `turretStopSnd` | aliases while a turret turns and stops | A T W B | jeeps use them for the horn |
| `impactSnd` MP | collision sound | T W | |

## Manning the Flak 88

Use, looking at the gun's collision within 128 units of the eye, mounts a free one (`g_vehicle_gun.c`, any `script_vehicle` whose definition is `artillery`); use again gets off. As in the stock game the gunner stands 64 behind the gun and gets off 69 behind and 9 to its right. The mount travels in the same player stats as a map's machine gun ([map-guns.md](map-guns.md)), so movement and the gunner's own weapon are stopped on both sides without a protocol change. The scripts are told `activated` (seat 1, player) and `deactivated` (player).

The gun turns and elevates toward the point under the gunner's crosshair at the definition's `turretRotRate` (20 degrees a second), within its `turret*Span*` limits, and stays where it was left. A map entity's `harc` holds the gun to that many degrees either side of how it was placed, while the view still turns as the definition allows. The server sends the aim in the entity's `angles2`; the client poses `tag_turret` and `tag_barrel` from it (`xpose.c`), so nothing changes on the wire. The gunner goes round with the gun, and the definition's `turretSpinSnd` and `turretStopSnd` play.

The view is the stock one, 36 behind the gun, 33 to its left and 69 up (`bg_vehicle_gun.c`), and the ammo counter and stance icon are hidden.

Attack, once the gun is loaded, notifies `turret_fire` on the vehicle; the script answers with `FireTurret`, which sends the definition's `turretWeapon` shell from `tag_flash` along the barrel with that file's speed, damage, blast, muzzle effect and fire sound. `isTurretReady` and `get_fire_time` (milliseconds left) follow its `fireTime`; the script plays the reload sound and draws the reload reticles.

On foot, looking at a free gun, the server names it in the player stats (`BG_TurretHint`) and the client shows `GMI_VEHICLE_FLAK88_HINT` with the use key. On the gun the client draws the stock dark T at screen centre.

The stock hand icon (`hintActivate`) is drawn under the hint.

A shell in flight plays its weapon file's `projectileSoundBlend1`; stock mixes in `projectileSoundBlend2`, which is not done. Other players see the gunner behind the breech in `pb_standMG42gunner_aim_forward_level`, facing along the barrel (the entity's `otherEntityNum` names them).

The server turns the gun and the client blends between two snapshots. The view sits on the gun, so `CG_SetFrameInterpolation` runs before the view is placed; with the last frame's value the gun jumped at every snapshot while turning.

## Sitting in jeeps and tanks

Use, looking at the collision of a `tank` or `4 wheel` vehicle within 128 units, takes the driver's seat, or the next free one (`g_vehicle_seat.c`); use again gets out, on the ground beside the seat. The weapon keys go to the next or previous free seat (the client sends `vseat`). Seats sit on model tags: `tag_player` (driver; 20 lower in a tank), `tag_secondary_player` (a jeep's gunner), `tag_passenger`; a tank's gunner 39 under `tag_secondary_player`, 10 forward and 5 left. The camera is on the same tags and stays level (`bg_vehicle_seat.c`). The scripts are told `activated` (seat, player) and `deactivated`, and `isInVehicle` answers for the seated. A boarder faces ahead, and a seat is kept for 1.75 s, as stock locks a jeep's.

The HUD draws the vehicle's outline with your seat in place of the stance icon (`gfx/hud/hud@jeepbody` or `hud@tankbody`, then the seat's picture); the picture turns as you look around, a passenger's ammo counter moves up above the vehicle's bars, and a tank also gets `hud@tankbarrel` (along the hull until turrets turn). Scripts' `getTime` is in milliseconds, as the stock capture bar needs, and `scaleOverTime` grows a HUD element.

Seen from outside, the crew take the lines of `mp/playeranim.script` for their seat (`mounted`, `vehicle`, `vehicle_motion`), carried to other clients in the player entity (`otherEntityNum` the vehicle, `otherEntityNum2` the seat). A tank's driver is not drawn. The driver and gunner hold no weapon and play the level clip only (no steering or firing blends); the passenger keeps theirs, but can't use it yet.

The gunner of a jeep or tank fires its machine gun (`turretGunnerWeapon`, `g_vehicle_mg.c`). The gun follows the view, all round and `turretGunnerVertSpan*` up and down, turning `tag_secondary_base` and `tag_secondary_gun`; a jeep's gunner goes round with it. Holding fire notifies `turret_gunner_fire`, the script answers `fireGunner`, and bullets leave `tag_secondary_flash`. Heat is a map machine gun's, and `getGunnerHeat` and `getGunnerOverheating` feed the script's heat bar. Others see the gun turn from the gunner's view angles; the server says which weapon and effects in a `CS_TURRETS` string named by the vehicle's `time2`. Not done: the tank's coax gun.

Nothing drives yet, and no tank cannon fires. Also not done: a passenger using their own weapon, seated third-person animations, the chase and barrel views, and the script builtins for damage, capture and respawn (`doDamage`, `setContents`, `spawnDuplicate` and others).

## What a vehicle needs besides its definition
- **Turret weapon files.** 25 are referenced. They name the ammo type, the tank shell model, muzzle effects, sounds, kill icons and explosion type.
- **A model**, named by the map or script, not the definition, with damaged, destroyed and snow variants.
- **Model tags.** Retail looks up `tag_player`, `tag_detach`, `tag_popout`, `tag_body`, `tag_turret`, `tag_barrel`, the coaxial, secondary player, gun and base tags, chase and aim cameras, four flash tags of each kind, six wheels and four passengers; the client also `tag_steeringwheel`. A driven vehicle needs `tag_player`, `tag_barrel` and `tag_flash`. Wheels and tracks need the wheel tags to follow the ground.
- **A collision hull:** a `script_vehicle_collmap` brush entity named after the model.
- **Script effects and HUD:** explosion, burning, smoke, water and fire effects; jeep and tank icons, health bar, shell-ready icon and tank reticles.
- **Standing on the ground.** Maps put tanks and jeeps above the ground, and the stock game fits them to it. It leaves `artillery` (the Flak 88) exactly at its map origin, so iocod drops only the other types. It also tilts them: `g_vehicle_ground.c` lays each on the least squares plane through the ground under its `tag_wheel_*` bones, which matches the stock game's settled tanks and jeeps on `mp_foy` to 0.7 degrees and 2.5 units. The definitions' `maxBodyPitch` and `maxBodyRoll` do not limit a parked vehicle.
- **The turret at rest.** A parts file saves `tag_turret` as it was modelled: the Flak 88 is saved turned 23 degrees. The stock game shows the gun straight ahead of the vehicle's angles, so iocod zeroes that saved turn for a `script_vehicle` (drawn as `xmodel/...?turret`). Aiming turns it from there.

## Scripts
`_jeepdrive_gmi`, `_tankdrive_gmi` and `_flak_gmi` run the HUD, capture timer, firing and respawn; `_jeepeffects_gmi` and `_tankeffects_gmi` the damaged models and explosions. They wait on `activated`, `deactivated`, `vehicle_deactivated`, `turret_fire`, `turret_alt_fire`, `turret_gunner_fire`, `damage`, `death` and `vehicle_collision`, and call `spawnVehicle`, `precacheVehicle`, `getVehicleOwner`, `radiusDamage` and `setModel`. They never read the definition's keys.

## Decisions
- Vehicles are simulated with Jolt, with retail numbers as targets (maintainer, 2026-12-31; see [movement.md](movement.md#decisions)).

## Next steps
Each starts with a failing test.
1. The script pieces the stock scripts need: `spawnVehicle`, `linkto`, `dodamage`, `setcontents`.
2. Fixed guns (artillery): seats, aim limits, then firing, which needs projectiles.
3. Vehicle damage and death.
4. Driving on Jolt, once retail movement has been measured.

## Open questions
Client use of texture scroll; `quadBarrel`; how the damage switches and scales combine; the unit of `collisionDamage`; body lean limits; the engine sound curve.

A jeep's passenger keeps their own weapon: fire, reload, aiming, grenades and melee, from an eye 32 above the seat (`BG_TurretHandsFree`). Others still see them holding it still.
