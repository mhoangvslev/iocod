#include "g_scr_mover.h"

#define MOVE_GRAVITY	800.0f

float G_MoveFraction( int elapsed, int duration, int accel, int decel ) {
	float	t, total, speed, up, down;

	if ( elapsed >= duration || duration <= 0 ) {
		return 1.0f;
	}
	if ( elapsed <= 0 ) {
		return 0.0f;
	}
	t = elapsed;
	total = duration;
	up = accel;
	down = decel;
	// ramps longer than the move are cut to fit it
	if ( up + down > total ) {
		up = total * up / ( up + down );
		down = total - up;
	}
	// the steady speed that covers the whole way in the time
	speed = 1.0f / ( total - 0.5f * ( up + down ) );
	if ( t < up ) {
		return 0.5f * speed * t * t / up;
	}
	if ( t > total - down ) {
		t = total - t;
		return 1.0f - 0.5f * speed * t * t / down;
	}
	return speed * ( t - 0.5f * up );
}

static void Begin( gMove_t *move, const vec3_t from, float seconds, int time ) {
	memset( move, 0, sizeof( *move ) );
	move->active = qtrue;
	move->start = time;
	move->duration = seconds > 0 ? (int)( seconds * 1000 ) : 0;
	VectorCopy( from, move->from );
}

void G_MoveTo( gMove_t *move, const vec3_t from, const vec3_t to, float seconds,
	float accel, float decel, int time ) {
	Begin( move, from, seconds, time );
	VectorSubtract( to, from, move->delta );
	move->accel = accel > 0 ? (int)( accel * 1000 ) : 0;
	move->decel = decel > 0 ? (int)( decel * 1000 ) : 0;
}

void G_MoveGravity( gMove_t *move, const vec3_t from, const vec3_t velocity, float seconds, int time ) {
	Begin( move, from, seconds, time );
	move->gravity = qtrue;
	VectorCopy( velocity, move->delta );
}

qboolean G_MoveRun( gMove_t *move, int time, vec3_t out ) {
	int		elapsed;
	float	s;

	if ( !move->active ) {
		return qfalse;
	}
	elapsed = time - move->start;
	if ( elapsed >= move->duration ) {
		elapsed = move->duration;
		move->active = qfalse;
	}
	if ( move->gravity ) {
		s = elapsed * 0.001f;
		VectorMA( move->from, s, move->delta, out );
		out[2] -= 0.5f * MOVE_GRAVITY * s * s;
	} else {
		VectorMA( move->from, G_MoveFraction( elapsed, move->duration, move->accel, move->decel ),
			move->delta, out );
	}
	return !move->active;
}
