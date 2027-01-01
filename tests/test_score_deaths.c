// The scoreboard reads each client's deaths from the game's "sbdeaths" command
#include "test.h"
#include "q_shared.h"
#include "../cgame/cg_scoredeaths.h"

static const char	*args[8];
static int			argCount;

int trap_Argc( void ) {
	return argCount;
}

void trap_Argv( int n, char *buffer, int bufferLength ) {
	Q_strncpyz( buffer, n < argCount ? args[n] : "", bufferLength );
}

int main( void ) {
	static const char *two[] = { "sbdeaths", "0", "2", "5", "7" };
	static const char *bad[] = { "sbdeaths", "-1", "3", "999", "4", "1" };

	memcpy( args, two, sizeof( two ) );
	argCount = ARRAY_LEN( two );
	CG_ParseScoreDeaths();
	CHECK( CG_ScoreDeaths( 0 ) == 2 );
	CHECK( CG_ScoreDeaths( 5 ) == 7 );
	CHECK( CG_ScoreDeaths( 1 ) == 0 );

	// a new list replaces the old; bad numbers and a missing value are skipped
	memcpy( args, bad, sizeof( bad ) );
	argCount = ARRAY_LEN( bad );
	CG_ParseScoreDeaths();
	CHECK( CG_ScoreDeaths( 0 ) == 0 );
	CHECK( CG_ScoreDeaths( 1 ) == 0 );
	CHECK( CG_ScoreDeaths( -1 ) == 0 );
	return TEST_RESULT();
}
