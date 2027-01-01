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
