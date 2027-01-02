// See tr_smokegrid.h
#include <math.h>
#include "tr_smokegrid.h"

// A puff is solid out to this part of its radius and thins to nothing at the edge
#define SMOKE_CORE		0.6f
// so that a line through its middle crosses this many radiuses of it
#define SMOKE_CHORD		( 1.0f + SMOKE_CORE )
#define SMOKE_MAX_ALPHA	0.98f		// an opaque puff would have no end of extinction

static float	extinction[SMOKE_GRID_VOXELS];
static vec3_t	colour[SMOKE_GRID_VOXELS];

static const int	gridSize[3] = { SMOKE_GRID_XY, SMOKE_GRID_XY, SMOKE_GRID_Z };

static qboolean SmokeGrid_Shows( const smokeBlob_t *blob ) {
	return blob->radius > 0 && blob->alpha > 0;
}

static void SmokeGrid_AddBlob( const smokeGrid_t *grid, const vec3_t cell, const smokeBlob_t *blob ) {
	float	peak, distance, density, d[3];
	int		first[3], last[3], i, x, y, z, voxel;

	peak = -log( 1 - MIN( blob->alpha, SMOKE_MAX_ALPHA ) ) / ( SMOKE_CHORD * blob->radius );
	for ( i = 0; i < 3; i++ ) {
		first[i] = MAX( 0, (int)floor( ( blob->origin[i] - blob->radius - grid->mins[i] ) / cell[i] ) );
		last[i] = MIN( gridSize[i] - 1, (int)ceil( ( blob->origin[i] + blob->radius - grid->mins[i] ) / cell[i] ) );
	}
	for ( z = first[2]; z <= last[2]; z++ ) {
		d[2] = grid->mins[2] + ( z + 0.5f ) * cell[2] - blob->origin[2];
		for ( y = first[1]; y <= last[1]; y++ ) {
			d[1] = grid->mins[1] + ( y + 0.5f ) * cell[1] - blob->origin[1];
			for ( x = first[0]; x <= last[0]; x++ ) {
				d[0] = grid->mins[0] + ( x + 0.5f ) * cell[0] - blob->origin[0];
				distance = VectorLength( d ) / blob->radius;
				if ( distance >= 1 ) {
					continue;
				}
				density = peak * MIN( 1.0f, ( 1 - distance ) / ( 1 - SMOKE_CORE ) );
				voxel = x + SMOKE_GRID_XY * ( y + SMOKE_GRID_XY * z );
				extinction[voxel] += density;
				VectorMA( colour[voxel], density, blob->rgb, colour[voxel] );
			}
		}
	}
}

qboolean SmokeGrid_Build( smokeGrid_t *grid, const smokeBlob_t *blobs, int count ) {
	vec3_t	cell, average;
	float	total;
	int		i, j, shown = 0;

	ClearBounds( grid->mins, grid->maxs );
	for ( i = 0; i < count; i++ ) {
		vec3_t	corner;

		if ( !SmokeGrid_Shows( &blobs[i] ) ) {
			continue;
		}
		shown++;
		for ( j = 0; j < 3; j++ ) {
			corner[j] = blobs[i].origin[j] - blobs[i].radius;
		}
		AddPointToBounds( corner, grid->mins, grid->maxs );
		for ( j = 0; j < 3; j++ ) {
			corner[j] = blobs[i].origin[j] + blobs[i].radius;
		}
		AddPointToBounds( corner, grid->mins, grid->maxs );
	}
	if ( !shown ) {
		return qfalse;
	}
	// an empty voxel all round, so that the cloud has no flat sides
	for ( j = 0; j < 3; j++ ) {
		cell[j] = ( grid->maxs[j] - grid->mins[j] ) / ( gridSize[j] - 2 );
		grid->mins[j] -= cell[j];
		grid->maxs[j] += cell[j];
	}

	memset( extinction, 0, sizeof( extinction ) );
	memset( colour, 0, sizeof( colour ) );
	for ( i = 0; i < count; i++ ) {
		if ( SmokeGrid_Shows( &blobs[i] ) ) {
			SmokeGrid_AddBlob( grid, cell, &blobs[i] );
		}
	}

	grid->maxExtinction = 0;
	total = 0;
	VectorClear( average );
	for ( i = 0; i < SMOKE_GRID_VOXELS; i++ ) {
		grid->maxExtinction = MAX( grid->maxExtinction, extinction[i] );
		total += extinction[i];
		VectorAdd( average, colour[i], average );
	}
	if ( total <= 0 ) {
		return qfalse;
	}
	VectorScale( average, 1 / total, average );

	for ( i = 0; i < SMOKE_GRID_VOXELS; i++ ) {
		for ( j = 0; j < 3; j++ ) {
			// empty voxels take the average, or blending with them would darken the edges
			float value = extinction[i] > 0 ? colour[i][j] / extinction[i] : average[j];

			grid->voxels[i][j] = (byte)( 255 * Com_Clamp( 0, 1, value ) + 0.5f );
		}
		grid->voxels[i][3] = (byte)( 255 * extinction[i] / grid->maxExtinction + 0.5f );
	}
	return qtrue;
}

