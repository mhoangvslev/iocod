// A cloud of smoke as a 3D grid, filled from the round puffs an effect is made of.
// No drawing here, so that tests can use it: renderergl2/tr_smoke.c draws the grid.
#ifndef TR_SMOKEGRID_H
#define TR_SMOKEGRID_H

#include "../qcommon/q_shared.h"
#include "tr_types.h"

#define SMOKE_GRID_XY		32
#define SMOKE_GRID_Z		24
#define SMOKE_GRID_VOXELS	( SMOKE_GRID_XY * SMOKE_GRID_XY * SMOKE_GRID_Z )

typedef struct {
	vec3_t	mins, maxs;
	float	maxExtinction;					// per unit of length, what 255 stands for
	byte	voxels[SMOKE_GRID_VOXELS][4];	// colour, and extinction; x runs fastest
} smokeGrid_t;

// False if no blob has anything to show
qboolean SmokeGrid_Build( smokeGrid_t *grid, const smokeBlob_t *blobs, int count );

// How much of what is behind is hidden along the straight line, 0 to 1
float SmokeGrid_Opacity( const smokeGrid_t *grid, const vec3_t from, const vec3_t to );

#define SMOKE_NOISE_SIZE	64

// Billows that tile: round lumps 16 texels across in [0], 8 in [1], 255 at a lump's heart
void SmokeNoise_Build( byte (*noise)[4] );

#endif
