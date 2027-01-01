/*
===========================================================================
This file is part of iocod, an engine for Call of Duty 1 / United Offensive.
===========================================================================
*/

// Map fog set by scripts. The result goes to the client in CS_SCENEFOG:
// "<mode> <near|density> <far> <r> <g> <b>", mode 1 linear and 2 exponential.

#include "../qcommon/q_shared.h"

// args as the script passes them: near far r g b [seconds] for setCullFog,
// density r g b [seconds] for setExpFog. The transition time is not used yet.
void G_FogString( qboolean exponential, const float *args, int numArgs, char *out, int outSize ) {
	out[0] = '\0';

	if ( exponential ) {
		if ( numArgs >= 4 && args[0] > 0 ) {
			Com_sprintf( out, outSize, "2 %g 0 %g %g %g", args[0], args[1], args[2], args[3] );
		}
	} else if ( numArgs >= 5 && args[1] > args[0] ) {
		Com_sprintf( out, outSize, "1 %g %g %g %g %g", args[0], args[1], args[2], args[3], args[4] );
	}
}
