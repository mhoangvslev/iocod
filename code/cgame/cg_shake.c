#include "cg_shake.h"

#define MAX_SHAKES		4
#define SHAKE_SCALE		0.05f	// of the file's intensity
#define SHAKE_UNITS		0.8f

typedef struct {
	vec3_t	origin;
	float	intensity, radius;
	int		start, life;
} cgShake_t;

static cgShake_t	shakes[MAX_SHAKES];
static float		phase;

void CG_ShakeClear( void ) {
	memset( shakes, 0, sizeof( shakes ) );
}

// how strong it still is, and how near the view is to it
static float Strength( const cgShake_t *shake, const vec3_t view, int time, float *amplitude ) {
	int		age = time - shake->start;
	float	near;

	*amplitude = 0;
	if ( age < 0 || age >= shake->life || shake->radius <= 0 ) {
		return 0;
	}
	*amplitude = shake->intensity * ( 1.0f - (float)age / shake->life );
	near = 1.0f - Distance( view, shake->origin ) / shake->radius;
	return near > 0 ? *amplitude * near : 0;
}

void CG_ShakeAdd( const vec3_t origin, float intensity, float radius, int life, int time ) {
	cgShake_t	*shake = &shakes[0];
	qboolean	shaking = qfalse;
	int			i;

	if ( life <= 0 || intensity <= 0 ) {
		return;
	}
	// the one that ends first makes room
	for ( i = 0; i < MAX_SHAKES; i++ ) {
		if ( time < shakes[i].start + shakes[i].life ) {
			shaking = qtrue;
		}
		if ( shakes[i].start + shakes[i].life < shake->start + shake->life ) {
			shake = &shakes[i];
		}
	}
	// a new swing only when the view was still
	if ( !shaking ) {
		phase = ( time % 1000 ) * 0.001f * 2.0f * M_PI;
	}
	VectorCopy( origin, shake->origin );
	shake->intensity = intensity * SHAKE_SCALE;
	shake->radius = radius;
	shake->start = time;
	shake->life = life;
}

qboolean CG_ShakeView( const vec3_t view, int time, float (*rnd)( void ), vec3_t origin,
		vec3_t angles ) {
	float	best = 0, amplitude = 0, a, s, t;
	int		i;

	for ( i = 0; i < MAX_SHAKES; i++ ) {
		s = Strength( &shakes[i], view, time, &a );
		if ( s > best ) {
			best = s;
			amplitude = a;
		}
	}
	if ( best <= 0 ) {
		return qfalse;
	}
	s = best > 1 ? 1 : best;
	for ( i = 0; i < 3; i++ ) {
		origin[i] = ( rnd() * 2 - 1 ) * SHAKE_UNITS * s;
	}
	t = time / 600.0f;
	angles[PITCH] = sin( 8 * M_PI * t + phase ) * s * amplitude * 18;
	angles[YAW] = sin( 15 * M_PI * t + phase ) * s * amplitude * 16;
	angles[ROLL] = sin( 12 * M_PI * t + phase ) * s * amplitude * 10;
	return qtrue;
}
