# Rendering

`renderergl1` is removed; only `renderergl2` remains. Under `code/renderergl2/` unless noted.

## World
- **BSP v59** (`tr_bsp_cod1.c`): triangle soups, 512x512 lightmaps, vertex colour, submodels. No fog; every leaf marks every surface; opaque front-sided shaders are forced two-sided.
- **Cells** (`tr_world.c` ~750): cells and cull groups are loaded, but surfaces are only frustum-culled. Portals, AABB trees and occluders are not implemented.

## Materials
- `tr_shader.c`: `map clamp`, `constLighting`, sorts `outerBlend` and `distortion`, decal offset. Parsed and ignored: `perlight`, `requires`, `waterMap`, `cubemap`, `texEnvCombine`, vendor blocks, `nofog`.
- `nextbundle` starts a second texture unit. A `$lightmap` there lights the stage (`renderercommon/tr_nextbundle.c`, unit test `nextbundle`); the stage keeps its own blending, which is how the dirt and snow overlays on terrain are written. Any other second unit (water overlays, masks) is ignored.
- Standalone only (~3611): alpha test or blend is guessed from the material name. `foliage_detail@` (grass tufts) is cut out like `foliage_masked`. The car windows (`glass_blend_*@civcar_windows`) are model skins blended by name. `foliage_masked` images store the mask inverted (leaves are alpha 0, the empty card about 0.86), so they keep alpha below 0.5; other `_masked` images keep 0.5 and above. `_cullnone` in the name draws both sides. Leaves are not yet compared with stock for frost and brightness (there is no fog yet).
- Lightmapped materials without a script, solid or blended, are multiplied by the vertex colour as well as the lightmap, as stock draws them: at the south spawn of `mp_foy` the colour is about 0.74, and without it solid snow ended in a step against its tinted overlay.
- A blended material without a script (`decals/`, `decal@`, `transparents/` or `_blend@` or `glass_blend` in the name, e.g. the trim decals and the river banks `dirt_blend@riverbank_foy` on `mp_foy`, whose snow bands are alpha 0) is lit by the surface's lightmap, like the wall under it; the vertex colour tints it and its alpha fades it (`tr_implicit.c`, unit test `implicit_shader`). How retail picks the stages for such a material has not been read from the executable.
- `tr_image_dds.c`: DXT1 alpha, and software DXT decoding for GLES and WebGL (base mip only).

- Map fog: `setCullFog` (linear) and `setExpFog` reach the client in `CS_SCENEFOG` (`g_fog.c`) and the renderer applies it in the generic and lightall shaders (`r_sceneFog`), OpenGL2 only. Linear fog leaves the sky unfogged: the `env/foy` pictures are already painted flat, at about the `setCullFog` colour, from halfway down, with clouds above. Exponential fog still covers the sky, which has not been compared with retail. The transition time and cull distance are not used.
- Standalone defaults draw without HDR or post-processing (`r_hdr 0`, `r_postProcess 0`, `r_mapOverBrightBits 1`), which matches retail brightness indoors and on roofs on `mp_foy`. A saved config keeps its old `r_hdr` and `r_postProcess`.

## Sun
A sky shader's `sunfile <name>` names `scripts/<name>.sun`; the direction is the worldspawn `sundirection` (pitch, yaw). `tr_sunfx.c` draws it after the world, with the rules in `renderercommon/tr_sunfile.c` (unit test `sunfile`), which follow the stock executable:

- **Disc:** `r_sunsprite_shader`, half width `r_sunsprite_size` x 0.00131109 as a tangent, hidden by world geometry.
- **Lens flare:** grows linearly in the cosine of the view angle from `min_angle` to `max_angle`; half width `(min_size + max_size * f) / 2` on a 640 wide screen, alpha `max_alpha * f`.
- **Blind and glare:** the view is darkened by up to `r_sunblind_max_darken` and washed out by up to `r_sunglare_max_lighten`, each with its own fade times. The flare is drawn on top of both.

How much of the disc is covered is measured with an occlusion query, one frame late. The sun is not fogged. `r_sunEffects 0` turns it off. Not drawn in mirrors and portals.

