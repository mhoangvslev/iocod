/*
===========================================================================
The compass dial as the Call of Duty games move it: not locked to the view, but
a damped spring that lags behind a turn, swings past and settles.

The constants and the order of the steps were measured on United Offensive's
multiplayer cgame; tests/test_compass.c holds its answers.
===========================================================================
*/
#include "../qcommon/q_shared.h"
#include "cg_compass.h"

#define COMPASS_MAX_STEP	5		// ms integrated at once
#define COMPASS_RESET_TIME	500		// ms without a frame before the dial jumps to the view
#define COMPASS_PULL		1000.0f	// degrees/s^2 towards the view
#define COMPASS_DRAG		2.0f	// per second, always
#define COMPASS_BRAKE		3.5f	// per second, while moving away from the view
#define COMPASS_FRICTION	1.0f	// degrees/s per second of travel, always
#define COMPASS_MAX_SPEED	30000.0f

/*
=================
CG_CompassSpring

Move the dial towards "target" (view yaw minus north yaw) up to "time" and
return its angle in [0, 360).
=================
*/
float CG_CompassSpring( cgCompass_t *compass, float target, int time ) {
	float	delta, velocity;
	int		left;

	target = AngleNormalize360( target );

	if ( compass->time > time || time - compass->time > COMPASS_RESET_TIME ) {
		compass->angle = target;
		compass->velocity = 0;
		compass->time = time;
		return target;
	}

	left = time - compass->time;
	compass->time = time;
	delta = AngleSubtract( compass->angle, target );
	velocity = compass->velocity;

	while ( left > 0 ) {
		int		ms = left > COMPASS_MAX_STEP ? COMPASS_MAX_STEP : left;
		float	h = ms * 0.001f;

		left -= ms;

		if ( fabs( delta ) < 0.25f && fabs( velocity ) < 1.0f ) {
			compass->velocity = 0;
			compass->angle = target;
			return target;
		}

		delta = AngleNormalize180( delta + velocity * h );

		if ( delta > 0 ) {
			velocity -= h * COMPASS_PULL;
		} else if ( delta < 0 ) {
			velocity += h * COMPASS_PULL;
		}
		velocity -= velocity * h * COMPASS_DRAG;

		if ( velocity > 0 ) {
			if ( delta > 0 ) {
				velocity -= velocity * h * COMPASS_BRAKE;
			}
			velocity -= h * COMPASS_FRICTION;
			if ( velocity < 0 ) {
				velocity = 0;
			}
		} else {
			if ( delta < 0 ) {
				velocity -= velocity * h * COMPASS_BRAKE;
			}
			velocity += h * COMPASS_FRICTION;
			if ( velocity > 0 ) {
				velocity = 0;
			}
		}

		velocity = Com_Clamp( -COMPASS_MAX_SPEED, COMPASS_MAX_SPEED, velocity );
	}

	compass->velocity = velocity;
	compass->angle = AngleNormalize360( delta + target );
	return compass->angle;
}
