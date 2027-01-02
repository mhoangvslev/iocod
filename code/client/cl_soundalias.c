// Loading the sound aliases of the current map. See docs/sound.md.
#include "client.h"
#include "../qcommon/bg_impacts.h"
#include "cl_reloadsound.h"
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

// how loud each channel is, set by cgame while shellshocked
static float	channelVolume[SA_NUM_CHANNELS];

void CL_SetAliasVolumes( const float *volume ) {
	Com_Memcpy( channelVolume, volume, sizeof( channelVolume ) );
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
	{
		int	i;

		for ( i = 0; i < SA_NUM_CHANNELS; i++ ) {
			channelVolume[i] = 1;
		}
	}
	Com_Printf( "%d sound aliases loaded for %s\n", SA_Count(), map );
}

static float Roll( void ) {
	return ( rand() & 0x7fff ) / 32768.0f;
}

int CL_PlaySoundAlias( const char *name, vec3_t origin, int entnum ) {
	const soundAlias_t	*a;
	soundShape_t		shape;
	sfxHandle_t			sfx;
	float				distance = 0;
	char				fallback[64];

	if ( !name[0] ) {
		return 0;
	}
	Com_Memset( &shape, 0, sizeof( shape ) );
	shape.local = origin == NULL;
	if ( !shape.local ) {
		distance = Distance( origin, cl.snap.ps.origin );
	}

	a = SA_Pick( name, distance, Roll );
	if ( !a && BG_BlastFallback( fallback, sizeof( fallback ), name ) ) {
		a = SA_Pick( fallback, distance, Roll );
	}
	if ( !a ) {
		Com_DPrintf( "no sound alias '%s'\n", name );
		return 0;
	}
	// channels without a place in the world are heard as the listener's own
	if ( a->channel == SA_CHANNEL_MENU || a->channel >= SA_CHANNEL_LOCAL ) {
		shape.local = qtrue;
	}
	if ( !shape.local && distance >= a->distMax ) {
		return 0;
	}

	sfx = S_RegisterSound( va( "sound/%s", a->file ), qfalse );
	if ( !sfx ) {
		return 0;
	}
	shape.volume = SA_Volume( a, Roll() ) * channelVolume[a->channel];
	shape.pitch = SA_Pitch( a, Roll() );
	shape.distMin = a->distMin;
	shape.distMax = a->distMax;
	S_StartShapedSound( origin, entnum, a->channel == SA_CHANNEL_WEAPON ? CHAN_WEAPON : CHAN_AUTO,
		sfx, &shape );
	return sfx;
}

// a reload sound, which CL_ReloadSound* can stop
void CL_PlayReloadAlias( const char *name, vec3_t origin, int entnum ) {
	int	sfx = CL_PlaySoundAlias( name, origin, entnum );

	if ( sfx ) {
		CL_ReloadSoundStarted( entnum, sfx, origin == NULL );
	}
}

void CL_AddLoopAlias( int entnum, const vec3_t origin, const char *name );

// the bolt sounds that are due and other players' machine guns, once a frame
void CL_WeaponSoundFrame( int now ) {
	loopFire_t	l;
	int			i;
	boltSound_t	b;

	while ( CL_BoltSoundNext( now, &b ) ) {
		if ( clc.state == CA_ACTIVE ) {
			CL_PlayReloadAlias( b.alias, b.local ? NULL : b.origin, b.entnum );
		}
	}
	for ( i = 0; i < MAX_CLIENTS; i++ ) {
		loopFireState_t	state = CL_LoopFireFrame( i, now, &l );

		if ( state == LOOPFIRE_SILENT || clc.state != CA_ACTIVE ) {
			continue;
		}
		// cgame clears the loops each frame, so add it after cgame has run
		if ( state == LOOPFIRE_PLAYING ) {
			CL_AddLoopAlias( i, l.origin, l.loop );
		} else {
			CL_PlaySoundAlias( l.stop, l.origin, i );
		}
	}
}

// The loop sound of an entity, added again every frame it plays. The name is an
// alias, or a sound file as the engine has it.
void CL_AddLoopAlias( int entnum, const vec3_t origin, const char *name ) {
	static soundLoop_t	loops[MAX_GENTITIES];
	const soundAlias_t	*a;
	soundShape_t		shape;
	sfxHandle_t			sfx;

	if ( entnum < 0 || entnum >= MAX_GENTITIES || !name[0] ) {
		return;
	}
	a = SA_Loop( &loops[entnum], name, Roll );
	if ( !a ) {
		if ( strchr( name, '.' ) ) {
			S_AddLoopingSound( entnum, origin, vec3_origin, S_RegisterSound( name, qfalse ) );
		}
		return;
	}
	sfx = S_RegisterSound( va( "sound/%s", a->file ), qfalse );
	if ( !sfx ) {
		return;
	}
	Com_Memset( &shape, 0, sizeof( shape ) );
	shape.volume = loops[entnum].volume * channelVolume[a->channel];
	shape.pitch = loops[entnum].pitch;
	shape.distMin = a->distMin;
	shape.distMax = a->distMax;
	S_AddShapedLoopingSound( entnum, origin, sfx, &shape );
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
	if ( !a ) {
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
