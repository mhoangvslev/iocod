/*
The AI module shared by multiplayer bots and single player soldiers
(docs/ai.md). The game hands it a goal and the actor's body; it answers with
the movement command a player would send, so both move under the same physics.

An agent is any number below MAX_GENTITIES: an actor need not be a client.
This header is a C interface and stays free of game internals, so that what is
behind it can become C++. No exception may cross it.
*/
#pragma once

#include "../qcommon/q_shared.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
	G_AI_GOAL_NONE,
	G_AI_GOAL_MOVE,		// get within radius of point, measured along the ground
	G_AI_GOAL_LOOK		// face point
} g_aiGoalType_t;

typedef struct {
	g_aiGoalType_t	type;
	vec3_t			point;
	float			radius;
} g_aiGoal_t;

// what the actor's body is doing this frame
typedef struct {
	vec3_t	origin;
	float	viewHeight;		// eyes above origin
	vec3_t	viewAngles;
	int		deltaAngles[3];	// as in playerState_t, taken off the command's angles
} g_aiBody_t;

typedef enum {
	G_AI_IDLE,		// no goal
	G_AI_BUSY,
	G_AI_DONE		// the goal is met
} g_aiStatus_t;

// forgets every agent's goal
void G_AI_Reset( void );

// NULL drops the goal
void G_AI_SetGoal( int agent, const g_aiGoal_t *goal );

/*
Fills the angles, moves and buttons of cmd and clears the rest of it: the
caller sets serverTime and weapon.
*/
g_aiStatus_t G_AI_Think( int agent, const g_aiBody_t *body, usercmd_t *cmd );

#ifdef __cplusplus
}
#endif
