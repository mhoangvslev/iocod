// The gun's idle sway and turn lag, as United Offensive does them (docs/weapons-and-damage.md)
#include <math.h>
#include "q_shared.h"
#include "bg_gunsway_cod1.h"

#define IDLE_NO_AMOUNT		80.0f	// a weapon with no sights and no amount of its own
#define IDLE_FACTOR_SPEED	0.5f	// a second

static float Blend( float hip, float ads, float adsFrac ) {
	return hip + ( ads - hip ) * adsFrac;
}

static float Approach( float now, float target, float sec, float speed ) {
	float diff = target - now;
	float step = diff * sec * speed;

	return fabs( step ) >= fabs( diff ) ? target : now + step;
}

void BG_GunSwayStep( gunSway_t *sway, const weaponDef_t *def, float adsFrac,
		qboolean crouched, qboolean prone, const vec3_t viewAngles, int msec ) {
	float	sec = msec * 0.001f;
	float	factor = prone ? def->idleProneFactor : crouched ? def->idleCrouchFactor : 1.0f;
	float	max = Blend( def->swayMaxAngle, def->adsSwayMaxAngle, adsFrac );
	float	speed = Blend( def->swayLerpSpeed, def->adsSwayLerpSpeed, adsFrac );
	float	angleScale[2], shiftScale[2], turned[2];
	int	i;

	if ( !sway->started ) {
		sway->started = qtrue;
		sway->idleFactor = 1.0f;
		sway->lastView[PITCH] = viewAngles[PITCH];
		sway->lastView[YAW] = viewAngles[YAW];
	}
	sway->idleFactor += Com_Clamp( -sec * IDLE_FACTOR_SPEED, sec * IDLE_FACTOR_SPEED,
			factor - sway->idleFactor );

	angleScale[PITCH] = Blend( def->swayPitchScale, def->adsSwayPitchScale, adsFrac );
	angleScale[YAW] = Blend( def->swayYawScale, def->adsSwayYawScale, adsFrac );
	shiftScale[0] = Blend( def->swayHorizScale, def->adsSwayHorizScale, adsFrac );
	shiftScale[1] = Blend( def->swayVertScale, def->adsSwayVertScale, adsFrac );

	for ( i = 0; i < 2; i++ ) {
		turned[i] = Com_Clamp( -max, max, AngleSubtract( viewAngles[i], sway->lastView[i] ) );
		sway->lastView[i] = viewAngles[i];
		sway->turn[i] = Approach( sway->turn[i], turned[i] * angleScale[i], sec, speed );
	}
	sway->shift[0] = Approach( sway->shift[0], turned[YAW] * shiftScale[0], sec, speed );
	sway->shift[1] = Approach( sway->shift[1], turned[PITCH] * shiftScale[1], sec, speed );
}

void BG_GunSway( const gunSway_t *sway, const weaponDef_t *def, float adsFrac, int time,
		vec3_t angles, float *right, float *up ) {
	float	amount, k;
	// a scope drawn as a picture does not lag
	qboolean overlay = adsFrac > 0 && def->adsOverlayReticle[0] &&
			Q_stricmp( def->adsOverlayReticle, "none" );

	if ( def->aimDownSight ) {
		amount = Blend( def->hipIdleAmount, def->adsIdleAmount, adsFrac );
	} else {
		amount = def->hipIdleAmount ? def->hipIdleAmount : IDLE_NO_AMOUNT;
	}
	k = amount * sway->idleFactor;

	angles[PITCH] = 0.01f * k * sin( time * 0.001 );
	angles[YAW] = 0.01f * k * sin( time * 0.0007 );
	angles[ROLL] = 0.04f * k * sin( time * 0.0005 );
	*right = *up = 0;
	if ( !overlay ) {
		angles[PITCH] -= sway->turn[PITCH];
		angles[YAW] -= sway->turn[YAW];
		*right = sway->shift[0];
		*up = sway->shift[1];
	}
}

void BG_GunShotAngles( const gunSway_t *sway, const weaponDef_t *def, float adsFrac, int time,
		const vec3_t view, const vec3_t gunKick, vec3_t angles ) {
	vec3_t	off;
	float	right, up;

	VectorCopy( view, angles );
	if ( adsFrac <= 0 || !def->aimDownSight ) {
		return;
	}
	BG_GunSway( sway, def, adsFrac, time, off, &right, &up );
	VectorAdd( angles, off, angles );
	VectorAdd( angles, gunKick, angles );
}