// extinction at a point, blended between voxel middles as the card does it
static float SmokeGrid_Sample( const smokeGrid_t *grid, const vec3_t point ) {
	float	at, f[3], weight, sum = 0;
	int		base[3], index[3], i, corner;

	for ( i = 0; i < 3; i++ ) {
		at = ( point[i] - grid->mins[i] ) / ( grid->maxs[i] - grid->mins[i] ) * gridSize[i] - 0.5f;
		base[i] = (int)floor( at );
		f[i] = at - base[i];
	}
	for ( corner = 0; corner < 8; corner++ ) {
		weight = 1;
		for ( i = 0; i < 3; i++ ) {
			index[i] = base[i] + ( ( corner >> i ) & 1 );
			weight *= ( ( corner >> i ) & 1 ) ? f[i] : 1 - f[i];
			index[i] = MAX( 0, MIN( gridSize[i] - 1, index[i] ) );
		}
		sum += weight * grid->voxels[index[0] + SMOKE_GRID_XY * ( index[1] + SMOKE_GRID_XY * index[2] )][3];
	}
	return sum / 255 * grid->maxExtinction;
}

float SmokeGrid_Opacity( const smokeGrid_t *grid, const vec3_t from, const vec3_t to ) {
	vec3_t	direction, point;
	float	length, enter, leave, t0, t1, step, depth = 0;
	int		i, steps;

	VectorSubtract( to, from, direction );
	length = VectorNormalize( direction );
	enter = 0;
	leave = length;
	// the part of the line inside the grid
	for ( i = 0; i < 3; i++ ) {
		if ( direction[i] == 0 ) {
			if ( from[i] < grid->mins[i] || from[i] > grid->maxs[i] ) {
				return 0;
			}
			continue;
		}
		t0 = ( grid->mins[i] - from[i] ) / direction[i];
		t1 = ( grid->maxs[i] - from[i] ) / direction[i];
		enter = MAX( enter, MIN( t0, t1 ) );
		leave = MIN( leave, MAX( t0, t1 ) );
	}
	if ( leave <= enter ) {
		return 0;
	}
	steps = 4 * SMOKE_GRID_XY;
	step = ( leave - enter ) / steps;
	for ( i = 0; i < steps; i++ ) {
		VectorMA( from, enter + ( i + 0.5f ) * step, direction, point );
		depth += SmokeGrid_Sample( grid, point ) * step;
	}
	return 1 - exp( -depth );
}

// where the lump of a lattice cell has its heart, 0 to 1 in each direction
static float SmokeNoise_Heart( int x, int y, int z, int axis ) {
	unsigned	h = x * 73856093u ^ y * 19349663u ^ z * 83492791u ^ ( axis + 1 ) * 2654435761u;

	h = ( h ^ ( h >> 13 ) ) * 1274126177u;
	return ( ( h >> 8 ) & 1023 ) / 1023.0f;
}

// how near a point is to the heart of a lump, with so many lumps along the texture
static float SmokeNoise_Lumps( const vec3_t point, int lumps ) {
	float	nearest = 4, d, sum;
	int		cell[3], at[3], i, j;

	for ( i = 0; i < 3; i++ ) {
		cell[i] = (int)( point[i] * lumps );
	}
	for ( j = 0; j < 27; j++ ) {
		at[0] = cell[0] + j % 3 - 1;
		at[1] = cell[1] + j / 3 % 3 - 1;
		at[2] = cell[2] + j / 9 - 1;
		sum = 0;
		for ( i = 0; i < 3; i++ ) {
			d = at[i] + SmokeNoise_Heart( ( at[0] + lumps ) % lumps, ( at[1] + lumps ) % lumps,
				( at[2] + lumps ) % lumps, i ) - point[i] * lumps;
			sum += d * d;
		}
		nearest = MIN( nearest, sum );
	}
	return Com_Clamp( 0, 1, 1 - sqrt( nearest ) );
}

void SmokeNoise_Build( byte (*noise)[4] ) {
	vec3_t	point;
	int		i;

	for ( i = 0; i < SMOKE_NOISE_SIZE * SMOKE_NOISE_SIZE * SMOKE_NOISE_SIZE; i++ ) {
		VectorSet( point, ( i % SMOKE_NOISE_SIZE + 0.5f ) / SMOKE_NOISE_SIZE,
			( i / SMOKE_NOISE_SIZE % SMOKE_NOISE_SIZE + 0.5f ) / SMOKE_NOISE_SIZE,
			( i / ( SMOKE_NOISE_SIZE * SMOKE_NOISE_SIZE ) + 0.5f ) / SMOKE_NOISE_SIZE );
		noise[i][0] = (byte)( 255 * SmokeNoise_Lumps( point, 4 ) );
		noise[i][1] = (byte)( 255 * SmokeNoise_Lumps( point, 8 ) );
		noise[i][2] = noise[i][3] = 0;
	}
}
