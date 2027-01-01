// The AI is handed a goal and answers with a player's movement command
#include "test.h"
#include "q_shared.h"
#include "g_ai.h"

static g_aiBody_t body;
static usercmd_t cmd;

// the angle the server would give the player for this command
static float ViewAngle( int axis ) {
	return AngleNormalize180( SHORT2ANGLE( cmd.angles[axis] + body.deltaAngles[axis] ) );
}

static qboolean Near( float a, float b ) {
	return fabs( AngleNormalize180( a - b ) ) < 0.1f;
}

static void CheckStands( void ) {
	CHECK( !cmd.forwardmove && !cmd.rightmove && !cmd.upmove && !cmd.buttons );
	CHECK( Near( ViewAngle( PITCH ), body.viewAngles[PITCH] ) );
	CHECK( Near( ViewAngle( YAW ), body.viewAngles[YAW] ) );
}

int main( void ) {
	g_aiGoal_t move = { G_AI_GOAL_MOVE, { 100, 400, 50 }, 16 };
	g_aiGoal_t look = { G_AI_GOAL_LOOK, { 100, 200, 160 }, 0 };

	VectorSet( body.origin, 100, 100, 0 );
	body.viewHeight = 60;
	VectorSet( body.viewAngles, 10, -45, 0 );
	body.deltaAngles[YAW] = ANGLE2SHORT( 30 );
	G_AI_Reset();

	// no goal: stand and keep looking where the body looks
	cmd.forwardmove = 99;
	cmd.weapon = 3;
	CHECK( G_AI_Think( 5, &body, &cmd ) == G_AI_IDLE );
	CheckStands();
	CHECK( !cmd.weapon && !cmd.serverTime );

	// walk north, level, whatever the height of the goal
	G_AI_SetGoal( 5, &move );
	CHECK( G_AI_Think( 5, &body, &cmd ) == G_AI_BUSY );
	CHECK( cmd.forwardmove == 127 && !cmd.rightmove );
	CHECK( Near( ViewAngle( YAW ), 90 ) );
	CHECK( Near( ViewAngle( PITCH ), 0 ) );

	// each agent has its own goal
	CHECK( G_AI_Think( 6, &body, &cmd ) == G_AI_IDLE );

	// within the radius, whatever the height: done, and stop
	body.origin[1] = 390;
	CHECK( G_AI_Think( 5, &body, &cmd ) == G_AI_DONE );
	CheckStands();

	// face a point: 100 up and 100 away from the eyes is 45 degrees up
	body.origin[1] = 100;
	G_AI_SetGoal( 5, &look );
	CHECK( G_AI_Think( 5, &body, &cmd ) == G_AI_DONE );
	CHECK( !cmd.forwardmove );
	CHECK( Near( ViewAngle( YAW ), 90 ) );
	CHECK( Near( ViewAngle( PITCH ), -45 ) );

	// dropped and reset goals
	G_AI_SetGoal( 5, NULL );
	CHECK( G_AI_Think( 5, &body, &cmd ) == G_AI_IDLE );
	G_AI_SetGoal( 5, &move );
	G_AI_Reset();
	CHECK( G_AI_Think( 5, &body, &cmd ) == G_AI_IDLE );

	// an actor need not be a client, and a number out of range does nothing
	G_AI_SetGoal( MAX_GENTITIES - 1, &move );
	CHECK( G_AI_Think( MAX_GENTITIES - 1, &body, &cmd ) == G_AI_BUSY );
	G_AI_SetGoal( MAX_GENTITIES, &move );
	G_AI_SetGoal( -1, &move );
	CHECK( G_AI_Think( MAX_GENTITIES, &body, &cmd ) == G_AI_IDLE );
	CHECK( G_AI_Think( -1, &body, &cmd ) == G_AI_IDLE );

	return TEST_RESULT();
}
