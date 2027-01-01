/*
Carries out goals directly: it steers in a straight line and knows nothing of
walls, cover or enemies yet.
*/
#include "g_ai.h"

static g_aiGoal_t goals[MAX_GENTITIES];

void G_AI_Reset( void ) {
	memset( goals, 0, sizeof( goals ) );
}

void G_AI_SetGoal( int agent, const g_aiGoal_t *goal ) {
	if ( agent < 0 || agent >= MAX_GENTITIES ) {
		return;
	}
	if ( goal ) {
		goals[agent] = *goal;
	} else {
		memset( &goals[agent], 0, sizeof( goals[agent] ) );
	}
}

g_aiStatus_t G_AI_Think( int agent, const g_aiBody_t *body, usercmd_t *cmd ) {
	const g_aiGoal_t	*goal;
	g_aiStatus_t		status = G_AI_IDLE;
	vec3_t				angles, dir;
	int					i;

	memset( cmd, 0, sizeof( *cmd ) );
	VectorCopy( body->viewAngles, angles );
	goal = agent >= 0 && agent < MAX_GENTITIES ? &goals[agent] : NULL;

	if ( goal && goal->type == G_AI_GOAL_MOVE ) {
		VectorSubtract( goal->point, body->origin, dir );
		dir[2] = 0;
		if ( VectorLength( dir ) <= goal->radius ) {
			status = G_AI_DONE;
		} else {
			status = G_AI_BUSY;
			vectoangles( dir, angles );
			cmd->forwardmove = 127;
		}
	} else if ( goal && goal->type == G_AI_GOAL_LOOK ) {
		VectorSubtract( goal->point, body->origin, dir );
		dir[2] -= body->viewHeight;
		vectoangles( dir, angles );
		status = G_AI_DONE;
	}

	for ( i = 0; i < 3; i++ ) {
		cmd->angles[i] = ANGLE2SHORT( angles[i] ) - body->deltaAngles[i];
	}
	return status;
}
