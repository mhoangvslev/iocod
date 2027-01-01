# Test maps

`misc/testmap.py` writes a small map that retail Call of Duty and iocod can both run, so that one
question can be asked of both games. The first map, `iot_snow`, is flat snow in a sky box under one
sun: it is meant to answer why some snow goes white in iocod.

## Use

The work folder must be named `Call of Duty` (the compiler finds its files by that name) and must not
be a game install; the tool refuses one. Everything in it stays out of git.

```
python misc/testmap.py write   --work "<scratch>/Call of Duty" --stand-ins
python misc/testmap.py compile --work "<scratch>/Call of Duty" --tools <folder with q3map.exe>
python misc/testmap.py light   --work "<scratch>/Call of Duty"
```

- `write` makes `uo/maps/mp/iot_snow.map` and `.gsc`. `--sunlight`, `--sun-pitch`, `--sun-yaw` and
  `--ambient` set the sun.
- `--stand-ins` adds just enough material definitions to compile without game data. Leave it out for
  a map to look at: put copies of the game's `.pk3` files in the work folder's `main/` and `uo/`.
- `compile` builds, computes visibility and lights the map. The compilers are the ones in the mod
  tools (`UOTools/bin`). Outside Windows it runs them with `wine`.
- `light` prints the mean colour the compiler baked onto the snow, which is what both engines start from.
- To run the map, copy `iot_snow.bsp` and `.gsc` to `uo/maps/mp/` of a **copy** of the game (or of
  iocod's home folder) and use `devmap iot_snow`.

Map names start with `iot_` so that a loose test map never replaces a stock one.

A new map is a function that returns `.map` text, like `snow_map`, built from `brush` and `entity`.
Its tests go in `tests/test_testmap.py`, which needs neither game data nor a compiler and runs with
`ctest`.

## What has been checked

| Step | State |
|---|---|
| Build and visibility under Wine, with stand-ins | works |
| iocod's dedicated server loads the result | loads collision and runs; scripts need game data |
| Lighting (`flare.exe`) under Wine | fails: "Filesystem call made without initialization" |
| Lighting on Windows | **not run** |
| Compiling with the game's own materials | **not run** |
| Running the map in retail | **not run** |

So no brightness number has been measured yet. That needs a Windows run.

## The `.map` format

Quake 3's text format, with these differences:

- A face ends in nine numbers after the material name (shift, shift, rotation, scale, scale, then four
  more), one more than in Quake 3. Material names leave out `textures/`.
- A face's three points `a b c` are read so that `(a-b) x (c-b)` points out of the brush.
- Curved and terrain patches appear as `patchDef5` and `patchTerrainDef3`.
- The UO editor saves its own XML project and layer files, and exports `.map` for the compiler.

## The compiler

- It is id's `q3map` as extended by Infinity Ward and Gray Matter, and writes BSP version 59
  ([maps-and-collision.md](maps-and-collision.md)).
- **It exits with 0 on failure.** A brush wound the wrong way is dropped in silence
  (`0 total world brushes`), so the tool reads the output instead of the exit code.
- A material name such as `snow@name` is a type (`snow`) and an image. The type's surface properties
  and drawing stages come from `shadertypes/world/<type>.stype`. A shader script may not use `@`.
  The stock snow type draws the image, then multiplies by the lightmap once.
- The same game folder needs a `default.cfg` in `uo/` or `main/`.
- Collision for static models is baked into the BSP at compile time. Vehicle collision is there too,
  as one `script_vehicle_collmap` brush model for each vehicle type, named by its `targetname`.
- The lighting program is separate (`flare`). It is reported to look for the game in `../game` next
  to its own program file, so the tool copies both into `flaretool/`. This is the untested part.

## Sun keys

On `worldspawn`: `sunlight` is the strength (1 is full bright, 2 full overbright on a surface facing the
sun) and `suncolor` its colour; `sundirection` is pitch, yaw, roll; `ambient` with `_color` is the base
light; `diffusefraction` moves part of the sun into sky light; `minlight` is a floor for lightmaps.
`snow_map` turns the last two off so that the result depends on the sun alone.

## Retail sky

Stock sky images are painted with their lower half in the map's fog colour. A fix for fogged skies
can rely on that for `mp_foy`; other maps are unchecked.
