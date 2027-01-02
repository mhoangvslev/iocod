# Ray tracing spike

`misc/rtspike` is an experiment, separate from the game: it draws one map's world geometry with
Vulkan ray queries and a movable time of day. The game's renderer does not use any of it.

## Why Vulkan
The goal is ray-traced lighting and a time of day that can change, on more than one vendor's cards.
`VK_KHR_ray_query` runs on NVIDIA RTX, AMD RX 6000 and later, and Intel Arc. Cards without ray
tracing hardware are not served by this; the OpenGL renderer stays for them.

## Material maps: Laigter
`code/thirdparty/laigter` is [Laigter](https://github.com/azagaya/laigter) (GPL-3.0-or-later; CImg
is CeCILL-C, miniz is MIT) as a git submodule, pinned to commit d651eed. The export runs it as a
separate program. Never link it, or any part of it, into iocod: the combined program would then
have to be GPL-3.0. Building it needs Qt 6 (base, OpenGL widgets and tools) and is not part of
iocod's build or CI:

```
python misc/rtspike/make_laigter.py build/laigter   # prints where the program is
```

The submodule stays as upstream has it. The script copies it into the build folder and applies
`code/thirdparty/laigter-iocod.patch` there:

- `image_loader.cpp`: `QImage::mirrored` before Qt 6.9, which has no `flipped`.
- `open_gl_widget.cpp`: no C compound literal, which MSVC rejects.
- `laigter.pro`: the GCC flags and `-lgomp` for GCC and Clang only. MSVC builds without OpenMP, as
  its default one lacks the `collapse` clause Laigter uses.

To move to a newer Laigter, check out the commit in the submodule and rebuild; if the patch no
longer applies, redo it.

On Windows, run the script in a Visual Studio x64 command prompt with Qt's `bin` folder in the
`PATH`; it runs `windeployqt` so the program finds the Qt DLLs. MSVC 2022 and Qt 6.8.3 work
(`qtbase` and `qttools` only, about 0.4 GB with the downloader).

Then add `--laigter <path to laigter>` to the export. `misc/rtspike/laigter.preset` holds the
settings: tiling on, no bevel round the edges (the default bevel shows as a seam on every repeat)
a strength of 180 instead of 250 (too lumpy on plaster), parallax from the height map (the default
gives black and white blobs) and occlusion shaded by height at half strength (the default is white
almost everywhere). It was compared with a few
lines of blur-and-difference in the shader; Laigter's relief was smoother and was preferred.

The export asks for all of Laigter's maps and Vulkan uses none of them by itself: the shader reads
each one. Laigter makes no roughness or metallic map, so this is not a full PBR material set.

| Map | What the shader does with it | Key | Option |
|---|---|---|---|
| normal | bends the surface for sun, lamp, sky and bounced light | N | `--no-bumps` |
| specular | strength of the sun's and lamps' highlights; faint on stone | G | `--no-gloss` |
| occlusion | dims sky and bounced light in the joints, not the sun's | O | `--no-occlusion` |
| parallax | height map: shifts the texture with the view angle, 2 units deep | P | `--no-parallax` |

Parallax is left off cut-outs and blended layers, and changes no geometry: edges and shadows stay
flat. A textured map needs five textures instead of one, which takes `mp_carentan` to about 370 MB.

The tracer itself is in `code/rtworld` (`rt_core.h`), apart from the viewer, so that the game can
use it too.

## In the game
`Ray Tracing` in the video options, or `r_rayTracing 1`, draws the map with the tracer. It takes
effect at once. The renderer (`tr_rt.c`) hands the map's triangles, their textures, sun and lamps
to `code/rtworld` on the first frame, then each frame reads the picture and depth back and draws
them into the OpenGL view in place of the same triangles. Models, effects, marks and HUD are drawn
over it as before. The menu entry is added by the UI code under the fullscreen switch, as the
game's own menu file has none.

| Cvar | Default | Meaning |
|---|---|---|
| `r_rayTracing` | 0 | on or off |
| `r_rtHour` | -1 | time of day, 0 to 24; -1 keeps the map's own sun and sky |
| `r_rtExposure` | 0.15 | brightness; 0.15 is close to the game's own, 1 is the viewer's |
| `r_rtSamples` | 2 | rays per pixel and frame |
| `r_rtDenoise` | 1 | reuse earlier frames and smooth the light |
| `r_rtScale` | 1 | traced resolution, 0.25 to 1 (needs `vid_restart`) |

It needs a card with Vulkan ray queries; without one, or without Vulkan, the console says why and
the game draws as usual. Building without the Vulkan headers submodule leaves it out.

Measured on Linux with a GeForce RTX 5070 Ti, `mp_carentan` at 1920x1080, with the machine busy:
200 to 300 fps off, 66 to 85 standing and 48 to 70 walking on (40 to 75 in a busier run), 137 with `r_rtScale 0.5`. Reading the
picture back through uncached memory had held it to 14 fps. Sharing the image between Vulkan and
OpenGL would avoid the copy altogether.

