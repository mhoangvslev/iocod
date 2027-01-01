// "sbdeaths <client> <deaths> ...", sent by the game ahead of "scores"
#include "cg_local.h"
#include "cg_scoredeaths.h"

static int sbDeaths[MAX_CLIENTS];

void CG_ParseScoreDeaths( void ) {
	char	client[16], deaths[16];
	int		i;

	memset( sbDeaths, 0, sizeof( sbDeaths ) );
	for ( i = 1; i + 1 < trap_Argc(); i += 2 ) {
		int num;

		trap_Argv( i, client, sizeof( client ) );
		trap_Argv( i + 1, deaths, sizeof( deaths ) );
		num = atoi( client );
		if ( num >= 0 && num < MAX_CLIENTS ) {
			sbDeaths[num] = atoi( deaths );
		}
	}
}

int CG_ScoreDeaths( int client ) {
	return client >= 0 && client < MAX_CLIENTS ? sbDeaths[client] : 0;
}

#define SB_ICON_PATH 64

static char sbIcons[MAX_CLIENTS][SB_ICON_PATH];

// "sbicons <first> <client> <icon> ...": a long list comes in several, the first marked 1
void CG_ParseScoreIcons( void ) {
	char	first[16], client[16];
	int		i;

	trap_Argv( 1, first, sizeof( first ) );
	if ( atoi( first ) ) {
		memset( sbIcons, 0, sizeof( sbIcons ) );
	}
	for ( i = 2; i + 1 < trap_Argc(); i += 2 ) {
		int num;

		trap_Argv( i, client, sizeof( client ) );
		num = atoi( client );
		if ( num >= 0 && num < MAX_CLIENTS ) {
			trap_Argv( i + 1, sbIcons[num], SB_ICON_PATH );
		}
	}
}

const char *CG_ScoreIcon( int client ) {
	return client >= 0 && client < MAX_CLIENTS ? sbIcons[client] : "";
}

int CG_ScoreFirstTeam( int allies, int axis, int previous ) {
	if ( allies == axis ) {
		return previous;
	}
	return allies > axis ? TEAM_RED : TEAM_BLUE;
}
