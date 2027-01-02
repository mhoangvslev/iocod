// The stock game's blob, read from its executable: an inverse square of the
// distance, shifted so that it is full close in and ends at nothing on the radius.
#include "tr_dlight.h"
#include "../qcommon/surfaceflags.h"

#define CORE	0.1124278f		// stock r_dlightRadius: full out to here
#define SHIFT	0.3162278f		// stock r_dlightShift: flattens the middle

void R_DlightBlob( byte *rgba ) {
	const float	half = ( DLIGHT_IMAGE_SIZE - 1 ) * 0.5f;
	const float	a = SHIFT * SHIFT;
	const float	atEdge = 1.0f / ( 1.0f + a );
	const float	scale = 255.0f / ( 1.0f / ( CORE * CORE + a ) - atEdge );
	int			x, y, value;

	for ( y = 0; y < DLIGHT_IMAGE_SIZE; y++ ) {
		for ( x = 0; x < DLIGHT_IMAGE_SIZE; x++ ) {
			float rr = ( ( half - x ) * ( half - x ) + ( half - y ) * ( half - y ) )
				/ ( half * half );

			value = (int)( scale / ( rr + a ) - scale * atEdge );
			value = value < 0 ? 0 : value > 255 ? 255 : value;
			*rgba++ = value;
			*rgba++ = value;
			*rgba++ = value;
			*rgba++ = 255;
		}
	}
}

qboolean R_SurfaceTakesLights( float sort, int surfaceFlags, qboolean writesDepth ) {
	// up to see-through, so that decals and foliage are lit like walls
	return writesDepth && sort <= 5 && !( surfaceFlags & ( SURF_NODLIGHT | SURF_SKY ) );
}

void R_DlightVertex( vec3_t rgb, const vec3_t point, const vec3_t normal,
	const vec3_t origin, const vec3_t color, float radius ) {
	vec3_t	to;
	float	distance, facing, amount;
	int		i;

	// the stock game hands it to OpenGL as a light with diffuse colour * r^2/32
	// and attenuation 0.001 + d^2
	VectorSubtract( origin, point, to );
	distance = VectorNormalize( to );
	facing = DotProduct( to, normal );
	if ( facing <= 0 ) {
		return;
	}
	amount = facing * radius * radius / 32.0f / ( 0.001f + distance * distance );
	for ( i = 0; i < 3; i++ ) {
		rgb[i] += color[i] * amount;
		if ( rgb[i] > 1 ) {
			rgb[i] = 1;
		}
	}
}
