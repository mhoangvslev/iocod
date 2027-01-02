# Maps and collision

## What is added
- **BSP version 59**, detected at run time: types in `code/qcommon/qfiles.h` (~484), loader `CM_LoadMapCod1` in `code/qcommon/cm_load.c`. Lumps are stored as length then offset. Loads materials, planes, nodes, leafs, brushes (first six sides are the axial extents), submodels and entities.
- **Collision patches and terrain** (lumps 24 to 26): `CMod_LoadCollisionPatches`, `CM_GenerateTerrainCollide` in `cm_patch.c`.
- `maps/x.bsp` falls back to `maps/mp/x.bsp`. A bad inline model index returns 0. Leaf brush traces are bounds-checked.

## Point traces on terrain
Terrain is a soup of triangles, and a point trace (a bullet, a grenade) along a shared edge could miss both and go under the map. A terrain triangle now counts a hit up to 0.125 units past its edge (`tests/test_terrain_trace.c`). Measured on `mp_foy` near the road before the change: about 0.3% of a sweep of grenade throws ended below the ground. The amount is iocod's choice, not the stock game's.

## What a surface stops
A collision patch or terrain takes its material's contents, as brushes do (`CM_Cod1PatchContents`, `tests/test_patch_surface.c`). Bit `0x2000` (`CONTENTS_SHOTCLIP`) stops bullets and blasts without stopping players: concrete pipes are only that, with invisible `clipplayer` walls inside, so a crouched or prone player crawls through. Retail's `bulletTrace` mask includes it; measured on `training` by which stance gets through (crouched and prone; standing does not). Window glass (`0x10`) is kept solid, because that bit means slime here. Maps name some textures more than once with different contents, so go by material index.

Not checked: traces that name `CONTENTS_SOLID` alone (ejected shells, particles) pass through shot-clip surfaces.

## Game differences
UO `mp_foy` has terrain patches with fewer than three indices; they are skipped.

## Gaps
- Visibility is not read: everything is visible.
- Submodels get brushes only, no patches.
- A patch header's first 32 bits are the material index (low 16 bits) and the type (`0x10000` terrain). Surface flags come from that material; on `mp_foy` all 2990 headers index a valid one.
- `qfiles.h` and the loader describe lumps 24 to 26 differently.
- Possible fault: `cm.surfaces` is sized by patch count but indexed by leaf surfaces (`cm_trace.c` ~274, ~717) without a bounds check.

## UO needs

- **Met:** `mp_foy` collision loads (empty terrain patches are skipped).
- **Unknown:** other UO maps, and whether UO adds BSP data that is ignored. Only `mp_foy` has been loaded.

## Model collision

An xmodel file carries collision triangles beside what is drawn. `script_model` entities are solid by them, which is how the `mp_foy` bunkers have floors, walls and stairs. Map props (`misc_model`) need nothing: the map compiler baked their collision into the BSP.

- `qcommon/cm_xmodelcoll.c` reads the triangles and sweeps a box against them; unit test `xmodelcoll`. A surface with no content bits is drawn only.
- `qcommon/cm_xmodel.c` keeps the loaded models by name. It is cleared with the map.
- The game calls `trap_SetXModel` (`G_SetModelCollision`) when a `script_model` spawns or gets a model. The server then links the entity by the turned model's bounds, so models that scripts move or turn keep up, and sends `SOLID_XMODEL` so the client predicts against the same triangles.
- `notsolid` and `solid` work on them. `pointContents` ignores them: triangles enclose nothing.
- Vehicles and `script_vehicle_collmap` are not covered.
