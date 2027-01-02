#include "q_shared.h"
#include "../game/bg_public.h"
#include "bg_turret.h"
#include "bg_vehicle_seat.h"

// STAT_TURRET holds the gun's entity number and, above it, the stance
#define STANCE_SHIFT	GENTITYNUM_BITS
// or, on foot, the gun that could be got on: the stats are full
#define HINT_BIT		( 1 << 14 )
// in a vehicle's seat, whose number then stands where the stance does; with a
// hint, the third bit of the vehicle's kind
#define SEAT_BIT		( 1 << 15 )

void BG_TurretMount( playerState_t *ps, int entityNum, turretStance_t stance,
		float baseYaw, const turretArcs_t *arcs ) {
	ps->stats[STAT_TURRET] = entityNum | ( stance << STANCE_SHIFT );
	ps->stats[STAT_TURRET_YAW] = ANGLE2SHORT( baseYaw );
	// whole degrees, which is all that maps and weapon files give
	ps->stats[STAT_TURRET_ARC_YAW] = (int)arcs->left | ( (int)arcs->right << 8 );
	ps->stats[STAT_TURRET_ARC_PITCH] = (int)arcs->top | ( (int)arcs->bottom << 8 );
}

void BG_TurretDismount( playerState_t *ps ) {
	ps->stats[STAT_TURRET] = 0;
}

void BG_TurretHint( playerState_t *ps, int entityNum, int kind ) {
	if ( !BG_TurretEntity( ps ) ) {
		ps->stats[STAT_TURRET] = entityNum ? entityNum | HINT_BIT
			| ( ( kind & 3 ) << STANCE_SHIFT ) | ( kind & 4 ? SEAT_BIT : 0 ) : 0;
	}
}

int BG_TurretHinted( const playerState_t *ps ) {
	return ps->stats[STAT_TURRET] & HINT_BIT ?
		ps->stats[STAT_TURRET] & ( MAX_GENTITIES - 1 ) : 0;
}

int BG_TurretHintKind( const playerState_t *ps ) {
	int	stat = ps->stats[STAT_TURRET];

	return stat & HINT_BIT ?
		( ( stat >> STANCE_SHIFT ) & 3 ) | ( stat & SEAT_BIT ? 4 : 0 ) : 0;
}

void BG_TurretSetSeat( playerState_t *ps, int seat ) {
	ps->stats[STAT_TURRET] = ( ps->stats[STAT_TURRET] & ( MAX_GENTITIES - 1 ) )
		| ( seat ? SEAT_BIT | ( ( seat & 3 ) << STANCE_SHIFT ) : 0 );
}

int BG_TurretSeat( const playerState_t *ps ) {
	int	stat = ps->stats[STAT_TURRET];

	return ( stat & ( SEAT_BIT | HINT_BIT ) ) == SEAT_BIT ? ( stat >> STANCE_SHIFT ) & 3 : 0;
}

qboolean BG_TurretHandsFree( const playerState_t *ps ) {
	return !BG_TurretEntity( ps ) || BG_TurretSeat( ps ) == SEAT_PASSENGER;
}

int BG_TurretEntity( const playerState_t *ps ) {
	if ( ps->stats[STAT_TURRET] & HINT_BIT ) {
		return 0;
	}
	return ps->stats[STAT_TURRET] & ( MAX_GENTITIES - 1 );
}

turretStance_t BG_TurretStance( const playerState_t *ps ) {
	// the seated are as the standing are
	return ps->stats[STAT_TURRET] & SEAT_BIT ? TURRET_STAND :
		(turretStance_t)( ( ps->stats[STAT_TURRET] >> STANCE_SHIFT ) & 3 );
}

void BG_TurretViewLimits( const playerState_t *ps, float *yawCentre, float *yawCap,
		float *pitchCentre, float *pitchCap ) {
	float	left = ps->stats[STAT_TURRET_ARC_YAW] & 255;
	float	right = ( ps->stats[STAT_TURRET_ARC_YAW] >> 8 ) & 255;
	float	top = ps->stats[STAT_TURRET_ARC_PITCH] & 255;
	float	bottom = ( ps->stats[STAT_TURRET_ARC_PITCH] >> 8 ) & 255;

	*yawCentre = SHORT2ANGLE( ps->stats[STAT_TURRET_YAW] ) + ( left - right ) * 0.5f;
	*yawCap = ( left + right ) * 0.5f;
	*pitchCentre = ( bottom - top ) * 0.5f;
	*pitchCap = ( top + bottom ) * 0.5f;
}

void BG_TurretAim( const vec3_t view, float baseYaw, const turretArcs_t *arcs, vec3_t out ) {
	out[PITCH] = Com_Clamp( -arcs->top, arcs->bottom, AngleNormalize180( view[PITCH] ) );
	out[YAW] = Com_Clamp( -arcs->right, arcs->left, AngleSubtract( view[YAW], baseYaw ) );
	out[ROLL] = 0;
}

qboolean BG_TurretCanUse( const vec3_t eye, const vec3_t forward, const vec3_t feet,
		qboolean onGround, const vec3_t gun, const vec3_t aimPoint, float baseYaw,
		const turretArcs_t *arcs ) {
	vec3_t	dir, angles;
	float	dist, centre;

	if ( !onGround || gun[2] < feet[2] ) {
		return qfalse;
	}
	VectorSubtract( aimPoint, eye, dir );
	dist = VectorNormalize( dir );
	if ( dist > TURRET_USE_RANGE || DotProduct( forward, dir ) < TURRET_USE_DOT ) {
		return qfalse;
	}
	// from behind: the way to the gun is within the arc it turns through
	VectorSubtract( gun, feet, dir );
	dir[2] = 0;
	vectoangles( dir, angles );
	centre = baseYaw + ( arcs->left - arcs->right ) * 0.5f;
	return fabs( AngleSubtract( angles[YAW], centre ) ) <= ( arcs->left + arcs->right ) * 0.5f;
}

// the stock game cools and reheats in steps of its 50 ms frame
#define TURRET_FRAME_MSEC	50

int BG_TurretStep( turretHeat_t *turret, int fireMsec, float fireHeat, float cooldownRate,
		qboolean held, int msec ) {
	int	events = 0;

	if ( turret->cooldown > 0 ) {
		turret->cooldown -= msec;
	}
	if ( held && turret->cooldown <= 0 && !turret->overheated ) {
		turret->cooldown = fireMsec;
		turret->heat += fireHeat;
		events |= TURRET_SHOT;
	}
	turret->heat -= cooldownRate * msec / TURRET_FRAME_MSEC;
	if ( turret->heat <= 0 ) {
		turret->heat = 0;
	}
	// a little under one, for the rounding of many small steps
	if ( !turret->overheated && turret->heat >= 0.999f ) {
		turret->overheated = qtrue;
		events |= TURRET_OVERHEATED;
	} else if ( turret->overheated && turret->heat <= 0.5f ) {
		turret->overheated = qfalse;
	}
	return events;
}

int BG_TurretHealth( int mapHealth ) {
	return mapHealth > 0 ? mapHealth : 100;
}
