// The scoreboard reads each client's deaths from the game's "sbdeaths" command
#include "test.h"
#include "q_shared.h"
#include "bg_public.h"
#include "../cgame/cg_scoredeaths.h"

static const char	*args[8];
static int			argCount;

int trap_Argc( void ) {
	return argCount;
}

void trap_Argv( int n, char *buffer, int bufferLength ) {
	Q_strncpyz( buffer, n < argCount ? args[n] : "", bufferLength );
}

static void Send( const char **list, int count ) {
	memcpy( args, list, count * sizeof( *list ) );
	argCount = count;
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

	{
		// status icons come in one or more "sbicons <first> <client> <icon> ..."
		static const char *first[] = { "sbicons", "1", "0", "gfx/hud/hud@us_rank1", "3", "gfx/hud/hud@status_dead.tga" };
		static const char *more[] = { "sbicons", "0", "7", "gfx/hud/hud@us_rank2" };
		static const char *none[] = { "sbicons", "1" };

		Send( first, ARRAY_LEN( first ) );
		CG_ParseScoreIcons();
		Send( more, ARRAY_LEN( more ) );
		CG_ParseScoreIcons();
		CHECK( !strcmp( CG_ScoreIcon( 0 ), "gfx/hud/hud@us_rank1" ) );
		CHECK( !strcmp( CG_ScoreIcon( 3 ), "gfx/hud/hud@status_dead.tga" ) );
		CHECK( !strcmp( CG_ScoreIcon( 7 ), "gfx/hud/hud@us_rank2" ) );
		CHECK( !*CG_ScoreIcon( 1 ) && !*CG_ScoreIcon( -1 ) );
		Send( none, ARRAY_LEN( none ) );
		CG_ParseScoreIcons();
		CHECK( !*CG_ScoreIcon( 0 ) );
	}

	// the leading team is listed first; a tie leaves the order as it was
	CHECK( CG_ScoreFirstTeam( 3, 5, TEAM_RED ) == TEAM_BLUE );
	CHECK( CG_ScoreFirstTeam( 5, 3, TEAM_BLUE ) == TEAM_RED );
	CHECK( CG_ScoreFirstTeam( 4, 4, TEAM_BLUE ) == TEAM_BLUE );
	CHECK( CG_ScoreFirstTeam( 0, 0, TEAM_RED ) == TEAM_RED );

	return TEST_RESULT();
}
