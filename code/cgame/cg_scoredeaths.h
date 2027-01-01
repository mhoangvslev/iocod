// Deaths for the scoreboard; "scores" does not carry them
void CG_ParseScoreDeaths( void );
int CG_ScoreDeaths( int client );

// status icons (ranks, dead, connecting), from the game's "sbicons"
void CG_ParseScoreIcons( void );
const char *CG_ScoreIcon( int client );

// TEAM_RED (allies) or TEAM_BLUE (axis): the one the scoreboard lists first
int CG_ScoreFirstTeam( int allies, int axis, int previous );
