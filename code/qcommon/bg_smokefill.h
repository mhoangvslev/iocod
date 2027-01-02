// Smoke that fills the space: which cubes of a grid round a smoke grenade the cloud takes
// up. It spreads from cube to neighbouring cube, never through anything solid, until it has
// its volume, so walls shape it and it flows through openings. Anything that has the same
// map and the grenade's position gets the same cloud. No drawing here.
#ifndef BG_SMOKEFILL_H
#define BG_SMOKEFILL_H

#include "q_shared.h"

#define SMOKEFILL_XY		32
#define SMOKEFILL_Z			16
#define SMOKEFILL_VOXELS	( SMOKEFILL_XY * SMOKEFILL_XY * SMOKEFILL_Z )
#define SMOKEFILL_CELL		24.0f	// side of a cube
#define SMOKEFILL_BUDGET	900		// cubes: a dome of about 220 radius in the open

#define SMOKEFILL_SPREAD	3500	// ms until it has its volume
#define SMOKEFILL_THINNING	26000	// ms when it starts to go
#define SMOKEFILL_LIFE		34000	// ms when it is gone

typedef struct {
	vec3_t	mins;							// corner of the grid
	int		count;
	int		cells[SMOKEFILL_BUDGET];		// x + XY * (y + XY * z), nearest first
} smokeFill_t;

// true if there is nothing solid on the straight line
typedef qboolean (*smokeOpen_t)( const vec3_t from, const vec3_t to );

// origin is where the grenade lies
void BG_SmokeFill( smokeFill_t *fill, const vec3_t origin, int budget, smokeOpen_t open );

void BG_SmokeFillCentre( const smokeFill_t *fill, int cell, vec3_t centre );

// The cloud as it is so many ms after the grenade went off, 0 to 255 for each cube of the
// grid. False when there is none.
qboolean BG_SmokeFillDensity( const smokeFill_t *fill, int elapsed, byte *density );

#endif
