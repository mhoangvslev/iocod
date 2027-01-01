#include "cg_stepsound.h"
#include "../game/bg_public.h"

// bits 20 to 24 of surfaceFlags, in the retail engine's order
static const char *surfaceNames[] = {
	"bark", "brick", "carpet", "cloth", "concrete", "dirt", "flesh", "foliage",
	"glass", "grass", "gravel", "ice", "metal", "mud", "paper", "plaster",
	"rock", "sand", "snow", "water", "wood", "asphault"
};

void CG_StepAlias( char *out, int size, const char *kind, int surfaceFlags ) {
	int type = ( surfaceFlags >> 20 ) & 31;

	Com_sprintf( out, size, "%s_%s", kind,
		type >= 1 && type <= ARRAY_LEN( surfaceNames ) ? surfaceNames[type - 1] : "dirt" );
}

void CG_GroundProbe( const vec3_t origin, vec3_t mins, vec3_t maxs, vec3_t end ) {
	VectorSet( mins, -PLAYER_WIDTH, -PLAYER_WIDTH, MINS_Z );
	VectorSet( maxs, PLAYER_WIDTH, PLAYER_WIDTH, 16 );
	VectorCopy( origin, end );
	end[2] -= 32;
}
