#include "cg_stepsound.h"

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
