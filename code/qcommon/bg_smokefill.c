// See bg_smokefill.h
#include <math.h>
#include "bg_smokefill.h"

// height counts for more than the same distance along the ground: the cloud lies low
#define SMOKEFILL_SQUASH	1.8f
#define SMOKEFILL_START		3		// layers of the grid below the grenade's
#define SMOKEFILL_LIFT		12.0f	// its cube's middle, above where it lies

static const int	gridSize[3] = { SMOKEFILL_XY, SMOKEFILL_XY, SMOKEFILL_Z };

void BG_SmokeFillCentre( const smokeFill_t *fill, int cell, vec3_t centre ) {
	centre[0] = fill->mins[0] + ( cell % SMOKEFILL_XY + 0.5f ) * SMOKEFILL_CELL;
	centre[1] = fill->mins[1] + ( cell / SMOKEFILL_XY % SMOKEFILL_XY + 0.5f ) * SMOKEFILL_CELL;
	centre[2] = fill->mins[2] + ( cell / ( SMOKEFILL_XY * SMOKEFILL_XY ) + 0.5f ) * SMOKEFILL_CELL;
}

// the corner of the grid of a cloud at origin
static void BG_SmokeFillMins( const vec3_t origin, vec3_t mins ) {
	mins[0] = origin[0] - ( SMOKEFILL_XY / 2 + 0.5f ) * SMOKEFILL_CELL;
	mins[1] = origin[1] - ( SMOKEFILL_XY / 2 + 0.5f ) * SMOKEFILL_CELL;
	mins[2] = origin[2] - ( SMOKEFILL_START + 0.5f ) * SMOKEFILL_CELL + SMOKEFILL_LIFT;
}

void BG_SmokeFill( smokeFill_t *fill, const vec3_t origin, int budget, smokeOpen_t open ) {
	static byte		taken[SMOKEFILL_VOXELS], waiting[SMOKEFILL_VOXELS];
	static int		frontier[SMOKEFILL_VOXELS];
	static float	key[SMOKEFILL_VOXELS];
	const int		start[3] = { SMOKEFILL_XY / 2, SMOKEFILL_XY / 2, SMOKEFILL_START };
	int				numFrontier, i, best, cell, next, axis, side, at[3];
	vec3_t			centre, neighbour;
	float			d[3];

	memset( taken, 0, sizeof( taken ) );
	memset( waiting, 0, sizeof( waiting ) );
	fill->count = 0;
	budget = MIN( budget, SMOKEFILL_BUDGET );
	memset( fill->shot, 0, sizeof( fill->shot ) );
	BG_SmokeFillMins( origin, fill->mins );

	cell = start[0] + SMOKEFILL_XY * ( start[1] + SMOKEFILL_XY * start[2] );
	frontier[0] = cell;
	key[cell] = 0;
	waiting[cell] = 1;
	numFrontier = 1;

	while ( numFrontier && fill->count < budget ) {
		best = 0;
		for ( i = 1; i < numFrontier; i++ ) {
			if ( key[frontier[i]] < key[frontier[best]]
				|| ( key[frontier[i]] == key[frontier[best]] && frontier[i] < frontier[best] ) ) {
				best = i;
			}
		}
		cell = frontier[best];
		frontier[best] = frontier[--numFrontier];
		taken[cell] = 1;
		fill->cells[fill->count++] = cell;

		BG_SmokeFillCentre( fill, cell, centre );
		for ( axis = 0; axis < 3; axis++ ) {
			for ( side = -1; side <= 1; side += 2 ) {
				at[0] = cell % SMOKEFILL_XY;
				at[1] = cell / SMOKEFILL_XY % SMOKEFILL_XY;
				at[2] = cell / ( SMOKEFILL_XY * SMOKEFILL_XY );
				at[axis] += side;
				// the outermost layer stays empty, so that the cloud has an edge to draw
				if ( at[axis] < 1 || at[axis] > gridSize[axis] - 2 ) {
					continue;
				}
				next = at[0] + SMOKEFILL_XY * ( at[1] + SMOKEFILL_XY * at[2] );
				if ( taken[next] || waiting[next] ) {
					continue;
				}
				BG_SmokeFillCentre( fill, next, neighbour );
				if ( !open( centre, neighbour ) ) {
					continue;		// there may be another way round
				}
				for ( i = 0; i < 3; i++ ) {
					d[i] = at[i] - start[i];
				}
				d[2] *= SMOKEFILL_SQUASH;
				key[next] = DotProduct( d, d );
				waiting[next] = 1;
				frontier[numFrontier++] = next;
			}
		}
	}
}

