// Loading the sound aliases of the current map. See docs/sound.md.
#include "client.h"
#include "../qcommon/bg_soundalias.h"

static char *ReadText( const char *path ) {
	void	*text;

	FS_ReadFile( path, &text );
	return text;
}

static void FreeText( char *text ) {
	FS_FreeFile( text );
}

static char **ListFiles( const char *dir, const char *ext, int *count ) {
	return FS_ListFiles( dir, ext, count );
}

void CL_LoadSoundAliases( const char *mapname ) {
	static const saFiles_t	files = { ReadText, FreeText, ListFiles, FS_FreeFileList };
	char		map[MAX_QPATH];
	const char	*game;

	// the server sends "mp/mp_foy" or "mp_foy"
	COM_StripExtension( COM_SkipPath( (char *)mapname ), map, sizeof( map ) );
	Q_strlwr( map );

	// rows can be limited to "game_main" or "game_uo": where the map comes from
	game = FS_FileGameDir( cl.mapname );
	if ( !game ) {
		game = "";
	}

	SA_LoadMap( map, game, &files );
	Com_Printf( "%d sound aliases loaded for %s\n", SA_Count(), map );
}

static float Roll( void ) {
	return ( rand() & 0x7fff ) / 32768.0f;
}

void CL_PlaySoundAlias( const char *name, vec3_t origin, int entnum ) {
	const soundAlias_t	*a;
	soundShape_t		shape;
	sfxHandle_t			sfx;
	const char			*ext;
	float				distance = 0;

	if ( !name[0] ) {
		return;
	}
	Com_Memset( &shape, 0, sizeof( shape ) );
	shape.local = origin == NULL;
	if ( !shape.local ) {
		distance = Distance( origin, cl.snap.ps.origin );
	}

	a = SA_Pick( name, distance, Roll );
	if ( !a ) {
		Com_DPrintf( "no sound alias '%s'\n", name );
		return;
	}
	// no MP3 decoder yet
	ext = COM_GetExtension( a->file );
	if ( !Q_stricmp( ext, "mp3" ) ) {
		return;
	}
	// channels without a place in the world are heard as the listener's own
	if ( a->channel == SA_CHANNEL_MENU || a->channel >= SA_CHANNEL_LOCAL ) {
		shape.local = qtrue;
	}
	if ( !shape.local && distance >= a->distMax ) {
		return;
	}

	sfx = S_RegisterSound( va( "sound/%s", a->file ), qfalse );
	if ( !sfx ) {
		return;
	}
	shape.volume = SA_Volume( a, Roll() );
	shape.pitch = SA_Pitch( a, Roll() );
	shape.distMin = a->distMin;
	shape.distMax = a->distMax;
	S_StartShapedSound( origin, entnum, a->channel == SA_CHANNEL_WEAPON ? CHAN_WEAPON : CHAN_AUTO,
		sfx, &shape );
}

// snd "<alias>" [entity x y z]
void CL_SoundCommand( void ) {
	vec3_t	origin;
	int		entnum;

	if ( Cmd_Argc() < 6 ) {
		CL_PlaySoundAlias( Cmd_Argv( 1 ), NULL, 0 );
		return;
	}
	entnum = atoi( Cmd_Argv( 2 ) );
	if ( entnum < 0 || entnum >= MAX_GENTITIES ) {
		return;
	}
	VectorSet( origin, atof( Cmd_Argv( 3 ) ), atof( Cmd_Argv( 4 ) ), atof( Cmd_Argv( 5 ) ) );
	// what the player's own body plays is not placed in the world
	CL_PlaySoundAlias( Cmd_Argv( 1 ), entnum == cl.snap.ps.clientNum ? NULL : origin, entnum );
}

// ambientPlay's alias, streamed and looped in place of music
void CL_StartAmbient( void ) {
	const soundAlias_t	*a;
	const char			*name;
	char				path[MAX_QPATH];

	name = cl.gameState.stringData + cl.gameState.stringOffsets[CS_AMBIENT];
	a = name[0] ? SA_Pick( name, -1, Roll ) : NULL;
	// no MP3 decoder yet
	if ( !a || !Q_stricmp( COM_GetExtension( a->file ), "mp3" ) ) {
		S_StopBackgroundTrack();
		return;
	}
	Com_sprintf( path, sizeof( path ), "sound/%s", a->file );
	S_StartBackgroundTrack( path, path );
}

// "playalias <name>" plays one
void CL_PlayAlias_f( void ) {
	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "usage: playalias <name>\n" );
		return;
	}
	CL_PlaySoundAlias( Cmd_Argv( 1 ), NULL, 0 );
}

// "soundalias <name>" lists the rows of an alias
void CL_SoundAlias_f( void ) {
	const soundAlias_t	*a;
	int					i, count;

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "usage: soundalias <name>\n" );
		return;
	}
	a = SA_Find( Cmd_Argv( 1 ), &count );
	if ( !a ) {
		Com_Printf( "no sound alias '%s'\n", Cmd_Argv( 1 ) );
		return;
	}
	for ( i = 0; i < count; i++, a++ ) {
		Com_Printf( "%s %d: sound/%s%s, volume %g-%g, distance %g-%g, %s\n", a->name, a->sequence,
			a->file, FS_FileGameDir( va( "sound/%s", a->file ) ) ? "" : " (missing)",
			a->volMin, a->volMax, a->distMin, a->distMax, a->source );
	}
}
