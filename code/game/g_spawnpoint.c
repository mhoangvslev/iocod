#include "g_local.h"
#include "g_spawnpoint.h"

/*
Mappers leave spawn points a little above or inside the ground. Terrain only
stops what comes down on it, so a player spawned inside it falls under the map.
Retail UO 1.51 sweeps the player's box up 128 units, then drops it from there.
Returns qfalse if the spot it lands on is still solid.
*/
qboolean G_PlaceSpawnpoint( vec3_t origin, int passEntityNum, int contentMask, int *groundEntityNum ) {
	static const vec3_t mins = { -15, -15, 0 };
	static const vec3_t maxs = { 15, 15, 72 };
	vec3_t	end;
	trace_t	tr;

	VectorCopy( origin, end );
	end[2] += 128;
	trap_Trace( &tr, origin, mins, maxs, end, passEntityNum, contentMask );

	VectorCopy( tr.endpos, origin );
	VectorCopy( origin, end );
	end[2] -= 262144;
	trap_Trace( &tr, origin, mins, maxs, end, passEntityNum, contentMask );

	VectorCopy( tr.endpos, origin );
	*groundEntityNum = tr.entityNum;

	trap_Trace( &tr, origin, mins, maxs, origin, passEntityNum, contentMask );
	return !tr.startsolid;
}