Known gaps in the game:
- Some grain stays where a surface has just come into view.
- No material maps (Laigter) yet.
- Thin wires are fainter.
- At night trees and bushes glow against the sky, and a wall beside a lamp can turn bright orange.
- Shadows are sharper than the baked ones, branch shadows most: nothing blurs them.

## Props and models
The map's placed props are in the traced scene from the start. Soldiers, vehicles, weapons and
other models are gathered every frame: the renderer poses them as it would for drawing, and their
triangles are copied after the map's and built into structures of their own. GL no longer draws
them. Sprites, effects and see-through surfaces are still GL's, except marks.

Moving models and props are lit by their own vertex normals (flat faces showed on hands). Marks,
such as bullet holes (`polygonOffset` and alpha blended), are traced as layers over what they lie on,
so they take its light; GL had drawn them at their picture's own brightness, glowing at night. A mark
darker than the wall's own picture is therefore darker than the wall.

The first person weapon is drawn in a later pass of its own, without the world and with its own
field of view. That pass keeps its triangles as seen from the eye, stretched to the world's field of
view, and the next picture of the world traces them, so the world lights and shadows the gun. Its
pose is therefore one frame old. It has its own mask so that it is drawn over a wall it pokes into. The tracer marks the gun's pixels in the depth it
returns, and the weapon's pass writes their depth so that the muzzle flash stays behind the gun.
Against a wall the part of the gun inside it is lit wrongly. Gaps: a model outside the view casts no shadow,
and the texture's animation and second stages (shine, detail) are dropped.

A surface counts as see-through when its picture is blended by its alpha, wherever the shader
sorts: decals and terrain blends sort with the solid surfaces they lie on, and taken as solid they
fought with them (signs in fragments, snow in hard triangles).

## Light indoors and fog
Two bounces bring far too little light in through a window, and rooms came out nearly black. The
map's lamps therefore stay on at every hour, as the game's lightmaps have them, and a little light
reaches every surface (0.2 of the sky's). What GL draws unlit (lamp shades, whose shader stage takes
no light) is traced at the same brightness. The map's fog,
which the scripts set, is laid over the traced picture as GL lays it over what it draws, dimmed with
the sky at other hours.

The view rays go through the same points of each pixel every frame. Jittering them, which only
anti-aliases a picture that is added up, made the textures shimmer: in the viewer the change from
one frame to the next fell from 25 to under 1 (root mean square, 0 to 255) once they stayed put.

### Open Image Denoise
Tried beside this filter (2.5.1, `oidnDenoise` on dumped frames, viewer, 2 rays a pixel, two views
of `mp_carentan`). Error against a 256 ray picture / change between frames:

| | view of a street | a room |
| --- | --- | --- |
| this filter | 25.9 / 0.8 | 24.0 / 0.5 |
| earlier frames reused, no blur | 22.3 / 5.1 | 20.4 / 4.6 |
| OIDN alone, high quality | 21.5 / 5.5 | 17.8 / 4.8 |
| earlier frames reused, then OIDN | 19.9 / 3.3 | 18.3 / 3.5 |

OIDN alone visibly smooths cobbles and carpet. After the reuse of earlier frames it keeps them, and
has the lowest error, but changes more between frames. On a GeForce RTX 5070 Ti it takes 5.6 ms
(fast), 8.4 (balanced) or 10.7 (high) at 1920x1080, before any cost of passing pictures from Vulkan.
It is not part of the build.

## Gunfire, effects and your own shadow
The renderer's dynamic lights (explosions, effect lights) are traced as short lived lamps, with one
shadow ray each. A shot from your own weapon adds one for 60 ms at the muzzle when ray tracing is on;
the light of the weapon's pass is carried to the world's picture with the gun, a frame late.

Most stock effects that glow have no light element of their own (the MG42's flash, the grenade's
fire). So every additive effect polygon gives one off too (`rt_moving.c`): from its middle, in the
average colour of its picture times its tint, reaching ten times its half width (96 to 600 units).
Small and nearly black ones give none, and sprites close together make one light, as strong as the
brightest. At most 32 lights a frame; the weakest give way. These numbers are chosen by eye, not
measured from anything.

The player's own body is normally left out of the view. With ray tracing cgame poses it in first
person too and marks it `RF_THIRD_PERSON` (`CG_BodyShadowOnly`, `tests/test_own_body.c`). It is listed for tracing
under its own mask: view rays pass through it, shadow and bounce rays hit it, and rays from the gun
ignore it. GL never draws it.

## Grain
A few rays per pixel leave grain, so `rt_denoise.comp` runs after the tracer. It finds where each
surface was on the last frame and mixes in what it held, rejecting pixels that face another way or
lie in another plane, then blurs the light three times between pixels of the same surface. The
surface's colour is taken out first and put back last, so textures stay sharp.