## Static models
- `xmodel/shadow_*` props are not drawn: each sits inside a visible `script_model` tree (same origin, angles and scale; 204 of 209 across the stock maps) and stock shows no trace of it. Drawn, their flat cards made dark blobs in the winter trees on `mp_foy`. The 5 without a twin, all in `tankdrivecountry`, have not been checked in stock.
- `misc_model` and `misc_gamemodel` without a `targetname` are placed by the renderer from the map's entity string (`R_LoadCod1StaticModels` in `tr_bsp_cod1.c`), v59 maps only. They are world surfaces (`SF_STATICMODEL`) that share their model's vertexes, so they need no entity and no `refEntity_t`. `modelscale` and `modelscale_vec` are applied.
- The server frees the same props (`SP_static_model`), so the two rules must stay the same.
- They are frustum culled one by one. No dynamic lights or decals on them. Their lighting is computed once, when the map loads. Frame time with them has not been measured.

## Models and animation
- **XModel v14** (`tr_model_xmodel.c`): converted to the MD3 path. LOD 0 only, one bone per vertex, no tangents, lit per vertex (below).
- **XAnim v14** (`tr_model_xanim.c`): CPU skinning, legs and torso blend, hand and gun pose. Root motion and note tracks are discarded. Pose data appears to be shared by all instances of a model.

## Model lighting
Stock has no light grid. It lights every xmodel with OpenGL fixed-function lighting, per vertex, and multiplies the texture by the result, with no x2 and no minimum light on the view weapon or players. The colour is `ambient + sum(ambient_i + diffuse_i * max(0, N.L_i))` over at most eight lights, clamped to 1. `renderercommon/tr_modellight.c` computes it (unit test `modellight`), `renderergl2/tr_model_light.c` writes it into the vertex colours on the CPU. `r_modelLighting 0` draws models fullbright, as do maps that are not v59 or have no lights. The view weapon is drawn by the client in a pass without the world, so it asks for the map's lights with `RF_MAP_LIGHT`; menu models stay unlit. Static props are lit while the map loads, before `tr.world` is set.

This was read from the stock executable and cgame and checked against the data of `mp_foy` and `mp_carentan`. "Stock" below means that, not a measurement on screen.

**BSP lumps** (as in [maps-and-collision.md](maps-and-collision.md), length then offset):

| Lump | Content |
| --- | --- |
| 21 leafs | int[9]: cluster at 0 (negative: solid), first light index at byte 28, count at 32 |
| 19 light indices | int16 per entry. -1 as a leaf's first entry: the leaf sees sky. At most 15 lights a leaf |
| 30 lights | 72 bytes: int type; float colour[3], position[3], direction[3], a, b, c; int e; 16 zero bytes |
| 32 visibility cache | 8192 buckets of 32 slots of 12 bytes |

**Light types:** 1 sun (direction points to the sun, stored colour unused); 2 point, attenuation 1/d²; 3 point, 1/(a d); 4 point, 1/(b + a d²); 5 spot, 1/d², cone cosine a, exponent b; 7 spot, 1/(b + a d²), cone cosine c, exponent e. A spot shines along minus its direction. A point or spot light adds ambient 0.1 and diffuse 0.8 of its colour; there is no radius limit.

**Worldspawn:** `ambient` (above 2 it is in bytes, times 4/255), `_color`, `sunlight` (default 1), `diffuseFraction` (0.5), `suncolor`, `sundiffusecolor` (default `suncolor`); colours are divided by their largest part. Ambient is `_color * ambient`. With `F = sunlight - ambient`, the sun is `suncolor * (1 - diffuseFraction) * F` and the sky is `sundiffusecolor * diffuseFraction * F`. The sun's direction is the type 1 light's. Stock halves all of this when overbright is on (fullscreen), which looks the same apart from clipping; iocod always uses the windowed values. iocod's renderer applies an overbright factor even in a window, so the vertex colours are written times `tr.identityLight`; without that every model is twice as bright as stock.

Compared with stock on `mp_foy` with that scaling: view gun, hands and a tank were within about 3 levels of 255 at four spots.

**Sky fill:** scaled by how much sky is visible, never below 0.25 in a leaf that sees sky. Normally a light from above (ambient 0.75, diffuse 0.25) and one from below (diffuse -0.25), so a normal gets `sky * (0.75 + 0.25 N.z)`. In a leaf with more than eight lights it is one light from above, 0.5 and 0.5.

**Choosing eight:** by luminance times attenuation at the sample point times visibility, dropping those under 0.02. The downward sky light always has a slot.

