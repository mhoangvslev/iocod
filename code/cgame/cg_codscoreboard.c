/*
===========================================================================
This file is part of iocod, an engine for Call of Duty 1 / United Offensive.
===========================================================================
*/

// The scoreboard as retail draws it. Positions were measured on retail
// screenshots and are in 640x480 coordinates.

#include "cg_local.h"
#include "../ui/ui_shared.h"
#include "cg_scoredeaths.h"

#ifdef STANDALONE

void		Localize_LoadFile( const char *name );
const char	*Localize_GetString( const char *key );

#define SB_LEFT		122.0f
#define SB_TOP_Y	28.0f
#define SB_WIDTH	399.0f
#define SB_HEIGHT	429.0f
#define SB_TEXT_LEFT	131.0f
#define SB_TEXT_RIGHT	509.0f
#define SB_SCORE_CENTER	350.0f
#define SB_DEATHS_CENTER 422.0f
#define SB_NAME_X	150.0f
#define SB_ROW_SCORE	365.0f
#define SB_ROW_DEATHS	441.0f
#define SB_ROW_PING	512.0f

#define SB_TITLE_SCALE	0.41f
#define SB_HEAD_SCALE	0.29f
#define SB_SMALL_SCALE	0.2f
#define SB_TEXT_DROP	1.5f	// retail's text sits this much lower

void CG_LoadScoreboardStrings( void ) {
	Localize_LoadFile( "cgame.str" );
	Localize_LoadFile( "dm.str" );
	Localize_LoadFile( "tdm.str" );
	Localize_LoadFile( "sd.str" );
	Localize_LoadFile( "re.str" );
	Localize_LoadFile( "bel.str" );
	Localize_LoadFile( "hq.str" );
	Localize_LoadFile( "mpscript.str" );
}

// as the game's "sbteams" gives them; [0] allies, [1] axis
static struct {
	char	name[64];
	vec4_t	color;
	char	banner[MAX_QPATH];
} sbTeams[2];

void CG_ParseScoreTeams( void ) {
	int i;

	for ( i = 0; i < 2; i++ ) {
		const char *name = CG_Argv( 1 + i * 3 );
		float *c = sbTeams[i].color;

		// the scripts set a localized string reference
		while ( *name && !isalpha( (unsigned char)*name ) ) {
			name++;
		}
		Q_strncpyz( sbTeams[i].name, *name ? Localize_GetString( name ) : "", sizeof( sbTeams[i].name ) );
		if ( sscanf( CG_Argv( 2 + i * 3 ), "%f %f %f", &c[0], &c[1], &c[2] ) != 3 ) {
			c[0] = c[1] = c[2] = 1.0f;
		}
		c[3] = 1.0f;
		Q_strncpyz( sbTeams[i].banner, CG_Argv( 3 + i * 3 ), sizeof( sbTeams[i].banner ) );
	}
}

// align: 0 starts at x, 1 ends at x, 2 is centred on x
static void SB_ColorText( float x, float y, float scale, float *color, const char *text, int align ) {
	if ( align ) {
		x -= CG_Text_Width( text, scale, 0 ) / (float)align;
	}
	CG_Text_Paint( x, y + SB_TEXT_DROP, scale, color, text, 0, 0, ITEM_TEXTSTYLE_SHADOWED );
}

static void SB_Text( float x, float y, float scale, const char *text, int align ) {
	SB_ColorText( x, y, scale, colorWhite, text, align );
}

static int SB_Count( team_t team, int *ping ) {
	int i, count = 0, pinged = 0, total = 0;

	for ( i = 0; i < cg.numScores; i++ ) {
		if ( cg.scores[i].team != team ) {
			continue;
		}
		count++;
		if ( cg.scores[i].ping >= 0 ) {
			total += cg.scores[i].ping;
			pinged++;
		}
	}
	if ( ping ) {
		*ping = pinged ? total / pinged : 0;
	}
	return count;
}