Only sky and bounced light go through that. The sun's, the lamps' and the short lived lights are
traced along the same rays every frame, have no grain, and are added afterwards: reused from earlier
frames, a moving shadow trailed behind what cast it. The sun gets its soft edge from a few fixed
points of its disk. A still camera keeps 64 frames of the rest (1024 before, long enough to see
what had moved away). With `r_rtDenoise 0` everything is added up together, as before. A change of light
(the hour, a setting) starts again. In the viewer on `mp_carentan`, 2 rays a pixel with the camera
walking: the error against a 256 ray picture fell from 41 to 27 (root mean square, 0 to 255), and
the picture is no longer 28 levels too dark on average, as single noisy frames were.

## Run it
On Linux one command builds the viewer and Laigter, exports the map the first time and opens it.
It says what to install if something is missing. It fetches the Laigter submodule itself.

```
misc/rtspike/run.sh <game folder> [map] [viewer options]
```

The game folder is the one holding `main` and `uo`, in any case. Everything lands in
`build/rtspike`; delete the `.rts` file there to export again. It needs a card and driver with
Vulkan ray queries (`vulkaninfo | grep ray_query`). The viewer stops with a message without one.

By hand, on Windows or Linux: Python 3, CMake and a C compiler, and SDL2 on Linux (Windows uses the
copy in `code/thirdparty`). The Vulkan headers come from the Vulkan SDK, or are downloaded.

```
cmake -S misc/rtspike -B build-rtspike -DCMAKE_BUILD_TYPE=Release
cmake --build build-rtspike --config Release
python misc/rtspike/export_scene.py --data <game folder> mp_carentan carentan.rts
# the program is build-rtspike/Release/rtspike on Windows, build-rtspike/rtspike on Linux
build-rtspike/rtspike carentan.rts
```

The scene file holds game data: keep it out of git.

Measured on Windows before bounced light, bumps and exposure were added, with MSVC and a GeForce RTX 5070 Ti, `mp_carentan` at 1920x1080: 0.7 to
0.8 ms per sample with `--shot`, and the window holds 240 fps, the monitor's refresh rate (it is
vsynced). The first seconds after opening can be much slower. AMD and Intel cards are not tried yet.

With bounced light, bumps and exposure, same card and map: exporting with Laigter takes about 85 s,
`--shot` at 1920x1080 takes 3.7 to 3.9 ms per sample, and a 1920x1080 window (four samples per
frame) runs at about 200 fps.

With all four maps: exporting takes about 140 s, `--shot` takes 4 to 5 ms per sample and the window
runs at about 180 fps. Switching gloss, occlusion and parallax off makes no difference that shows
above the run-to-run spread.

| Input | Does |
|---|---|
| W A S D, Space, left Ctrl, left Shift | fly, up, down, fast |
| Right mouse drag | look |
| `[` `]`, or drag the bar at the bottom | change the hour |
| T | let time run, one game hour a second |
| B | bounced light on or off |
| N | surface bumps on or off |
| G, O, P | highlights, occlusion, parallax on or off |
| L | switch between ray tracing and the game's baked lightmaps |
| Esc | quit |

`--shot out.ppm --hour 7 --pos x y z --angles pitch yaw --samples 64` writes a picture without a
window. The console prints the position and angles, to repeat a view. `RTSPIKE_VALIDATE=1` turns on
the Vulkan validation layer.

## How it works
- One compute shader (`code/rtworld/rt_world.comp`) traces everything, including what the camera sees. This is
  not how a game renderer would draw the first hit; it keeps the spike small.
- Each sample traces a path: the sun or moon and each lamp in range from the surface seen, then up
  to two bounces off other surfaces, which also collect sky light. With bounce off, one sky ray and
  a flat fill stand in. The window takes four samples per frame, and frames add up while nothing
  changes, so the picture is grainy while moving and clears when still.
- Exposure follows the average brightness of the last picture, only part of the way, so dim rooms
  stay dim (`RT_Exposure`).
- Bumps, highlights, occlusion and parallax come from maps that Laigter makes from each texture
  at export (below). Without `--laigter` the surfaces stay flat and matt.
- Solid, cut-out and blended triangles are separate acceleration structures. Cut-outs test the
  texture's alpha for each candidate hit; blended layers (dirt, grass edges) are drawn over the
  solid hit, nearest last. Sky surfaces are left out, so a ray that leaves the map sees the sky.
- The sun passes through the worldspawn `sundirection` in the afternoon (`code/rtworld/rt_sun.c`), with the
  map's `suncolor` and `sundiffusecolor`. Its ray-traced shadows on `mp_carentan` line up with the
  baked ones. At night a moon stands opposite and the map's `light` entities are switched on.

The shader is committed compiled (`rt_world_spv.h`). After editing it:

```
cd code/rtworld
glslangValidator -V --target-env vulkan1.2 rt_world.comp --vn rt_world_spv -o rt_world_spv.h
```

Tests: `tests/test_rt_sun.c` for the time of day, `python misc/rtspike/test_export.py` for the
map export (not run by the automated builds).

## Not in the spike
- Models: props, trees, vehicles, players and weapons. Their baked shadows show in the lightmap
  view with nothing standing there.
- Reflections, glass, water, fog, cloud textures.
- Mipmaps and denoising.
- The lamps' brightness and colour at night are a guess from the entity values, not retail light.
