// Loading the sound aliases of the current map. See docs/sound.md.
#include "client.h"
#include "../qcommon/bg_soundalias.h"

// soundloadspecs/mp/<map>.csv names the alias files a map uses, one a line
void CL_LoadSoundAliases( const char *mapname ) {
	char		map[MAX_QPATH];
	char		path[MAX_QPATH];
	char		name[MAX_QPATH];
	const char	*game;
	char		*spec, *text, *p;
	int			len;

	SA_Clear();

	// the server sends "mp/mp_foy" or "mp_foy"
	COM_StripExtension( COM_SkipPath( (char *)mapname ), map, sizeof( map ) );
	Q_strlwr( map );

	Com_sprintf( path, sizeof( path ), "soundloadspecs/mp/%s.csv", map );
	FS_ReadFile( path, (void **)&spec );
	if ( !spec ) {
		FS_ReadFile( "soundloadspecs/mp/default.csv", (void **)&spec );
		if ( !spec ) {
			return;		// not a Call of Duty game directory
		}
	}

	// rows can be limited to "game_main" or "game_uo": where the map comes from
	game = FS_FileGameDir( cl.mapname );
	if ( !game ) {
		game = "";
	}

	for ( p = spec; *p; p += len ) {
		len = strcspn( p, "\r\n" );
		if ( len && *p != '#' && *p != '"' && len < sizeof( name ) ) {
			Q_strncpyz( name, p, len + 1 );
			name[strcspn( name, ", \t" )] = '\0';
			Com_sprintf( path, sizeof( path ), "soundaliases/%s", name );
			FS_ReadFile( path, (void **)&text );
			if ( text ) {
				SA_AddFile( name, text, map, game );
				FS_FreeFile( text );
			} else {
				Com_Printf( S_COLOR_YELLOW "WARNING: no sound alias file %s\n", path );
			}
		}
		len += strspn( p + len, "\r\n" );
	}
	FS_FreeFile( spec );

	SA_Finish();
	Com_Printf( "%d sound aliases loaded for %s\n", SA_Count(), map );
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
