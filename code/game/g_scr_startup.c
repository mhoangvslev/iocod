#include "g_scr_startup.h"

void G_ScrNormalizeMapName( const char *rawMapName, char *out, int outSize )
{
    char        cleaned[ MAX_QPATH ];
    char        noExt[ MAX_QPATH ];
    const char *name;

    if ( !rawMapName ) {
        out[0] = '\0';
        return;
    }

    Q_strncpyz( cleaned, rawMapName, sizeof( cleaned ) );
    {
        int i;
        for ( i = 0; cleaned[i]; i++ ) {
            if ( cleaned[i] == '\\' ) {
                cleaned[i] = '/';
            }
        }
    }

    name = cleaned;
    if ( !Q_stricmpn( name, "maps/", 5 ) ) {
        name += 5;
    }
    if ( !Q_stricmpn( name, "mp/", 3 ) ) {
        name += 3;
    }

    Q_strncpyz( out, name, outSize );

    if ( !Q_stricmp( COM_GetExtension( out ), "bsp" ) ) {
        COM_StripExtension( out, noExt, sizeof( noExt ) );
        Q_strncpyz( out, noExt, outSize );
    }
}

/* =========================================================================
   G_ScrGametypeName
   Returns the CoD1 MP gametype name ("dm", "tdm", "hq", "sd", "re", "bel", "dom").
   g_gametype in Q3 is an integer (0=FFA, 3=TDM, 4=CTF…).
   In CoD1 MP it is a string cvar set by the server: +set g_gametype dm
   We read the raw string; if it looks like a CoD1 name we use it directly,
   otherwise we map Q3 integers to CoD1 names.
   ========================================================================= */
static void G_ScrGametypeName( const char *buf, char *out, int outSize )
{
    /* If already a known CoD1 MP gametype name, use it */
    if ( Q_stricmp( buf, "dm"  ) == 0 || Q_stricmp( buf, "tdm" ) == 0 ||
         Q_stricmp( buf, "hq"  ) == 0 || Q_stricmp( buf, "sd"  ) == 0 ||
         Q_stricmp( buf, "re"  ) == 0 || Q_stricmp( buf, "bel" ) == 0 ||
         Q_stricmp( buf, "dom" ) == 0 ) {
        Q_strncpyz( out, buf, outSize );
        Q_strlwr( out );    /* the script files are lower case */
        return;
    }

    /* Q3 integer → CoD1 name fallback */
    switch ( atoi( buf ) ) {
        case 3: /* GT_TEAM */ Q_strncpyz( out, "tdm", outSize ); break;
        case 4: /* GT_CTF  */ Q_strncpyz( out, "sd",  outSize ); break;
        default:              Q_strncpyz( out, "dm",  outSize ); break;
    }
}

// multiplayer maps are under maps/mp/, and the server's mapname keeps the mp/
static qboolean G_ScrInMultiplayerDir( const char *rawMapName ) {
	if ( !rawMapName ) {
		return qfalse;
	}
	if ( !Q_stricmpn( rawMapName, "maps/", 5 ) || !Q_stricmpn( rawMapName, "maps\\", 5 ) ) {
		rawMapName += 5;
	}
	return !Q_stricmpn( rawMapName, "mp/", 3 ) || !Q_stricmpn( rawMapName, "mp\\", 3 );
}

void G_ScrPlanStartup( const char *rawMapName, const char *gametypeCvar,
		g_scrScriptExists_t exists, g_scrStartup_t *out ) {
	char	mpScript[MAX_QPATH];
	char	levelScript[MAX_QPATH];

	memset( out, 0, sizeof( *out ) );
	G_ScrNormalizeMapName( rawMapName, out->mapName, sizeof( out->mapName ) );
	Com_sprintf( mpScript, sizeof( mpScript ), "maps/mp/%s", out->mapName );
	Com_sprintf( levelScript, sizeof( levelScript ), "maps/%s", out->mapName );

	// only a map that is not a multiplayer one and has a level script of its
	// own; anything else, scripted or not, plays a gametype
	if ( !G_ScrInMultiplayerDir( rawMapName ) && !exists( mpScript )
			&& exists( levelScript ) ) {
		out->mode = G_SCR_MODE_LEVEL;
		Q_strncpyz( out->mapScript, levelScript, sizeof( out->mapScript ) );
		return;
	}

	out->mode = G_SCR_MODE_GAMETYPE;
	G_ScrGametypeName( gametypeCvar, out->gametype, sizeof( out->gametype ) );
	Com_sprintf( out->gametypeScript, sizeof( out->gametypeScript ),
			"maps/mp/gametypes/%s", out->gametype );
	Q_strncpyz( out->callbackScript, "maps/mp/gametypes/_callbacksetup",
			sizeof( out->callbackScript ) );
	Q_strncpyz( out->mapScript, mpScript, sizeof( out->mapScript ) );
	Q_strncpyz( out->mapScriptFallback, levelScript, sizeof( out->mapScriptFallback ) );
}

const char *G_ScrCvarValue( const char *name, const char *value, const char *gametype ) {
	return !Q_stricmp( name, "g_gametype" ) && gametype[0] ? gametype : value;
}