// one group of players with its banner; returns the y below it. A team shows while either
// team has players, with its score and average ping on the banner.
static float SB_Group( float y, team_t team, const char *banner, const char *one, const char *many ) {
	static vec4_t grey = { 0.5f, 0.5f, 0.5f, 0.6f };
	static vec4_t teamRow;
	const int side = team == TEAM_RED ? 0 : team == TEAM_BLUE ? 1 : -1;
	float *color = side >= 0 ? sbTeams[side].color : colorWhite;
	int i, ping, count;

	count = SB_Count( team, &ping );
	if ( !count && ( side < 0 || ( !SB_Count( TEAM_RED, NULL ) && !SB_Count( TEAM_BLUE, NULL ) ) ) ) {
		return y;
	}
	if ( side >= 0 && sbTeams[side].banner[0] ) {
		banner = sbTeams[side].banner;
	}

	CG_DrawPic( SB_TEXT_LEFT, y, 382, 24, trap_R_RegisterShaderNoMip( banner ) );
	if ( side >= 0 && sbTeams[side].name[0] ) {
		// va() has a few buffers, so the count can go into a second one
		SB_ColorText( 135, y + 16, SB_HEAD_SCALE, color, va( "%s (%s)", sbTeams[side].name,
			va( (char *)( count == 1 ? one : many ), va( "%i", count ) ) ), 0 );
	} else {
		SB_ColorText( 135, y + 16, SB_HEAD_SCALE, color,
			va( (char *)( count == 1 ? one : many ), va( "%i", count ) ), 0 );
	}
	if ( side >= 0 ) {
		SB_ColorText( SB_ROW_SCORE, y + 17, SB_HEAD_SCALE, color, va( "%i", cg.teamScores[side] ), 1 );
		SB_ColorText( SB_ROW_PING, y + 17, SB_HEAD_SCALE, color, va( "%i", ping ), 1 );
	}
	y += 24;

	for ( i = 0; i < cg.numScores; i++ ) {
		const score_t *score = &cg.scores[i];
		const char *icon;

		if ( score->team != team || y > 425 ) {
			continue;
		}
		if ( score->client == cg.snap->ps.clientNum ) {
			if ( side >= 0 ) {
				VectorCopy( color, teamRow );
				teamRow[3] = 0.25f;
				CG_FillRect( SB_TEXT_LEFT, y, 382, 12, teamRow );
			} else {
				CG_FillRect( SB_TEXT_LEFT, y, 382, 12, grey );
			}
		}
		icon = CG_ScoreIcon( score->client );
		if ( *icon ) {
			CG_DrawPic( SB_TEXT_LEFT + 1, y, 12, 12, trap_R_RegisterShaderNoMip( icon ) );
		}
		SB_Text( SB_NAME_X, y + 9, SB_SMALL_SCALE, cgs.clientinfo[score->client].name, 0 );
		if ( team != TEAM_SPECTATOR ) {
			SB_Text( SB_ROW_SCORE, y + 9, SB_SMALL_SCALE, va( "%i", score->score ), 1 );
			SB_Text( SB_ROW_DEATHS, y + 9, SB_SMALL_SCALE, va( "%i", CG_ScoreDeaths( score->client ) ), 1 );
		}
		SB_Text( SB_ROW_PING, y + 9, SB_SMALL_SCALE,
			score->ping == -1 ? "..." : va( "%i", score->ping ), 1 );
		y += 12;
	}
	return y + 4;
}

static const char *SB_GametypeName( void ) {
	const char *type = Info_ValueForKey( CG_ConfigString( CS_SERVERINFO ), "g_scriptGametype" );
	static const struct {
		const char *type, *key;
	} names[] = {
		{ "dm", "DM_DEATHMATCH" },
		{ "tdm", "TDM_TEAM_DEATHMATCH" },
		{ "sd", "SD_SEARCH_AND_DESTROY" },
		{ "re", "RE_RETRIEVAL" },
		{ "bel", "BEL_BEHIND_ENEMY_LINES" },
		{ "hq", "HQ_HEADQUARTERS" },
	};
	int i;

	for ( i = 0; i < ARRAY_LEN( names ); i++ ) {
		if ( !Q_stricmp( type, names[i].type ) ) {
			return Localize_GetString( names[i].key );
		}
	}
	return type;
}

qboolean CG_CodScoreboardShowing( void ) {
	return cg.showScores || cg.predictedPlayerState.pm_type == PM_INTERMISSION;
}

