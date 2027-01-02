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

qboolean CG_BlastAlias( char *out, int size, int weapon, int ownSound ) {
	if ( ownSound || ( weapon != WP_GRENADE_LAUNCHER && weapon != WP_ROCKET_LAUNCHER ) ) {
		return qfalse;
	}
	// the events do not say what surface was hit
	Com_sprintf( out, size, "%s_explode_default",
		weapon == WP_GRENADE_LAUNCHER ? "grenade" : "rocket" );
	return qtrue;
}

qboolean CG_MoveSounds( cgMoveSound_t *out, int event, qboolean sprinting, int eventParm ) {
	memset( out, 0, sizeof( *out ) );
	switch ( event ) {
	case EV_FOOTSTEP:
	case EV_FOOTSTEP_METAL:
		out->surface = sprinting ? "step_sprint" : "step_run";
		out->gear = sprinting ? "gear_rattle_sprint" : "gear_rattle_run";
		break;
	case EV_JUMP:
		out->surface = "step_sprint";
		out->gear = "gear_rattle_sprint";
		break;
	case EV_FALL_SHORT:
	case EV_FALL_MEDIUM:
	case EV_FALL_FAR:
		out->surface = "land";
		out->extra = eventParm > 0 ? "land_damage" : NULL;
		break;
	case EV_WATER_TOUCH:
		out->extra = "player_water_in";
		break;
	case EV_WATER_LEAVE:
		out->extra = "player_water_out";
		break;
	case EV_WATER_UNDER:
	case EV_WATER_CLEAR:
		break;
	default:
		return qfalse;
	}
	return qtrue;
}
