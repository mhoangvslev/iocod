// Recoil, worked out the way United Offensive does it (docs/weapons-and-damage.md)
#include <math.h>
#include "q_shared.h"
#include "bg_kick_cod1.h"

#define KICK_STEP_MSEC		5
#define VIEW_KICK_MAX		10.0f	// degrees, each axis
#define VIEW_RETURN_SCALE	0.06f	// of the velocity, on the way back
#define NO_WEAPON_CENTER	2400.0f

static float Between( float min, float max, float rnd ) {
	return min + ( max - min ) * rnd;
}

void BG_WeaponKickFire( weaponKick_t *kick, const weaponDef_t *def, float adsFrac, const float rnd[4] ) {
	qboolean	sights = ( adsFrac == 1.0f );
	float		pitch, yaw;

	pitch = sights ? Between( def->adsViewKickPitchMin, def->adsViewKickPitchMax, rnd[0] )
		: Between( def->hipViewKickPitchMin, def->hipViewKickPitchMax, rnd[0] );
	yaw = sights ? Between( def->adsViewKickYawMin, def->adsViewKickYawMax, rnd[1] )
		: Between( def->hipViewKickYawMin, def->hipViewKickYawMax, rnd[1] );
	kick->viewVel[PITCH] = -pitch;
	kick->viewVel[YAW] = yaw;
	kick->viewVel[ROLL] = -0.5f * yaw;

	sights = ( adsFrac > 0.0f );
	kick->gunVel[PITCH] += sights ? Between( def->adsGunKickPitchMin, def->adsGunKickPitchMax, rnd[2] )
		: Between( def->hipGunKickPitchMin, def->hipGunKickPitchMax, rnd[2] );
	kick->gunVel[YAW] += sights ? Between( def->adsGunKickYawMin, def->adsGunKickYawMax, rnd[3] )
		: Between( def->hipGunKickYawMin, def->hipGunKickYawMax, rnd[3] );
}

// a spring without damping outwards, slowed on the way back, that stops at the centre
static void ViewKickAxis( float *angle, float *vel, float center, float dt ) {
	float	move, next;

	if ( *angle == 0 && *vel == 0 ) {
		return;
	}
	*vel += ( *angle > 0 ? -center : center ) * dt;
	move = *vel * dt;
	if ( move * *angle < 0 ) {
		move *= VIEW_RETURN_SCALE;
	}
	next = *angle + move;
	if ( next * *angle < 0 || next == 0 ) {
		*angle = 0;
		*vel = 0;
		return;
	}
	*angle = Com_Clamp( -VIEW_KICK_MAX, VIEW_KICK_MAX, next );
}

static void GunKickAxis( float *angle, float *vel, float dt, float maxAngle,
	float accel, float speedMax, float speedDecay, float staticDecay ) {
	if ( fabs( *angle ) < 0.25f && fabs( *vel ) < 1.0f ) {
		*angle = 0;
		*vel = 0;
		return;
	}
	*angle += *vel * dt;
	if ( *angle > maxAngle ) {
		*angle = maxAngle;
		if ( *vel > 0 ) {
			*vel = 0;
		}
	} else if ( *angle < -maxAngle ) {
		*angle = -maxAngle;
		if ( *vel < 0 ) {
			*vel = 0;
		}
	}
	if ( *angle > 0 ) {
		*vel -= accel * dt;
	} else if ( *angle < 0 ) {
		*vel += accel * dt;
	}
	*vel -= *vel * speedDecay * dt;
	if ( *vel > 0 ) {
		*vel -= staticDecay * dt;
		if ( *vel < 0 ) {
			*vel = 0;
		}
	} else {
		*vel += staticDecay * dt;
		if ( *vel > 0 ) {
			*vel = 0;
		}
	}
	*vel = Com_Clamp( -speedMax, speedMax, *vel );
}

#define BLEND( name ) ( def->hip##name + ( def->ads##name - def->hip##name ) * adsFrac )

void BG_WeaponKickStep( weaponKick_t *kick, const weaponDef_t *def, float adsFrac, int msec ) {
	float	center, accel, speedMax, speedDecay, staticDecay, dt;
	int		i, step;

	center = !def ? NO_WEAPON_CENTER : adsFrac > 0.5f ? def->adsViewKickCenterSpeed
		: def->hipViewKickCenterSpeed;

	for ( ; msec > 0 ; msec -= step ) {
		step = msec < KICK_STEP_MSEC ? msec : KICK_STEP_MSEC;
		dt = step * 0.001f;

		for ( i = 0 ; i < 3 ; i++ ) {
			ViewKickAxis( &kick->viewAngles[i], &kick->viewVel[i], center, dt );
		}
		if ( !def || !def->aimDownSight ) {
			continue;
		}
		accel = BLEND( GunKickAccel );
		speedMax = BLEND( GunKickSpeedMax );
		speedDecay = BLEND( GunKickSpeedDecay );
		staticDecay = BLEND( GunKickStaticDecay );
		GunKickAxis( &kick->gunAngles[PITCH], &kick->gunVel[PITCH], dt, def->gunMaxPitch,
			accel, speedMax, speedDecay, staticDecay );
		GunKickAxis( &kick->gunAngles[YAW], &kick->gunVel[YAW], dt, def->gunMaxYaw,
			accel, speedMax, speedDecay, staticDecay );
	}
}