**Visibility:** taken from the eight corners around the sample point on a 32 x 32 x 64 grid with its origin at -131072, blended trilinearly. Corners in walls, or cut off from the sample point, are left out; their weight goes to the sun or is spread over the rest. Slot: uint32 key, byte state (0 empty, 1 valid, 2 cut off), byte sky[5] (one per `r_diffuseSunSteps`; the default 3 reads `sky[2]`), uint16 mask (bit i: the leaf's i-th light is visible; bit 15: some sky). Key: `(((iy << 10) | (ix & 0x3ff)) << 12) | (cluster & 0xfff)`, cluster of the sample point. Bucket: `(revbytes(iz) + iy * 0xC41 - ix * 0xC3D) & 0x1fff`, where `revbytes` reverses the bits of each byte. A corner the map does not hold is traced when first needed (mask `0x2001`) and stored.

**Where a model is sampled** (one sample, not smoothed over time): view hands and gun together at the eye; players and corpses 32 units up standing, 20 crouched, 12 prone; other entities at their origin; map props at the centre of their bounds.

**Full-bright materials:** a skin named `<type>@<name>` takes its stages in stock from `shadertypes/model/<type>.stype`. `glass_light` and `cloth_light` (the shades and glass of lit lamps) and `flashlight` are `rgbGen identityLighting`; iocod reads that much from the file and draws them unlit (`R_SkinStages`, unit test `implicit_shader`). Wall and table lamps on `mp_foy` then match stock (median pixel of the wall lamp 1.00 times stock). The rest of the template is still not read (see [asset-coverage.md](asset-coverage.md)).

**Gaps:** Lean does not move the view weapon's sample point. The CPU cost has not been measured.

## Dynamic lights

Effects' `Light` primitives (muzzle flashes, explosions and the rest) light the world and models as retail does. How retail works was read from its renderer; `code/renderercommon/tr_dlight.c` and `tests/test_dlight.c` hold the rules.

- **The blob** (`$dlight`, 64 x 64): with `R = 0.1124278` (retail's `r_dlightRadius`), `a = 0.1` (`r_dlightShift` squared) and `rr` the squared distance from the centre in units of half the width, the value is `k / (rr + a) - k / (1 + a)` with `k = 255 / (1 / (R*R + a) - 1 / (1 + a))`, truncated and clamped.
- **World surfaces:** the blob is projected in the surface's tangent plane (retail's default `r_dlightQuality 1`), its edge at half the light's radius from the light, and faded by the distance from the plane: full up to half the radius, zero at the radius. The picture is multiplied by one plus that colour.
- **Which surfaces:** shader sort 5 or less (so decals and alpha-tested foliage too) and neither `nodlight` nor sky.
- **Order:** the lights are added after the decals and terrain blend layers are drawn, over the surfaces that write depth. Drawn with the ground itself, a blend layer covered the light. Fog is applied before the light, not after.
- **Models** get a point light instead, per vertex: `colour * N.L * radius^2 / 32 / (0.001 + distance^2)`, up to white. That is the hardware light retail sets up for lit shaders.

**Ray tracing** (`r_rayTracing 1`, see [ray-tracing-spike.md](ray-tracing-spike.md)) takes the place of all of the above: no light pass, no per-vertex light, no stock light on your muzzle flash. It lights from the same list of lights, so effects' lights are given to it at a quarter of their colour, which it was tuned with (`FX_LightColour`), and your shot keeps its own light (`CL_FlashAdd`). The switch is the setting: if ray tracing is set but cannot start, there are no dynamic lights.

**Gaps:** retail's `perlight` stages (marks, lit windows) are not drawn. Explosions have not been compared with retail by screenshot. The cost of the extra pass has not been measured.

## Other
- CoD font `.dat` files (`code/renderercommon/tr_font.c` ~375).
- Rotated 2D pictures; first-person geometry is two-sided.
- Limits: vertexes per batch 4096, poly vertexes 4096.

## Not found
Effects files (`.efx`), UO-specific model or BSP variants (vehicles). Static `misc_model` props have been looked at from a few spots on `mp_foy` and `mp_ponyri`.

## UO needs

- **Seen:** on the unmodified tree `mp_foy` did not draw in the client. It drew terrain, trees and props with temporary hacks, and as a spectator since the load fixes. Pines draw with cut-out branches, darker than stock.
- **Missing:** vehicle models and animation.
- **Unknown:** whether UO's models, materials and effects use anything the loaders ignore.
