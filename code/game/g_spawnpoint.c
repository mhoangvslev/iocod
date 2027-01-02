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

/*
Maps put vehicles well above the ground and rely on them falling. Until they are
simulated, drop each from just above its origin to what is under it.
*/
void G_DropVehicle( vec3_t origin, int passEntityNum, int contentMask ) {
	vec3_t	start, end;
	trace_t	tr;

	VectorCopy( origin, start );
	start[2] += 64;		// a sunk one comes up
	VectorCopy( origin, end );
	end[2] -= 262144;
	trap_Trace( &tr, start, NULL, NULL, end, passEntityNum, contentMask );

	if ( !tr.startsolid && tr.fraction < 1.0f ) {
		VectorCopy( tr.endpos, origin );
	}
}

void G_DropPlacedWeapon( vec3_t origin, int spawnflags, int passEntityNum, int contentMask ) {
	// as small as the one a thrown weapon falls as
	static const vec3_t	mins = { -4, -4, 0 }, maxs = { 4, 4, 4 };
	vec3_t				end;
	trace_t				tr;

	if ( spawnflags & 1 ) {
		return;		// suspended
	}
	VectorCopy( origin, end );
	end[2] -= 4096;
	trap_Trace( &tr, origin, mins, maxs, end, passEntityNum, contentMask );

	if ( !tr.startsolid && tr.fraction < 1.0f ) {
		VectorCopy( tr.endpos, origin );
	}
}
