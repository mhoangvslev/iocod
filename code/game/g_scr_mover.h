// moveTo, rotateTo and their kin: script entities that move over a number of seconds
#include "../qcommon/q_shared.h"

typedef struct {
	qboolean	active, gravity;
	vec3_t		from, delta;		// delta is the velocity when gravity is set
	int			start, duration, accel, decel;	// ms
} gMove_t;

// The part of the way covered, 0 to 1: speeding up for accel ms, slowing down for decel ms
float G_MoveFraction( int elapsed, int duration, int accel, int decel );

// from "from" to "to"; seconds as the script gives them
void G_MoveTo( gMove_t *move, const vec3_t from, const vec3_t to, float seconds,
	float accel, float decel, int time );
// thrown with a velocity, falling
void G_MoveGravity( gMove_t *move, const vec3_t from, const vec3_t velocity, float seconds, int time );

// Where it is at time. True once, when the move has just ended.
qboolean G_MoveRun( gMove_t *move, int time, vec3_t out );
