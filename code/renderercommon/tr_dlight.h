// The blob a dynamic light is drawn with; see docs/rendering.md.
#ifndef TR_DLIGHT_H
#define TR_DLIGHT_H

#include "../qcommon/q_shared.h"

#define DLIGHT_IMAGE_SIZE	64

// RGBA, DLIGHT_IMAGE_SIZE square; its radius is half the side
void R_DlightBlob( byte *rgba );

// the stock game's rule, by the shader's sort and surface flags
qboolean R_SurfaceTakesLights( float sort, int surfaceFlags );

#endif