void BG_GunScreenOfs( const vec3_t view, const vec3_t gun, float fovX, float width,
		float *x, float *y ) {
	float scale = width * 0.5f / tan( DEG2RAD( fovX * 0.5f ) );

	// yaw turns left, pitch down
	*x = -scale * tan( DEG2RAD( AngleSubtract( gun[YAW], view[YAW] ) ) );
	*y = scale * tan( DEG2RAD( AngleSubtract( gun[PITCH], view[PITCH] ) ) );
}

#define POSE_MIN_SPEED	0.1f	// units or degrees a second

static float MoveShare( float speed, float min, float top ) {
	if ( speed <= min || top <= min ) {
		return 0;
	}
	return Com_Clamp( 0, 1, ( speed - min ) / ( top - min ) );
}

void BG_GunPoseTarget( const weaponDef_t *def, int stance, float speed, float topSpeed,
		qboolean reloading, vec3_t pos, vec3_t ang ) {
	vec3_t	move, rot, rest = { 0, 0, 0 };
	float	moveMin, rotMin;

	if ( stance & GUN_PRONE ) {
		VectorSet( rest, def->proneOfsF, def->proneOfsR, def->proneOfsU );
	} else if ( stance & GUN_DUCKED ) {
		VectorSet( rest, def->duckedOfsF, def->duckedOfsR, def->duckedOfsU );
	}

	if ( stance & GUN_SPRINTING ) {
		VectorSet( move, def->sprintMoveF, def->sprintMoveR, def->sprintMoveU );
		VectorSet( rot, def->sprintRotP, def->sprintRotY, def->sprintRotR );
		moveMin = def->sprintMoveMinSpeed;
		rotMin = 0;		// the stock game never reads one
	} else if ( stance & GUN_PRONE ) {
		VectorSet( move, def->proneMoveF, def->proneMoveR, def->proneMoveU );
		VectorSet( rot, def->proneRotP, def->proneRotY, def->proneRotR );
		moveMin = def->proneMoveMinSpeed;
		rotMin = def->proneRotMinSpeed;
	} else if ( stance & GUN_DUCKED ) {
		VectorSet( move, def->duckedMoveF, def->duckedMoveR, def->duckedMoveU );
		VectorSet( rot, def->duckedRotP, def->duckedRotY, def->duckedRotR );
		moveMin = def->duckedMoveMinSpeed;
		rotMin = def->duckedRotMinSpeed;
	} else {
		VectorSet( move, def->standMoveF, def->standMoveR, def->standMoveU );
		VectorSet( rot, def->standRotP, def->standRotY, def->standRotR );
		moveMin = def->standMoveMinSpeed;
		rotMin = def->standRotMinSpeed;
	}

	VectorMA( rest, reloading ? 0 : MoveShare( speed, moveMin, topSpeed ), move, pos );
	VectorScale( rot, reloading ? 0 : MoveShare( speed, rotMin, topSpeed ), ang );
}

static float Ease( float now, float target, float rate, float sec ) {
	float step = ( target - now ) * rate * sec;
	float least = POSE_MIN_SPEED * sec;

	if ( now == target ) {
		return target;
	}
	if ( fabs( step ) < least ) {
		step = target > now ? least : -least;
	}
	return fabs( step ) >= fabs( target - now ) ? target : now + step;
}

void BG_GunPoseStep( gunPose_t *pose, const weaponDef_t *def, int stance, float speed,
		float topSpeed, qboolean reloading, int msec ) {
	float	sec = msec * 0.001f;
	float	moveRate = stance & GUN_PRONE ? def->posProneMoveRate : def->posMoveRate;
	float	rotRate = stance & GUN_PRONE ? def->posProneRotRate : def->posRotRate;
	vec3_t	pos, ang;
	int		i;

	BG_GunPoseTarget( def, stance, speed, topSpeed, reloading, pos, ang );
	for ( i = 0; i < 3; i++ ) {
		pose->pos[i] = Ease( pose->pos[i], pos[i], moveRate, sec );
		pose->ang[i] = Ease( pose->ang[i], ang[i], rotRate, sec );
	}
}

void BG_GunPose( const gunPose_t *pose, float adsFrac, vec3_t pos, vec3_t ang ) {
	float keep = Com_Clamp( 0, 1, 1.0f - 2.0f * adsFrac );

	VectorScale( pose->pos, keep, pos );
	VectorScale( pose->ang, keep, ang );
}