qboolean BG_SmokeFillDensity( const smokeFill_t *fill, int elapsed, byte *density ) {
	float	spread, reached, left, amount;
	int		i;

	memset( density, 0, SMOKEFILL_VOXELS );
	if ( elapsed <= 0 || elapsed >= SMOKEFILL_LIFE || !fill->count ) {
		return qfalse;
	}
	// quick at first, then slower
	spread = MIN( 1.0f, (float)elapsed / SMOKEFILL_SPREAD );
	spread = 1 - ( 1 - spread ) * ( 1 - spread );
	reached = spread * fill->count;
	left = Com_Clamp( 0, 1, (float)( SMOKEFILL_LIFE - elapsed ) / ( SMOKEFILL_LIFE - SMOKEFILL_THINNING ) );

	for ( i = 0; i < fill->count && i < reached + 1; i++ ) {
		// the front fades in over a few dozen cubes
		amount = spread >= 1 ? 1 : Com_Clamp( 0, 1, ( reached - i ) / 40.0f + 0.25f );
		// thinner towards the outside, which is where the billows are cut
		amount *= MIN( 1.0f, 0.55f + 0.45f * ( fill->count - i ) / ( 0.3f * fill->count ) );
		if ( fill->shot[fill->cells[i]] ) {
			amount *= Com_Clamp( 0, 1, (float)( elapsed - ( fill->shot[fill->cells[i]] - 1 )
				- SMOKEFILL_HOLE_OPEN ) / SMOKEFILL_HOLE_CLOSE );
		}
		density[fill->cells[i]] = (byte)( 255 * amount * left );
	}
	return qtrue;
}

int BG_SmokeFillShoot( smokeFill_t *fill, const vec3_t from, const vec3_t to, int elapsed ) {
	vec3_t	way, centre, offset;
	float	length, along;
	int		i, hit = 0;

	VectorSubtract( to, from, way );
	length = VectorNormalize( way );
	for ( i = 0; i < fill->count; i++ ) {
		BG_SmokeFillCentre( fill, fill->cells[i], centre );
		VectorSubtract( centre, from, offset );
		along = Com_Clamp( 0, length, DotProduct( offset, way ) );
		VectorMA( offset, -along, way, offset );
		if ( DotProduct( offset, offset ) <= SMOKEFILL_HOLE * SMOKEFILL_HOLE ) {
			fill->shot[fill->cells[i]] = MAX( 0, elapsed ) + 1;
			hit++;
		}
	}
	return hit;
}

qboolean BG_SmokeShotNear( const vec3_t origin, const vec3_t from, const vec3_t to ) {
	vec3_t	mins;
	float	enter = 0, leave = 1, size, step, a, b;
	int		i;

	BG_SmokeFillMins( origin, mins );
	for ( i = 0; i < 3; i++ ) {
		size = ( i < 2 ? SMOKEFILL_XY : SMOKEFILL_Z ) * SMOKEFILL_CELL;
		step = to[i] - from[i];
		if ( fabs( step ) < 0.001f ) {
			if ( from[i] < mins[i] || from[i] > mins[i] + size ) {
				return qfalse;
			}
			continue;
		}
		a = ( mins[i] - from[i] ) / step;
		b = ( mins[i] + size - from[i] ) / step;
		enter = MAX( enter, MIN( a, b ) );
		leave = MIN( leave, MAX( a, b ) );
	}
	return enter <= leave;
}
