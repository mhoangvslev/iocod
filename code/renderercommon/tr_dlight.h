// The blob a dynamic light is drawn with; see docs/rendering.md.
#ifndef TR_DLIGHT_H
#define TR_DLIGHT_H

#include "../qcommon/q_shared.h"

#define DLIGHT_IMAGE_SIZE	64

// RGBA, DLIGHT_IMAGE_SIZE square; its radius is half the side
void R_DlightBlob( byte *rgba );

// the stock game's rule, by the shader's sort and surface flags. One that writes
// no depth lies on another, which is lit for both once the two are drawn
qboolean R_SurfaceTakesLights( float sort, int surfaceFlags, qboolean writesDepth );

// adds what the light at origin gives a model's vertex, up to white
void R_DlightVertex( vec3_t rgb, const vec3_t point, const vec3_t normal,
	const vec3_t origin, const vec3_t color, float radius );

#endif
