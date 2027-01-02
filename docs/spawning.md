# Spawn points and parked vehicles

Mainly `code/game/g_spawnpoint.c`.

## placeSpawnpoint
Gametype scripts call `placeSpawnpoint()` on every spawn point when the map starts, and later spawn players at that point's origin. Mappers leave points a little above or inside the ground. Terrain only stops what comes down on it, so a player spawned a few units inside it falls under the map.

Retail UO 1.51 does this, and iocod now does the same:

1. Sweep the player's box (-15 -15 0 to 15 15 72) from the point 128 units up.
2. Sweep it down from where that ended, up to 262144 units.
3. Move the point to where it landed and remember the ground entity.
4. If the box is still in solid there, print a warning.

iocod sweeps with `MASK_PLAYERSOLID`. Retail's mask has two more content bits (`0x10`, `0x800000`) that iocod's player collision does not use.

## Vehicles
Stock maps place `script_vehicle` above the ground (8 to 231 units on `mp_foy`), where retail's vehicle physics lets them fall. Vehicles are not simulated yet, so `G_DropVehicle` moves each one down at spawn, from 64 units above its origin to the first solid under it. It keeps the map's angles, so on a slope one end floats or sinks. Where retail comes to rest has not been measured.

## How it was found and checked
- The retail behaviour was read statically from the UO 1.51 multiplayer game library. Retail was not run.
- Before the change, a temporary print in `placeSpawnpoint` traced every point on two stock maps. On `mp_foy` a point near `1974 2295 176` was inside the terrain, and teleporting there put the player under the map.
- After the change the same check found no point on `mp_carentan` (185) that falls or sits in solid, and 193 clean points of 195 on `mp_foy`.
- `tests/test_spawnpoint.c` covers the sweeps with made-up terrain and needs no game data.

## Placed weapons

Maps put `weapon_*` and `mpweapon_*` pickups in the air; they fall to the floor at spawn, unless spawnflags has 1 (suspended). Seen in stock at the satchel charges on `mp_foy` (about -415 7340), which iocod left hanging on the wall. How far and with what box retail traces has not been measured. Unit test `weapon_drop`.

## Gaps
- Two points on `mp_foy`, near `390 4327 -204` and `387 4324 -208`, still overlap something and log the warning. A player there can walk away. Retail was not checked for the same warning.
- A script spawn goes through `TeleportPlayer`, which by the code pushes the player forward at 400 units a second. Retail probably does not; this is unverified.
