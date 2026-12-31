# Maps and collision

## What is added
- **BSP version 59**, detected at run time: types in `code/qcommon/qfiles.h` (~484), loader `CM_LoadMapCod1` in `code/qcommon/cm_load.c`. Lumps are stored as length then offset. Loads materials, planes, nodes, leafs, brushes (first six sides are the axial extents), submodels and entities.
- **Collision patches and terrain** (lumps 24 to 26): `CMod_LoadCollisionPatches`, `CM_GenerateTerrainCollide` in `cm_patch.c`.
- `maps/x.bsp` falls back to `maps/mp/x.bsp`. A bad inline model index returns 0. Leaf brush traces are bounds-checked.

## Game differences
UO `mp_foy` has terrain patches with fewer than three indices; they are skipped.

## Gaps
- Visibility is not read: everything is visible.
- Submodels get brushes only, no patches.
- All patch contents are forced to `CONTENTS_SOLID`.
- `qfiles.h` and the loader describe lumps 24 to 26 differently.
- Possible fault: `cm.surfaces` is sized by patch count but indexed by leaf surfaces (`cm_trace.c` ~274, ~717) without a bounds check.

## UO needs

- **Met:** `mp_foy` collision loads (empty terrain patches are skipped).
- **Unknown:** other UO maps, and whether UO adds BSP data that is ignored. Only `mp_foy` has been loaded.