// drawn after the weapon in hand, see CG_Draw2DOnly
qboolean CG_DrawCodScoreboard( void ) {
	static vec4_t back = { 0.05f, 0.05f, 0.05f, 0.82f };
	static vec4_t edge = { 0.35f, 0.35f, 0.35f, 0.9f };
	char objective[MAX_STRING_CHARS];
	char spectators[64];
	const char *info, *line, *map, *one, *many;
	char *s, *next;
	float y;

	if ( !CG_CodScoreboardShowing() ) {
		return qfalse;
	}
#ifdef STANDALONE
	if ( trap_ShowScreen( "scoreboard" ) ) {
		return qtrue;
	}
#endif
	info = CG_ConfigString( CS_SERVERINFO );

	CG_FillRect( SB_LEFT, SB_TOP_Y, SB_WIDTH, SB_HEIGHT, back );
	CG_FillRect( SB_LEFT + 4, SB_TOP_Y + 3, SB_WIDTH - 8, 1, edge );
	CG_FillRect( SB_LEFT + 4, 76, SB_WIDTH - 8, 1, edge );
	CG_FillRect( SB_LEFT + 4, 438, SB_WIDTH - 8, 1, edge );

	SB_Text( SB_TEXT_LEFT, 53, SB_TITLE_SCALE, SB_GametypeName(), 0 );
	// "mp/mp_foy" is shown as "mp_foy"
	map = Info_ValueForKey( info, "mapname" );
	SB_Text( SB_TEXT_RIGHT, 53, SB_TITLE_SCALE, strrchr( map, '/' ) ? strrchr( map, '/' ) + 1 : map, 1 );

	trap_Cvar_VariableStringBuffer( "cg_objectiveText", objective, sizeof( objective ) );
	line = objective[0] == '@' ? objective + 1 : objective;
	Q_strncpyz( objective, Localize_GetString( line ), sizeof( objective ) );
	y = 69;
	for ( s = objective; s && *s; s = next ) {
		next = strchr( s, '\n' );
		if ( next ) {
			*next++ = '\0';
		}
		SB_Text( SB_TEXT_LEFT, y, SB_SMALL_SCALE * 1.2f, s, 0 );
		y += 8;
	}

	SB_Text( SB_SCORE_CENTER, 89, SB_HEAD_SCALE, Localize_GetString( "CGAME_SB_SCORE" ), 2 );
	SB_Text( SB_DEATHS_CENTER, 89, SB_HEAD_SCALE, Localize_GetString( "CGAME_SB_DEATHS" ), 2 );
	SB_Text( SB_ROW_PING + 1, 89, SB_HEAD_SCALE, Localize_GetString( "CGAME_SB_PING" ), 1 );

	one = Localize_GetString( "CGAME_SB_PLAYER" );
	many = Localize_GetString( "CGAME_SB_PLAYERS" );
	y = 95;
	// the leading team first
	{
		static int first = TEAM_RED;
		const char *flags[2] = { "gfx/hud/hud@mpflag_american.dds", "gfx/hud/hud@mpflag_german.dds" };
		int team;

		first = CG_ScoreFirstTeam( cg.teamScores[0], cg.teamScores[1], first );
		team = first;
		y = SB_Group( y, team, flags[team == TEAM_BLUE], one, many );
		team = first == TEAM_RED ? TEAM_BLUE : TEAM_RED;
		y = SB_Group( y, team, flags[team == TEAM_BLUE], one, many );
	}
	y = SB_Group( y, TEAM_FREE, "gfx/hud/hud@mpflag_none.dds", one, many );
	Com_sprintf( spectators, sizeof( spectators ), "%s (%%s)", Localize_GetString( "CGAME_SPECTATORS" ) );
	SB_Group( y, TEAM_SPECTATOR, "gfx/hud/hud@mpflag_spectator.dds", spectators, spectators );

	SB_Text( SB_TEXT_LEFT, 449, SB_SMALL_SCALE, Info_ValueForKey( info, "sv_hostname" ), 0 );
	if ( cgs.localServer ) {
		SB_Text( SB_TEXT_RIGHT, 449, SB_SMALL_SCALE,
			Localize_GetString( "CGAME_LISTENSERVER" ), 1 );
	}

	// ask for fresh scores while it is up
	if ( cg.scoresRequestTime + 2000 < cg.time ) {
		cg.scoresRequestTime = cg.time;
		trap_SendClientCommand( "score" );
	}
	return qtrue;
}

#endif
