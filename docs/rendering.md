# Rendering

`renderergl1` is removed; only `renderergl2` remains. Under `code/renderergl2/` unless noted.

## World
- **BSP v59** (`tr_bsp_cod1.c`): triangle soups, 512x512 lightmaps, vertex colour, submodels. No fog; every leaf marks every surface; opaque front-sided shaders are forced two-sided.
- **Cells** (`tr_world.c` ~750): cells and cull groups are loaded, but surfaces are only frustum-culled. Portals, AABB trees and occluders are not implemented.

## Materials
- `tr_shader.c`: `map clamp`, `constLighting`, sorts `outerBlend` and `distortion`, decal offset. Parsed and ignored: `perlight`, `requires`, `waterMap`, `cubemap`, `texEnvCombine`, vendor blocks, `nofog`.
- `nextbundle` starts a second texture unit. A `$lightmap` there lights the stage (`renderercommon/tr_nextbundle.c`, unit test `nextbundle`); the stage keeps its own blending, which is how the dirt and snow overlays on terrain are written. Any other second unit (water overlays, masks) is ignored.
- Standalone only (~3611): alpha test or blend is guessed from the material name. `foliage_masked` images store the mask inverted (leaves are alpha 0, the empty card about 0.86), so they keep alpha below 0.5; other `_masked` images keep 0.5 and above. `_cullnone` in the name draws both sides. Leaves are not yet compared with stock for frost and brightness (there is no fog yet).
- A blended material without a script (`decals/`, `decal@`, `transparents/` in the name, e.g. the trim decals on `mp_foy`) is lit by the surface's lightmap, like the wall under it; the vertex colour of a lightmapped surface is full white and only its alpha is used (`tr_implicit.c`, unit test `implicit_shader`). How retail picks the stages for such a material has not been read from the executable.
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
- `misc_model` and `misc_gamemodel` without a `targetname` are placed by the renderer from the map's entity string (`R_LoadCod1StaticModels` in `tr_bsp_cod1.c`), v59 maps only. They are world surfaces (`SF_STATICMODEL`) that share their model's vertexes, so they need no entity and no `refEntity_t`. `modelscale` and `modelscale_vec` are applied.
- The server frees the same props (`SP_static_model`), so the two rules must stay the same.
- They are frustum culled one by one. No dynamic lights or decals on them. Frame time with them has not been measured.

## Models and animation
- **XModel v14** (`tr_model_xmodel.c`): converted to the MD3 path. LOD 0 only, one bone per vertex, no tangents, fullbright.
- **XAnim v14** (`tr_model_xanim.c`): CPU skinning, legs and torso blend, hand and gun pose. Root motion and note tracks are discarded. Pose data appears to be shared by all instances of a model.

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
